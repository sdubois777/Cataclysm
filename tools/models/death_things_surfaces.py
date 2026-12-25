"""The one set of pictures that everything Death places in a dungeon wears: old bone, grey wood, broken floor stone, rusted iron, black glass, grave earth, linen, pale light and dried skin.

    python death_things_surfaces.py <folder> [<surface> ...]

It writes `death_things_colour.png`, `death_things_normal.png` and `death_things_orm.png` in the way of `demon_surfaces.py`, whose strips and lines it uses:
blue of the third picture is metal where a corner's alpha is 1 and light where it is 0. DEATH HAS NO FIRE: its light is pale and cold, and little of it.
"""

from __future__ import annotations

import numpy as np
from demon_surfaces import Dark, main
from war_surfaces import mix, step

STRIPS = {"bone": (0.00, 0.20), "wood": (0.20, 0.35), "stone": (0.35, 0.46), "iron": (0.46, 0.57), "glass": (0.57, 0.71), "earth": (0.71, 0.81), "linen": (0.81, 0.91), "pale": (0.91, 0.95), "hide": (0.95, 1.00)}


class Grave(Dark):
    strips, luck = STRIPS, 9000


def bone():
    """Bare bone that has lain in the earth: yellow-grey, brown in its pores, polished where it stands out, split along its length."""
    s = Grave("bone")
    fibres, old, broad = s.rough(0.9, 1, 3, long=9), s.rough(6, 2, 5), s.rough(22, 3, 3)
    pores = step(s.n(0.7, 4) + 0.5 * s.rough(7, 5, 3), 0.75, 1.25)
    split = s.lines(64, 17, 0.07, 6, tilt=0.06)
    colour = mix((0.100, 0.078, 0.053), (0.250, 0.216, 0.164), step(0.8 * old + 0.35 * fibres + 0.5 * broad, -0.95, 0.85))
    colour = mix(colour, (0.060, 0.042, 0.026), 0.75 * step(s.rough(9, 7, 5) - 0.3 * old, 0.25, 0.85))
    colour = mix(colour, (0.075, 0.083, 0.066), 0.35 * step(s.rough(14, 8, 3), 0.35, 0.9))
    colour = mix(colour, (0.018, 0.012, 0.008), np.maximum(split, 0.7 * pores))
    return colour, 0.035 * fibres + 0.05 * old - 0.10 * pores - 0.20 * split, 0.56 + 0.10 * old + 0.16 * step(broad, 0, 0.8), 0 * old


def wood():
    """A post that has stood in the rain for a hundred years: silver-grey, deep splits along it, black with rot in patches."""
    s = Grave("wood")
    fibres, wide, broad = s.rough(0.55, 1, 3, long=30), s.rough(2.4, 2, 4, long=14), s.rough(19, 3, 3, long=1.6)
    split = np.maximum(s.lines(48, 62, 0.28, 4, tilt=0.015), 0.7 * s.lines(80, 22, 0.10, 5, tilt=0.02))
    rot = step(broad + 0.35 * wide, 0.20, 0.75)
    colour = mix((0.050, 0.046, 0.042), (0.190, 0.180, 0.165), step(0.7 * fibres + 0.7 * wide, -1.0, 1.0))
    colour = mix(colour, (0.020, 0.017, 0.014), 0.80 * rot)
    colour = mix(colour, (0.060, 0.070, 0.050), 0.45 * step(s.rough(5, 6, 4) + 0.5 * broad, 0.45, 0.95))
    colour = mix(colour, (0.006, 0.005, 0.004), split)
    return colour, 0.10 * fibres + 0.16 * wide - 0.55 * split - 0.10 * rot, 0.84 + 0.08 * fibres - 0.10 * rot, 0 * broad


