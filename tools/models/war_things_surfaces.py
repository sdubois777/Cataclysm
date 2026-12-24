"""The one set of pictures that War's three RELICS wear: weathered oak, black iron, a notched blade's steel, a drum's hide, loose earth and rough field stone.

    python war_things_surfaces.py <folder> [<surface> ...]

It writes `war_things_colour.png`, `war_things_normal.png` (Unreal's way round) and `war_things_orm.png`, 2048 by 2048: ten dots for each centimetre, as
on the wagon and on the stone things. Wood, iron, rope and leather are the wagon's own (`wagon_surfaces.py`), so that a relic beside it is of the same
wood and iron. With names of surfaces only those are painted anew.
"""

from __future__ import annotations

import demon_surfaces as painted
import numpy as np
import wagon_surfaces as wagon
import war_surfaces as war
from demon_surfaces import CM, EDGE, LONG_CM, SIZE, Dark
from war_surfaces import mix, noise, step

#: Where each surface lies, from the picture's lower edge.
STRIPS = {"oak": (0.00, 0.18), "oak_end": (0.18, 0.23), "iron": (0.23, 0.31), "steel": (0.31, 0.38), "rope": (0.38, 0.42), "leather": (0.42, 0.47),
          "hide": (0.47, 0.70), "earth": (0.70, 0.84), "stone": (0.84, 1.00)}
#: The drum's hide is painted as a round skin: once round is the picture's length, and from its middle to its hem, `HIDE_CM`, is the strip's height.
HIDE_CM = 53.0


class Own(Dark):
    strips, luck = STRIPS, 9000


def cut(make, name, darker=1.0):
    """The lower rows of a surface of the wagon's or of War's machines, as many as lie here."""
    colour, high, rough, metal = make()
    rows = slice(0, round(STRIPS[name][1] * SIZE) - round(STRIPS[name][0] * SIZE))
    if len(high) < rows.stop:
        raise ValueError(f"{name} has {len(high)} rows and {rows.stop} are wanted")
    return colour[rows] * darker, high[rows], rough[rows], metal[rows]


def hide():
    """A drum's hide, stretched and old: grey-brown, darker and greasy in the middle where the sticks fell, creased toward the rim, stains with a hard edge."""
    s = Own("hide")
    # EVERY DOT KNOWS ITS PLACE ON THE ROUND SKIN, so nothing is stretched toward the middle or the rim.
    tall = (STRIPS["hide"][1] - STRIPS["hide"][0] - 2 * EDGE) * LONG_CM
    r = np.clip((s.v - EDGE * LONG_CM) / tall, 0, 1) * HIDE_CM
    around = s.u / LONG_CM * 2 * np.pi
    at = np.stack((r * np.cos(around), r * np.sin(around), np.full_like(r, 40.0)), -1)

    def n(size, seed, layers=1):
        return sum(noise(at, size / 2**k, 9700 + seed + 7 * k) * 0.5**k for k in range(layers)) / (1 if layers == 1 else 1.6)

    broad, grain, pores = n(17, 1, 5), n(2.0, 2, 4), n(0.45, 3, 2)
    # CREASES run in from the rim and die out: about sixty, no two as long or as deep.
    turned = around * 58 / (2 * np.pi) + 0.5 * n(9, 4) + 0.18 * n(2.5, 5)
    which = np.floor(turned).astype(int) % 58
    luck = np.random.default_rng(97).uniform(0, 1, (2, 58))
    long, deep = 27 + 15 * luck[0][which], 0.35 + 0.65 * luck[1][which]
    crease = deep * np.exp(-(((turned % 1 - 0.5) * 2 * np.pi * np.maximum(r, 6) / 58 / 0.34) ** 2)) * step(r, long - 6, long + 12)
    colour = mix((0.060, 0.046, 0.031), (0.155, 0.124, 0.086), step(broad + 0.5 * grain, -0.75, 0.85))
    # VEINS under it, hardly to be seen.
    vein = step(1 - np.abs(n(15, 11) + 0.12 * n(3, 12)), 0.955, 0.995)
    colour = mix(colour, (0.052, 0.036, 0.026), 0.35 * vein)
    beaten = np.exp(-((np.hypot(at[..., 0] - 3, at[..., 1] + 4) + 4.5 * n(9, 6)) / 15.5) ** 2)
    # WHERE WATER STOOD: brown, with a darker line where it dried.
    stain = n(21, 7) + 0.22 * n(5, 8, 3)
    colour = mix(colour, (0.058, 0.036, 0.021), 0.50 * step(stain, 0.24, 0.42))
    colour = mix(colour, (0.026, 0.016, 0.010), 0.42 * step(-np.abs(stain - 0.27), -0.05, -0.008) * step(n(13, 16), -0.2, 0.3))
    colour = mix(colour, (0.026, 0.019, 0.013), 0.82 * beaten)
    colour = mix(colour, (0.034, 0.027, 0.020), 0.75 * step(r + 3 * n(6, 9), 39, 50))
    colour = mix(colour, (0.018, 0.013, 0.009), 0.75 * crease)
    scratch = step(1 - np.abs(n(11, 13) + 0.10 * n(2, 14)), 0.985, 0.998) * step(n(8, 15), 0.0, 0.4)
    colour = mix(colour, (0.19, 0.16, 0.12), 0.35 * scratch)
    high = 0.06 * broad + 0.03 * grain + 0.014 * pores - 0.17 * crease + 0.025 * vein - 0.02 * scratch
    return colour * (1 + 0.12 * pores[..., None]), high, 0.74 + 0.08 * grain - 0.18 * beaten, np.zeros_like(r)


