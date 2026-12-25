"""The wagon's own pictures, 2048 by 2048: weathered oak, sawn ends, dried mud, forged iron, a worn tyre, rope, leather, painted boards, bark.

    python wagon_surfaces.py <folder>

Ten dots for a centimetre, so that the wood still has grain when it is seen from 1.5 m. Each surface is a strip of 200 cm that meets itself again;
`wagon_parts.py` gives every board, stave and spoke a place of its own on it. The cover and the sacks have a second set (`wagon_cloth.py`).
NOTHING IS TAKEN FROM A PACK OR FROM ANY OTHER PICTURE.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np
from war_surfaces import CM, EDGE, LONG_CM, SIZE, Strip, mix, step, stored

#: Where each surface lies, from the picture's lower edge.
STRIPS = {"oak": (0.00, 0.27), "mud": (0.27, 0.42), "oak_end": (0.42, 0.48), "iron": (0.48, 0.60), "tyre": (0.60, 0.67), "strand": (0.67, 0.695),
          "rope": (0.695, 0.735), "leather": (0.735, 0.81), "paint": (0.81, 0.93), "bark": (0.93, 1.00)}
#: Once round a rope go three strands, and 200 cm hold fifty of them. Whole numbers, or the seam shows.
STRANDS, TURNS = 3, 50


class Own(Strip):
    def __init__(self, name):
        low, high = STRIPS[name]
        self.first, self.last = 0, round(high * SIZE) - round(low * SIZE)
        self.u, self.v = np.meshgrid(np.arange(SIZE) * CM, np.arange(self.last) * CM)
        self.seed = 21000 + 100 * list(STRIPS).index(name)

    def knots(self, how_many, seed, size=1.5):
        """Where branches grew: how near each point is to a knot's heart (1 there, 0 far away), and how far the grain is pushed aside."""
        rng = np.random.default_rng(self.seed + seed)
        near, aside = np.zeros_like(self.u), np.zeros_like(self.u)
        for _ in range(how_many):
            x, y, r = rng.uniform(0, LONG_CM), rng.uniform(0, self.last * CM), size * rng.uniform(0.5, 1.2)
            dx = (self.u - x + LONG_CM / 2) % LONG_CM - LONG_CM / 2
            dy = self.v - y
            far = np.hypot(dx * 0.62, dy) / r
            near = np.maximum(near, np.exp(-(far**2) * 0.7))
            aside += np.sign(dy) * r * 0.9 * np.exp(-((dx / r / 3.2) ** 2) - np.abs(dy) / r / 2.2)
        return near, aside


def wood(s, light=1.0):
    """Oak that stood outside for years: grey ridges of hard grain, soft grain washed out between them, dark checks along it, knots."""
    near, aside = s.knots(max(3, round(s.last / 30)), 9)
    sway = 1.5 * s.n(18, 1, long=5) + aside
    fine = s.rough(0.45, 2, 3, long=34, bend=sway)
    # THE YEARS stand closer here and wider there, and in places one does not see them at all.
    years = s.v + sway + 2.4 * s.n(9, 3, long=9) + 0.8 * s.n(3.5, 4, long=9)
    bands = np.sin(years * 3.3 + 1.6 * np.sin(years * 0.9)) * step(s.n(11, 14, long=5), -0.7, 0.5)
    ridge = 0.42 * bands + 0.62 * fine
    check = np.maximum(s.lines(round(s.last / 6), 34, 0.10, 4, tilt=0.010), 0.8 * s.lines(round(s.last / 2.2), 9, 0.05, 5, tilt=0.012))
    # THE SAW left faint marks across the grain, all of them a little aslant.
    saw = np.sin((s.u + 0.35 * s.v) * 2 * np.pi * 180 / LONG_CM + 1.2 * s.n(9, 6)) * step(s.n(20, 7), 0.0, 0.5)
    colour = mix((0.030, 0.021, 0.014), (0.104, 0.080, 0.057), step(ridge + 0.4 * s.n(9, 8, long=4), -0.95, 0.95))
    colour = mix(colour, (0.118, 0.108, 0.094), 0.72 * step(s.rough(26, 10, 3, long=2.2) + 0.25 * ridge, -0.35, 0.55))
    colour = mix(colour, (0.024, 0.016, 0.010), 0.72 * step(s.rough(13, 11, 4, long=1.6), 0.10, 0.62))
    rings = np.sin(9 * np.sqrt(np.clip(-np.log(np.maximum(near, 1e-4)), 0, 9)))
    colour = mix(colour, (0.020, 0.012, 0.007), 0.85 * step(near + 0.10 * rings, 0.30, 0.75))
    colour = mix(colour, (0.006, 0.004, 0.003), 0.92 * check)
    dents = step(s.n(4.2, 12), 0.5, 0.85)
    high = 0.034 * ridge + 0.006 * saw - 0.20 * check - 0.09 * dents + 0.05 * near
    return light * colour, high, 0.82 + 0.08 * fine - 0.1 * near, np.zeros_like(high)