def stone():
    """The floor's grey slabs, broken: worn on top, with fine cracks, grave earth trodden into every hollow."""
    s = Grave("stone")
    grain, broad, middle = s.rough(1.1, 1, 4), s.rough(24, 2, 4), s.rough(6, 3, 5)
    crack = s.lines(22, 26, 0.16, 4, tilt=1.4)
    chips = step(s.rough(4.5, 5, 4) + 0.3 * broad, 0.42, 0.62)
    colour = mix((0.060, 0.058, 0.056), (0.175, 0.170, 0.162), step(0.5 * grain + 0.7 * broad + 0.5 * middle, -1.0, 1.0))
    colour = mix(colour, (0.030, 0.026, 0.021), 0.75 * step(middle - 0.4 * grain, 0.20, 0.75))
    colour = mix(colour, (0.012, 0.010, 0.009), crack)
    return colour, 0.07 * grain + 0.10 * middle - 0.30 * chips - 0.35 * crack, 0.86 + 0.06 * grain, 0 * broad


def iron():
    """Dark grey iron out of a grave. Rust has eaten it in two or three LARGE patches, in scales that lift; the rest is dull and sound."""
    s = Grave("iron")
    grain, broad, middle = s.rough(1.0, 2, 4), s.rough(30, 3, 3, long=1.4), s.rough(3.2, 4, 5)
    layers = sum(step(middle + 0.12 * grain, at, at + 0.05) for at in (-0.35, 0.05, 0.42)) / 3
    # ITS RIM is eaten in and out by the smaller noise, its inside is whole.
    rust = step(broad + 0.16 * middle, 0.34, 0.50)
    pits = step(s.n(1.3, 6) + 0.5 * broad, 0.72, 0.95)
    marks = s.n(4.4, 7)
    colour = mix((0.030, 0.0295, 0.030), (0.062, 0.060, 0.059), step(0.6 * grain + 0.4 * middle + 0.3 * marks, -0.9, 1.0))
    colour = mix(colour, mix((0.024, 0.013, 0.009), (0.080, 0.038, 0.020), step(0.5 * grain + 0.9 * layers, -0.3, 1.3)), 0.92 * rust)
    colour = mix(colour, (0.009, 0.007, 0.005), 0.7 * pits)
    return colour, 0.20 * layers * rust + 0.05 * grain + 0.06 * marks * (1 - rust) - 0.14 * pits, 0.56 + 0.32 * rust + 0.06 * grain, 0.85 - 0.78 * rust


def glass():
    """Volcanic glass, black: struck into shells with sharp ridges between them, each with a few soft rings of the blow. A little grey where it is thin."""
    s = Grave("glass")
    high, tint = 0.0, 0.0
    for size, deep, seed in ((16.0, 1.0, 1), (6.0, 0.30, 5)):
        gap, luck = s.lumps(size, seed)
        way = luck * 2 * np.pi * 5
        lean = np.sin((s.u * np.round(np.cos(way) * 11) / 200 + 0.06 * s.v * np.sin(way)) * 2 * np.pi)
        shell = np.minimum(gap / (0.42 * size), 1)
        # THE RINGS run out from one side of a shell and grow weaker. WIDE AND SOFT: at a third of this width they were stripes in every light on it.
        rings = 0.022 * np.sin(gap * 2.6 + 0.9 * s.rough(5, seed + 2, 3) + 9 * luck) * (1 - shell) ** 1.5
        high = high + deep * (0.55 * lean * step(gap, 0, 1.2) - 0.45 * (1 - (1 - shell) ** 2) + rings)
        tint = tint + 0.5 * luck
    edge = 1 - step(s.lumps(16.0, 1)[0] + 0.10 * s.rough(3, 6, 4), 0.0, 0.17)
    colour = mix((0.0045, 0.0045, 0.0055), (0.016, 0.017, 0.019), step(tint, 0.2, 0.9))
    colour = mix(colour, (0.042, 0.044, 0.047), 0.45 * edge * step(s.rough(11, 7, 3), -0.3, 0.6))
    dust = step(s.rough(9, 9, 5), 0.25, 0.9)
    colour = mix(colour, (0.070, 0.066, 0.060), 0.28 * dust)
    return colour, 0.62 * high, 0.15 + 0.32 * dust + 0.10 * edge, 0 * dust


