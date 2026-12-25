"""What the arch of Portal Unleashing and the crack of Grasping Tentacles wear: the floor's grey stone, the Void's one skin (that of the Voidling), its teeth, and the dark behind the tear.

    python void_arch_surfaces.py <folder> [<surface> ...]

It writes `void_things_colour.png`, `void_things_normal.png` and `void_things_orm.png` in the way of `demon_surfaces.py`. The tones are those of the dark seal
(`dark_seal.py`), so that all the Void's things are of one stone and one skin. NOTHING OF IT GLOWS: what is seen in the dark is seen because it is wet.
"""

from __future__ import annotations

import numpy as np
from demon_surfaces import Dark, main
from war_surfaces import mix, step

STRIPS = {"stone": (0.00, 0.38), "skin": (0.38, 0.72), "slime": (0.72, 0.80), "horn": (0.80, 0.92), "dark": (0.92, 1.00)}


class Own(Dark):
    strips, luck = STRIPS, 13000


def stone():
    """The floor's own grey stone, broken out of it: flakes, fine cracks, soot-black slime dried into its hollows."""
    s = Own("stone")
    grain, broad, middle = s.rough(1.3, 1, 4), s.rough(26, 2, 4), s.rough(7, 3, 5)
    flakes = 0.0
    for size, deep, seed in ((17.0, 0.8, 21), (7.0, 0.26, 25)):
        gap, luck = s.lumps(size, seed)
        way = luck * 2 * np.pi * 7
        lean = np.sin((s.u * np.round(np.cos(way) * 9) / 200 + 0.05 * s.v * np.sin(way)) * 2 * np.pi)
        flakes = flakes + deep * ((luck * 3.7 % 1) - 0.5 + 0.55 * lean) * step(gap, -0.2, 0.9)
    crack = np.maximum(s.lines(26, 30, 0.16, 4, tilt=1.2), 0.8 * step(s.crests(34, 11), 0.985, 0.996) * step(s.rough(15, 12, 3), 0.0, 0.3))
    slime = step(s.rough(16, 5, 5) + 0.35 * middle, 0.42, 0.62)
    colour = mix((0.040, 0.039, 0.040), (0.118, 0.115, 0.112), step(0.5 * grain + 0.7 * broad + 0.7 * flakes, -1.0, 1.0))
    colour = mix(colour, (0.009, 0.008, 0.011), np.maximum(0.90 * slime, crack))
    return colour, 0.48 * flakes + 0.14 * middle + 0.07 * grain - 0.34 * crack + 0.06 * slime, 0.84 + 0.06 * grain - 0.26 * slime, 0 * broad


def skin():
    """Old thick skin, grey with violet in its hollows: folds that run on and on, knots in them, veins just under it, half wet."""
    s = Own("skin")
    fold, fine, broad = s.crests(7.5, 1, long=2.6), s.rough(1.1, 2, 4), s.rough(20, 3, 4)
    deep = step(fold + 0.10 * s.rough(3, 8, 4), 0.86, 1.04)
    knots = step(s.n(1.9, 5) + 0.4 * broad, 0.55, 0.95)
    vein = step(s.crests(15, 6, long=1.5), 0.93, 0.99) * step(s.rough(17, 7, 3), -0.1, 0.4)
    colour = mix((0.030, 0.026, 0.029), (0.088, 0.077, 0.078), step(0.8 * broad + 0.5 * fine, -1.1, 1.2))
    colour = mix(colour, (0.034, 0.021, 0.040), 0.55 * vein)
    colour = mix(colour, (0.122, 0.110, 0.104), 0.50 * knots)
    colour = mix(colour, (0.014, 0.012, 0.015), 0.62 * deep)
    colour = mix(colour, (0.018, 0.015, 0.020), 0.45 * step(s.rough(4.5, 9, 5), 0.15, 0.75))
    return colour, 0.10 * broad - 0.34 * deep + 0.16 * knots + 0.12 * vein + 0.03 * fine, 0.60 + 0.12 * step(broad, -0.3, 0.6) - 0.14 * deep + 0.03 * fine, 0 * broad


def slime():
    """What stands in the Void's cracks: black and wet, so that it is seen by what it gives back and by nothing else."""
    s = Own("slime")
    runs, broad = s.rough(5, 1, 4, long=2.0), s.rough(14, 2, 3)
    colour = mix((0.0030, 0.0026, 0.0040), (0.0105, 0.0092, 0.0125), step(runs + 0.5 * broad, -0.9, 0.9))
    return colour, 0.16 * runs + 0.08 * broad, 0.13 + 0.10 * step(runs, 0.1, 0.9), 0 * runs


def horn():
    """The Void's teeth: brown-yellow bone, darker toward the root, with long splits."""
    s = Own("horn")
    fibres, old = s.rough(0.8, 1, 3, long=16), s.rough(8, 2, 4, long=2)
    split = s.lines(46, 26, 0.09, 3, tilt=0.03)
    colour = mix((0.120, 0.090, 0.056), (0.300, 0.250, 0.178), step(old + 0.5 * fibres, -0.7, 0.8))
    colour = mix(colour, (0.050, 0.034, 0.022), 0.6 * step(s.rough(10, 4, 3), 0.25, 0.9))
    return mix(colour, (0.012, 0.008, 0.006), split), 0.05 * fibres + 0.04 * old - 0.16 * split, 0.50 + 0.08 * fibres, 0 * old


def dark():
    """Nothing is behind the tear: a black that hardly gives the light back."""
    s = Own("dark")
    cloud = s.rough(16, 1, 4)
    return mix((0.0020, 0.0018, 0.0026), (0.0052, 0.0044, 0.0064), step(cloud, -0.8, 0.8)), 0.04 * cloud, 0.90 + 0 * cloud, 0 * cloud


SURFACES = {"stone": stone, "skin": skin, "slime": slime, "horn": horn, "dark": dark}

if __name__ == "__main__":
    main("void_things", SURFACES, STRIPS)