def oak():
    return wood(Own("oak"), 0.80)


def mud():
    """Oak that went through a bog: mud dried on it in crusts with fine cracks, darker where it is still wet, the wood bare between."""
    s = Own("mud")
    bare, low, rough, metal = wood(s, 0.70)
    crust, crumbs = s.rough(10, 21, 4, long=1.7), s.rough(0.9, 23, 4)
    lies = step(crust + 0.20 * crumbs, 0.02, 0.22)
    wet = step(s.rough(14, 24, 3), 0.0, 0.7)
    split = 0.35 * step(s.crests(2.6, 25), 0.955, 0.995) * lies * step(s.rough(9, 26, 3), 0.1, 0.5)
    clay = mix(mix((0.040, 0.031, 0.022), (0.084, 0.069, 0.052), step(0.45 * crumbs + 0.9 * crust, -0.8, 1.1)), (0.019, 0.013, 0.009), 0.75 * wet)
    colour = mix(mix(bare, clay, lies), (0.009, 0.006, 0.004), 0.8 * split)
    return 0.85 * colour, low * (1 - lies) + lies * (0.12 + 0.045 * crumbs + 0.08 * crust) - 0.16 * split, rough * (1 - lies) + lies * (0.95 - 0.38 * wet), metal


def oak_end():
    s = Own("oak_end")
    far = np.hypot((s.u % 20) - 10 + 1.3 * s.n(7, 1), s.v - 6 + 1.0 * s.n(6, 2))
    rings = np.sin(far * 8.5 + 1.2 * s.n(3, 3))
    turn = np.arctan2(s.v - 6, (s.u % 20) - 10)
    crack = step(np.cos(turn * 5 + 1.4 * s.n(5, 4)), 0.985, 0.999) * step(far, 0.6, 2.5)
    marks = np.sin((s.u * 0.8 + s.v * 0.6) * 7 + 2 * s.n(5, 8)) * step(s.n(9, 9), -0.2, 0.4)
    colour = mix((0.030, 0.020, 0.013), (0.082, 0.060, 0.041), step(rings + 0.7 * s.n(1.0, 5) + 0.3 * marks, -1.2, 1.3))
    colour = mix(mix(colour, (0.018, 0.013, 0.009), 0.7 * step(s.rough(6, 6), 0.0, 0.6)), (0.005, 0.004, 0.003), crack)
    return colour, 0.025 * rings + 0.02 * marks - 0.25 * crack, 0.90 + 0.04 * rings, np.zeros_like(rings)