def earth():
    """Loose earth: crumbs of all sizes that lie on each other, dark where it is damp, small stones in it.

    EVERY CRUMB IS LAID DOWN BY ITSELF, a lump of its own size, turn and tone that covers what lies lower. Folded noise gave worms, and pieces that
    share their borders gave paving."""
    s = Own("earth")
    rng = np.random.default_rng(s.seed)
    rows, high_cm = s.u.shape[0], s.u.shape[0] * CM
    bent = 0.30 * s.n(0.9, 1) + 0.22 * s.n(0.4, 2)
    high, tone, pebble = 0.10 * s.rough(2.0, 3, 4), np.full_like(s.u, 0.10), np.zeros_like(s.u)
    many = 15000
    size = np.clip(0.17 * rng.pareto(1.9, many) + 0.16, 0, 1.9)
    for r in np.sort(size)[::-1]:
        x, y, turned, flat = rng.uniform(0, LONG_CM), rng.uniform(0, high_cm), rng.uniform(0, np.pi), rng.uniform(0.62, 1.0)
        reach = int(1.45 * r / CM) + 2
        i = np.arange(max(0, int(y / CM) - reach), min(rows, int(y / CM) + reach + 1))
        j = np.arange(int(x / CM) - reach, int(x / CM) + reach + 1)
        box = np.ix_(i, j % SIZE)
        dy, dx = (i * CM - y)[:, None], (j * CM - x)[None]
        one, two = dx * np.cos(turned) + dy * np.sin(turned), (dy * np.cos(turned) - dx * np.sin(turned)) / flat
        far = np.hypot(one, two) / r + bent[box]
        top = rng.uniform(0.0, 0.35) + 0.55 * r**0.8 * np.sqrt(np.clip(1 - far**2, 0, 1))
        here = (far < 1) & (top > high[box])
        high[box] = np.where(here, top, high[box])
        tone[box] = np.where(here, rng.uniform(0.2, 1.0), tone[box])
        pebble[box] = np.where(here, float(r > 0.3 and rng.uniform() < 0.06), pebble[box])
    low = sum(np.roll(high, by, axis) for axis in (0, 1) for by in (-9, -4, 4, 9)) / 8
    grain, damp = s.rough(0.5, 9, 3), step(s.rough(16, 10, 4), -0.35, 0.45)
    colour = mix((0.030, 0.0215, 0.0145), (0.082, 0.062, 0.043), np.clip(tone + 0.25 * grain, 0, 1))
    colour = mix(colour, (0.022, 0.016, 0.011), 0.55 * damp)
    colour = mix(colour, mix((0.050, 0.047, 0.042), (0.112, 0.106, 0.095), tone), 0.9 * pebble)
    colour = mix(colour, (0.009, 0.007, 0.005), 0.8 * step(low - high, 0.02, 0.22))
    root = s.lines(18, 11, 0.06, 12, tilt=1.8)
    colour = mix(colour, (0.082, 0.062, 0.041), 0.6 * root)
    return colour, 0.75 * high + 0.03 * grain + 0.05 * root, 0.95 - 0.12 * damp - 0.12 * pebble, np.zeros_like(high)


def stone():
    """A rough block of field stone: grey, broken in faces, fine cracks, weathered pale on what stands out and dirty in what lies deep."""
    s = Own("stone")
    broad, grain, sand = s.rough(17, 1, 5), s.rough(2.0, 2, 5), s.rough(0.45, 3, 2)
    flakes = 0.0
    for size, deep, seed in ((13.0, 0.70, 21), (5.0, 0.24, 25)):
        gap, luck = s.lumps(size, seed)
        way = luck * 2 * np.pi * 7
        lean = np.sin((s.u * np.round(np.cos(way) * 9) / LONG_CM + 0.05 * s.v * np.sin(way)) * 2 * np.pi)
        flakes = flakes + deep * ((luck * 3.7 % 1) - 0.5 + 0.55 * lean) * step(gap, -0.2, 0.9)
    pits = step(s.n(1.1, 7), 0.45, 0.75)
    split = np.maximum(s.lines(22, 26, 0.13, 8, tilt=0.9), 0.9 * step(s.crests(30, 11), 0.985, 0.996) * step(s.rough(15, 12, 3), 0.0, 0.3))
    colour = mix((0.030, 0.029, 0.028), (0.108, 0.105, 0.099), step(0.7 * broad + 0.6 * grain + 0.7 * flakes, -0.85, 1.0))
    colour = mix(colour, (0.046, 0.035, 0.024), 0.55 * step(s.rough(13, 5, 4), 0.02, 0.6))
    colour = mix(colour, (0.150, 0.146, 0.134), 0.45 * step(s.rough(5, 13, 4) + 0.5 * flakes, 0.30, 0.85))
    colour = mix(colour, (0.007, 0.006, 0.005), np.maximum(split, 0.5 * pits))
    high = 0.48 * flakes + 0.22 * broad + 0.10 * grain + 0.02 * sand - 0.10 * pits - 0.34 * split
    return colour * (1 + 0.14 * sand[..., None]), high, 0.88 + 0.07 * grain, np.zeros_like(broad)


SURFACES = {"oak": lambda: cut(wagon.oak, "oak"), "oak_end": lambda: cut(wagon.oak_end, "oak_end"), "iron": lambda: cut(wagon.iron, "iron"),
            "steel": lambda: cut(war.steel, "steel", 0.62), "rope": lambda: cut(wagon.rope, "rope"), "leather": lambda: cut(wagon.leather, "leather"),
            "hide": hide, "earth": earth, "stone": stone}


__all__ = ["CM", "EDGE", "HIDE_CM", "LONG_CM", "SIZE", "STRIPS", "SURFACES"]

if __name__ == "__main__":
    painted.main("war_things", SURFACES, STRIPS)
