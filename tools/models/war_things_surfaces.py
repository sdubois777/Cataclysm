"""The one set of pictures that War's THINGS wear (wagon, relics, stakes, gates): dirtier than its machines, with sailcloth, linen, mud and stone.

    python war_things_surfaces.py <folder>

It writes `war_things_colour.png`, `war_things_normal.png` (Unreal's way round) and `war_things_orm.png`, 1024 by 1024, for the same material as War's
machines wear. Iron, steel, rope and earth are cut out of the machines' own strips (`war_surfaces.py`), so that a machine and a thing beside it
are of one metal. That file's picture is painted for polished machines and has no room left, which is why the things have a picture of their own.
"""

from __future__ import annotations

import concurrent.futures
import pathlib
import sys

import numpy as np
import war_surfaces as war
from war_surfaces import CM, EDGE, LONG_CM, Strip, mix, step, stored

SIZE = 1024
#: Where each surface lies, from the picture's lower edge.
STRIPS = {"oak": (0.00, 0.19), "oak_end": (0.19, 0.24), "iron": (0.24, 0.33), "rust": (0.33, 0.38), "steel": (0.38, 0.44), "rope": (0.44, 0.48),
          "leather": (0.48, 0.53), "mud": (0.53, 0.62), "sail": (0.62, 0.75), "linen": (0.75, 0.81), "banner": (0.81, 0.87), "earth": (0.87, 0.92), "stone": (0.92, 1.00)}


def rows_of(name):
    """How many rows the strip has while it is painted, twice as fine as it is written."""
    low, high = STRIPS[name]
    return 2 * (round(high * SIZE) - round(low * SIZE))


class Own(Strip):
    """War's strip at a place of this picture, with luck of its own."""

    def __init__(self, name):
        self.first, self.last = 0, rows_of(name)
        self.u, self.v = np.meshgrid(np.arange(2 * SIZE) * CM, np.arange(self.last) * CM)
        self.seed = 9000 + 100 * list(STRIPS).index(name)


def cut(make, name, darker=1.0, skip=0):
    """A surface of War's machines, as much of it as fits here."""
    colour, high, rough, metal = make()
    rows = slice(skip, skip + rows_of(name))
    return colour[rows] * darker, high[rows], rough[rows], metal[rows]


def rust():
    """A thin band that a road has worn: one dark brown skin of iron, a little brighter along its middle. No patches: from afar they looked like links."""
    s = Own("rust")
    grain, stains = s.rough(1.0, 1, 4), s.rough(16, 2, 3, long=5)
    rubbed = step(s.rough(5, 3, 3, long=7), -0.1, 0.8)
    colour = mix((0.030, 0.023, 0.018), (0.062, 0.044, 0.032), step(stains + 0.4 * grain, -0.7, 0.8))
    return mix(colour, (0.088, 0.080, 0.074), 0.6 * rubbed), 0.03 * grain, 0.66 + 0.10 * grain - 0.12 * rubbed, 0.45 + 0.30 * rubbed


def mud():
    """Oak that went through a bog: mud dried on it in crusts, darker where it is still wet, a few places of wood left."""
    s = Own("mud")
    fibres = s.rough(0.9, 1, 3, long=20)
    crust, crumbs = s.rough(11, 2, 4, long=1.8), s.rough(1.2, 3, 3)
    lies, wet = step(crust, -0.42, 0.05), step(s.rough(14, 4, 3), 0.0, 0.7)
    split = step(s.crests(3.4, 5), 0.93, 0.99) * lies * step(s.rough(12, 6, 3), -0.1, 0.4)
    wood = mix((0.030, 0.021, 0.014), (0.070, 0.052, 0.036), step(fibres, -0.5, 0.6))
    clay = mix(mix((0.044, 0.032, 0.021), (0.098, 0.074, 0.051), step(crumbs + crust, -0.6, 0.9)), (0.020, 0.014, 0.009), 0.8 * wet)
    colour = mix(mix(wood, clay, lies), (0.010, 0.007, 0.005), 0.8 * split)
    return 0.64 * colour, 0.05 * fibres * (1 - lies) + lies * (0.22 + 0.12 * crumbs) - 0.2 * split, 0.93 - 0.35 * wet * lies, np.zeros_like(lies)


def sail():
    """Heavy sailcloth after years on the road: grey-brown and greasy, black where hands and smoke were, water stains with a rim, one seam."""
    s = Own("sail")
    weave = np.sin(s.u * 2 * np.pi * 380 / LONG_CM) * np.sin(s.v * 2 * np.pi * 1.9)
    folds, dirt = s.rough(6, 1, 4, long=5), s.rough(17, 2, 5, long=1.5)
    colour = mix((0.030, 0.026, 0.020), (0.080, 0.070, 0.055), step(folds + 0.6 * s.n(34, 3), -0.7, 0.9))
    colour = mix(colour, (0.056, 0.037, 0.022), 0.6 * step(s.rough(22, 4, 4), 0.05, 0.6))
    grease = step(dirt, 0.08, 0.6)
    colour = mix(colour, (0.013, 0.011, 0.010), 0.78 * grease)
    stain = s.n(26, 5) + 0.25 * s.n(7, 6)
    colour = mix(colour, (0.100, 0.090, 0.072), 0.34 * step(-np.abs(stain - 0.25), -0.05, -0.005))
    seam = step(-np.abs(s.v - 9.0 - 0.3 * s.n(20, 7)), -0.55, -0.25)
    # IT SHOWS ONLY HERE AND THERE: a seam all along came back in every row of the canvas like a pattern.
    seam = seam * step(s.n(30, 8), -0.05, 0.35)
    colour = mix(colour, (0.014, 0.012, 0.010), 0.7 * seam)
    return 0.62 * colour * (1 + 0.12 * weave[..., None]), 0.03 * weave + 0.12 * folds - 0.12 * seam, 0.90 + 0.04 * weave - 0.30 * grease, np.zeros_like(weave)