def hammered(s, rust_at, bright):
    """Iron as it left the anvil: a dark skin of scale, the calm flat marks of the hammer, brown rust that has eaten small pits."""
    marks = np.maximum(s.n(3.4, 1), s.n(2.8, 2)) - 0.25
    grain, stains = s.rough(0.7, 3, 4), s.rough(9, 4, 5)
    eaten = step(stains + 0.30 * grain, rust_at, rust_at + 0.42)
    pits = step(s.n(0.55, 5) + 0.4 * stains, 0.55, 0.85)
    colour = mix((0.040, 0.038, 0.038), (0.092, 0.089, 0.087), step(grain + 0.6 * marks, -0.6, 0.8)) * bright
    rust = mix((0.030, 0.017, 0.010), (0.098, 0.046, 0.023), step(s.rough(1.8, 6, 4), -0.45, 0.6))
    colour = mix(mix(colour, rust, 0.9 * eaten), (0.012, 0.009, 0.007), 0.7 * pits)
    line = s.lines(60, 6, 0.04, 7, tilt=0.9)
    colour = mix(colour, (0.17, 0.165, 0.16), 0.5 * line * (1 - eaten))
    high = -0.055 * step(marks, -0.1, 0.55) + (0.012 + 0.035 * eaten) * grain - 0.07 * pits - 0.02 * line
    return colour, high, 0.48 + 0.10 * grain + 0.34 * eaten + 0.1 * pits, np.clip(0.92 - 0.80 * eaten - 0.3 * pits, 0, 1)


def iron():
    return hammered(Own("iron"), 0.22, 1.0)


def tyre():
    """The road has ground it: brown and dull at its sides, rubbed along its middle, stones have scored it lengthwise."""
    s = Own("tyre")
    colour, high, rough, metal = hammered(s, -0.05, 0.9)
    score = s.lines(150, 14, 0.05, 31, tilt=0.05)
    colour = mix(colour, (0.11, 0.105, 0.10), 0.5 * score)
    dirt = step(s.rough(7, 32, 4), 0.05, 0.5)
    return mix(colour, (0.040, 0.029, 0.020), 0.7 * dirt), high - 0.04 * score + 0.05 * dirt, np.clip(rough + 0.2 * dirt, 0, 1), metal * (1 - 0.8 * dirt)


def strand():
    """One strand of a rope laid flat: hemp fibres that run a little aslant, some of them sprung out, darker toward the groove."""
    s = Own("strand")
    high = s.last * CM
    fibres = s.rough(0.30, 3, 3, long=9, bend=0.0) + 0.45 * np.sin(s.v * 14 + s.u * 2 * np.pi * 130 / LONG_CM + 2 * s.n(3, 2))
    groove = np.abs(2 * s.v / high - 1)
    colour = mix((0.036, 0.027, 0.017), (0.150, 0.117, 0.077), step(fibres, -0.8, 0.9))
    colour = mix(colour, (0.014, 0.010, 0.007), 0.85 * step(groove, 0.62, 0.98))
    colour = mix(colour, (0.036, 0.026, 0.018), 0.7 * step(s.rough(9, 4, 3), 0.0, 0.55))
    return colour, 0.05 * fibres - 0.10 * step(groove, 0.6, 1.0), 0.95 + 0.04 * fibres, np.zeros_like(fibres)


def rope():
    s = Own("rope")
    turn = STRANDS * s.v / (s.last * CM) + TURNS * s.u / LONG_CM
    round_ = np.sqrt(np.clip(1 - (2 * (turn % 1) - 1) ** 2, 0, 1))
    fibres = s.rough(0.35, 1, 3, long=2)
    colour = mix((0.022, 0.016, 0.010), (0.140, 0.108, 0.070), step(round_ + 0.25 * fibres, 0.25, 1.15))
    colour = mix(colour, (0.036, 0.026, 0.018), 0.7 * step(s.rough(9, 2, 3), 0.0, 0.55))
    return colour, 0.40 * round_ + 0.04 * fibres, 0.94 + 0.04 * fibres, np.zeros_like(turn)


def leather():
    """Raw hide, gone hard: creased, cracked at the creases, greasy where hands were."""
    s = Own("leather")
    creases = 0.45 * step(s.crests(2.6, 1, long=0.5) + 0.05 * s.rough(0.5, 6, 2), 0.90, 1.02)
    pores, worn = s.rough(0.35, 2, 3), step(s.rough(7, 3, 4), 0.0, 0.6)
    colour = mix(mix((0.026, 0.016, 0.010), (0.088, 0.055, 0.033), worn), (0.008, 0.005, 0.003), 0.8 * creases)
    return colour * (1 + 0.25 * pores[..., None]), 0.025 * pores - 0.07 * creases, 0.60 + 0.10 * pores + 0.14 * worn, np.zeros_like(pores)