def earth():
    """Black earth of a grave: crumbs, small stones, threads of root."""
    s = Grave("earth")
    gap, luck = s.lumps(2.6, 1)
    crumbs, broad = s.rough(0.9, 2, 5), s.rough(13, 3, 4)
    pebble = step(luck, 0.86, 0.90) * step(gap, 0.1, 0.5)
    root = np.maximum(s.lines(34, 30, 0.10, 4, tilt=0.7), s.lines(30, 16, 0.06, 5, tilt=1.2))
    colour = mix((0.012, 0.0095, 0.0075), (0.046, 0.036, 0.028), step(0.6 * crumbs + 0.5 * broad + 0.6 * luck, -0.6, 1.0))
    colour = mix(colour, (0.110, 0.104, 0.095), 0.8 * pebble)
    colour = mix(colour, (0.090, 0.070, 0.048), 0.7 * root)
    return colour, 0.35 * step(gap, 0, 0.7) * (0.4 + luck) + 0.16 * crumbs + 0.12 * root, 0.95 - 0.1 * pebble, 0 * broad


def linen():
    """Burial linen: a coarse weave gone grey, brown where water dried in it, with threads pulled out."""
    s = Grave("linen")
    along, across = np.sin(s.u * 2 * np.pi * 640 / 200), np.sin(s.v * 2 * np.pi * 3.2)
    weave = 0.5 * np.maximum(along, across) + 0.2 * s.rough(0.7, 1, 2)
    fold, water = s.rough(9, 2, 4, long=2.2), s.crests(16, 3)
    stain = step(s.rough(18, 4, 4), 0.0, 0.7)
    colour = mix((0.105, 0.100, 0.090), (0.265, 0.255, 0.230), step(0.5 * weave + 0.7 * fold, -0.8, 0.9))
    colour = mix(colour, (0.088, 0.066, 0.044), 0.6 * stain)
    colour = mix(colour, (0.060, 0.044, 0.030), 0.5 * step(water, 0.90, 0.99) * step(s.rough(20, 5, 3), 0, 0.5))
    return colour, 0.035 * weave + 0.10 * fold, 0.92 + 0.05 * weave, 0 * fold


def pale():
    """What gives Death's cold light: milky horn, brighter where it is thin. It shines only as far as a corner's alpha allows it."""
    s = Grave("pale")
    veins, cloud = step(s.crests(5, 1, long=1.6), 0.86, 0.99), s.rough(6, 2, 4, long=1.5)
    colour = mix((0.190, 0.185, 0.165), (0.420, 0.415, 0.380), step(cloud, -0.8, 0.8))
    colour = mix(colour, (0.075, 0.065, 0.050), 0.6 * veins)
    return colour, 0.04 * cloud + 0.05 * veins, 0.42 + 0.10 * cloud, np.clip(0.62 + 0.30 * cloud - 0.45 * veins, 0.05, 1)


def hide():
    """Skin that dried on the bone: dark brown-grey, hard, drawn into long folds, cracked across."""
    s = Grave("hide")
    drawn, fine, broad = s.crests(2.6, 1, long=4.0), s.rough(0.8, 2, 4), s.rough(9, 3, 4, long=1.6)
    deep, crack = step(drawn, 0.80, 0.98), s.lines(60, 7, 0.07, 4, tilt=2.2)
    colour = mix((0.022, 0.017, 0.013), (0.076, 0.060, 0.045), step(0.8 * broad + 0.4 * fine, -0.9, 0.9))
    colour = mix(colour, (0.007, 0.005, 0.004), np.maximum(0.8 * deep, crack))
    return colour, 0.07 * broad - 0.16 * deep - 0.12 * crack + 0.03 * fine, 0.74 + 0.08 * fine, 0 * broad


SURFACES = {"bone": bone, "wood": wood, "stone": stone, "iron": iron, "glass": glass, "earth": earth, "linen": linen, "pale": pale, "hide": hide}

if __name__ == "__main__":
    main("death_things", SURFACES, STRIPS)