def linen():
    """Sacks: dull, coarse, unbleached, brown where they stood in water."""
    s = Own("linen")
    weave = np.sin(s.u * 2 * np.pi * 300 / LONG_CM) * np.sin(s.v * 2 * np.pi * 1.5)
    folds, dirt = s.rough(3.2, 1, 4, long=3), s.rough(12, 2, 4)
    colour = mix((0.050, 0.042, 0.030), (0.118, 0.101, 0.075), step(folds + 0.4 * s.n(14, 3), -0.7, 0.8))
    colour = mix(colour, (0.030, 0.021, 0.013), 0.75 * step(dirt, 0.0, 0.6))
    return 0.60 * colour * (1 + 0.18 * weave[..., None]), 0.05 * weave + 0.20 * folds, np.full_like(weave, 0.96), np.zeros_like(weave)


def banner():
    """War's blue-grey, faded nearly to grey, with a dark hem at both edges."""
    s = Own("banner")
    weave = 0.4 * np.sin(s.u * 2 * np.pi * 380 / LONG_CM) * np.sin(s.v * 2 * np.pi * 1.9)
    folds, dirt = s.rough(5, 1, 4, long=5), s.rough(12, 2, 4)
    colour = mix((0.018, 0.021, 0.026), (0.046, 0.052, 0.060), step(folds + 0.5 * s.n(30, 3), -0.7, 0.8))
    colour = mix(colour, (0.022, 0.017, 0.012), 0.85 * step(dirt, -0.35, 0.25))
    tall = s.last * CM
    hem = step(np.abs(s.v - tall / 2) + 0.15 * s.n(3, 4), tall / 2 - 1.5, tall / 2 - 1.1)
    return mix(colour, (0.016, 0.018, 0.022), 0.7 * hem) * (1 + 0.10 * weave[..., None]), 0.03 * weave + 0.10 * folds, 0.93 + 0.03 * weave, np.zeros_like(weave)


def stone():
    """Grey-brown rock with broken faces, dark cracks and a skin of dirt."""
    s = Own("stone")
    broad, grain = s.rough(15, 1, 4), s.rough(1.3, 2, 4)
    crack = step(s.crests(8, 3, long=1.5) + 0.03 * grain, 0.95, 0.995) * step(s.rough(14, 4, 3), -0.1, 0.5)
    colour = mix((0.034, 0.031, 0.027), (0.094, 0.088, 0.078), step(broad + 0.5 * grain, -0.8, 0.9))
    colour = mix(colour, (0.040, 0.029, 0.019), 0.6 * step(s.rough(18, 5, 4), 0.05, 0.6))
    return mix(colour, (0.008, 0.007, 0.006), crack), 0.10 * grain + 0.30 * broad - 0.5 * crack, 0.88 + 0.08 * grain, np.zeros_like(broad)


SURFACES = {"oak": lambda: cut(war.oak, "oak", 0.60), "oak_end": lambda: cut(war.oak_end, "oak_end", 0.62, round(2 / CM)), "iron": lambda: cut(lambda: war.forged("iron", 0.0), "iron", 0.85),
            "rust": rust, "steel": lambda: cut(war.steel, "steel", 0.7), "rope": lambda: cut(war.rope, "rope", 0.62), "leather": lambda: cut(war.leather, "leather"),
            "mud": mud, "sail": sail, "linen": linen, "banner": banner, "earth": lambda: cut(war.earth, "earth", 0.62), "stone": stone}


def halved(a):
    """Every four points become one."""
    return (a[0::2, 0::2] + a[1::2, 0::2] + a[0::2, 1::2] + a[1::2, 1::2]) / 4


def pictures():
    """Colour, normal and open/rough/metal, each SIZE by SIZE by 3 between 0 and 1, the first row at the bottom."""
    out = {name: np.zeros((SIZE, SIZE, 3)) for name in ("colour", "normal", "orm")}
    with concurrent.futures.ThreadPoolExecutor(3) as workers:
        made = dict(zip(SURFACES, workers.map(lambda make: make(), SURFACES.values()), strict=True))
    for name, (paint, high, rough, metal) in made.items():
        rows = slice(round(STRIPS[name][0] * SIZE), round(STRIPS[name][1] * SIZE))
        n = np.stack((-(np.roll(high, -1, 1) - np.roll(high, 1, 1)) / (2 * CM), -np.gradient(high, CM, axis=0), np.ones_like(high)), -1)
        n = halved(n / np.linalg.norm(n, axis=-1, keepdims=True))
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        around = sum(np.roll(high, by, 1) for by in (-24, -12, 12, 24)) / 4
        orm = np.stack((1 - np.clip((around - high) / 0.5, 0, 0.75), np.clip(rough, 0.05, 1), np.clip(metal, 0, 1)), -1)
        out["colour"][rows], out["normal"][rows], out["orm"][rows] = stored(halved(paint)), n * (0.5, -0.5, 0.5) + 0.5, halved(orm)
    return out


def main():
    from PIL import Image  # Blender reads this file for the strips and has no Pillow.

    folder = pathlib.Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    for name, made in pictures().items():
        Image.fromarray((np.clip(made[::-1], 0, 1) * 255 + 0.5).astype(np.uint8)).save(folder / f"war_things_{name}.png")
        print("wrote", folder / f"war_things_{name}.png")


__all__ = ["EDGE", "LONG_CM", "STRIPS", "SURFACES"]

if __name__ == "__main__":
    main()