def paint():
    """Boards that were once painted in War's blue-grey: most of it has worn off, first along the grain and where blows fell."""
    s = Own("paint")
    colour, high, rough, metal = wood(s, 0.72)
    left = s.rough(8, 21, 5, long=1.6) + 1.2 * np.gradient(high, axis=0) * 4 + 0.5 * s.rough(1.2, 22, 3, long=7)
    lies = step(left, -0.12, 0.06)
    tone = mix((0.022, 0.028, 0.037), (0.060, 0.072, 0.088), step(s.rough(12, 23, 4), -0.6, 0.7))
    colour = mix(colour, mix(tone, (0.016, 0.013, 0.010), 0.7 * step(s.rough(9, 24, 4), 0.0, 0.5)), 0.92 * lies)
    cuts = s.lines(46, 11, 0.09, 25, tilt=2.4)
    colour = mix(colour, (0.110, 0.084, 0.058), 0.75 * cuts)
    return colour, high + 0.03 * lies - 0.16 * cuts, rough - 0.12 * lies, metal


def bark():
    s = Own("bark")
    plates = s.crests(1.7, 1, long=3.2)
    crack = step(plates + 0.04 * s.rough(0.6, 2, 3), 0.86, 0.98)
    grain = s.rough(0.5, 3, 3, long=3)
    colour = mix((0.034, 0.027, 0.020), (0.098, 0.084, 0.066), step(grain + 0.6 * s.n(8, 4), -0.7, 0.8))
    colour = mix(colour, (0.010, 0.007, 0.005), 0.85 * crack)
    colour = mix(colour, (0.100, 0.072, 0.045), step(s.rough(6, 5, 3, long=2), 0.42, 0.55))
    return colour, 0.05 * grain - 0.22 * crack, 0.94 + 0.03 * grain, np.zeros_like(grain)


SURFACES = {name: globals()[name] for name in STRIPS}


def finished(paint_, high, rough, metal, cm=CM, wrapped=True):
    """What the three pictures hold for a surface of this colour, height (cm), roughness and metal: colour, normal (Unreal's way round), open/rough/metal."""
    across = (np.roll(high, -1, 1) - np.roll(high, 1, 1)) / (2 * cm) if wrapped else np.gradient(high, cm, axis=1)
    n = np.stack((-across, -np.gradient(high, cm, axis=0), np.ones_like(high)), -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    around = sum(np.roll(high, by, axis) for axis in (0, 1) for by in (-9, -4, 4, 9)) / 8
    orm = np.stack((1 - np.clip((around - high) / 0.25, 0, 0.7), np.clip(rough, 0.05, 1), np.clip(metal, 0, 1)), -1)
    return stored(paint_), n * (0.5, -0.5, 0.5) + 0.5, orm


def pictures():
    """Colour, normal and open/rough/metal, each SIZE by SIZE by 3 between 0 and 1, the first row at the bottom."""
    out = {name: np.zeros((SIZE, SIZE, 3), np.float32) for name in ("colour", "normal", "orm")}
    for name, make in SURFACES.items():
        rows = slice(round(STRIPS[name][0] * SIZE), round(STRIPS[name][1] * SIZE))
        for kind, made in zip(out, finished(*make()), strict=True):
            out[kind][rows] = made
    return out


def write(folder, first, made):
    from PIL import Image  # Blender reads this file for the strips and has no Pillow.

    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    for name, one in made.items():
        Image.fromarray((np.clip(one[::-1], 0, 1) * 255 + 0.5).astype(np.uint8)).save(folder / f"{first}_{name}.png")
        print("wrote", folder / f"{first}_{name}.png")


__all__ = ["CM", "EDGE", "LONG_CM", "SIZE", "STRIPS", "SURFACES", "finished", "mix", "step", "write"]

if __name__ == "__main__":
    write(sys.argv[1], "wagon", pictures())
