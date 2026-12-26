"""The one set of pictures for what Death's Spear and Crossbow throw, push out and set up: old bone, dried sinew, black iron, coffin wood, tallow and a pale flame.

    python death_far_surfaces.py <folder> [<surface> ...]

It writes `death_far_colour.png`, `death_far_normal.png` (Unreal's way round) and `death_far_orm.png`: how open, how rough, and its cover, which is 1 everywhere.
Bone and sinew are the Whip's, iron is the Whip's without most of its rust, wood is the graveyard's. NOTHING HERE IS METAL. The flame's light is made by its material.
"""

from __future__ import annotations

import death_grips_surfaces
import death_things_surfaces
from demon_surfaces import Dark, main
from war_surfaces import mix, step

STRIPS = {"bone": (0.00, 0.26), "iron": (0.26, 0.46), "wood": (0.46, 0.72), "stalk": (0.72, 0.80), "tallow": (0.80, 0.93), "flame": (0.93, 1.00)}


class Far(Dark):
    strips, luck = STRIPS, 9900


def theirs(module, name, own):
    """A surface of another set, painted into this one's strip."""

    def made():
        was = getattr(module, own)
        setattr(module, own, Far)
        try:
            return getattr(module, name)()
        finally:
            setattr(module, own, was)

    return made


def iron():
    """A nail out of a coffin: nearly black, hammered in long flats, brown only where it is pitted."""
    s = Far("iron")
    grain, long, middle = s.rough(0.6, 2, 4), s.rough(2.6, 9, 3, long=3), s.rough(3.4, 4, 5)
    pits = step(s.n(0.9, 6) + 0.5 * middle, 0.50, 0.90)
    colour = mix((0.016, 0.016, 0.017), (0.058, 0.058, 0.060), step(0.4 * grain + 0.7 * long, -0.9, 0.9))
    colour = mix(colour, (0.050, 0.027, 0.016), 0.75 * step(middle + 0.3 * grain, 0.35, 0.75))
    colour = mix(colour, (0.008, 0.006, 0.005), 0.8 * pits)
    return colour, 0.07 * long + 0.02 * grain - 0.12 * pits, 0.58 + 0.25 * step(middle, 0.2, 0.7) + 0.05 * grain, 1 + 0 * grain


def wood():
    colour, high, rough, _ = theirs(death_things_surfaces, "wood", "Grave")()
    return 0.80 * colour, high, rough, 1 + 0 * rough


def tallow():
    """Cheap tallow, yellow-grey and dirty, with runs along it that stand out and dust that lies between them."""
    s = Far("tallow")
    runs, fine, broad = s.rough(1.3, 1, 3, long=9), s.rough(0.7, 2, 4), s.rough(7, 3, 4)
    dirt = step(broad + 0.5 * fine - 0.4 * runs, 0.05, 0.75)
    colour = mix((0.200, 0.180, 0.136), (0.365, 0.340, 0.270), step(runs + 0.4 * broad, -0.9, 0.9))
    colour = mix(colour, (0.085, 0.074, 0.056), 0.75 * dirt)
    return colour, 0.14 * runs + 0.02 * fine, 0.72 + 0.16 * dirt, 1 + 0 * runs


def flame():
    """How bright a flame is from its foot (below) to its point: nearly dark, brightest at two fifths, weaker toward the point."""
    s = Far("flame")
    v = s.v / s.v.max()
    bright = step(v, 0.05, 0.42) * (1 - 0.45 * step(v, 0.55, 1.0))
    # ITS HEIGHT IS ITS SHADE: the third picture's red is read as the flame's brightness.
    return mix((0.10, 0.14, 0.17), (0.62, 0.86, 1.00), bright), 0 * v, 0.9 + 0 * v, 1 + 0 * v, 0, 0.02 + 0.98 * bright


SURFACES = {"bone": theirs(death_grips_surfaces, "bone", "Grips"), "iron": iron, "wood": wood, "stalk": theirs(death_grips_surfaces, "stalk", "Grips"), "tallow": tallow, "flame": flame}


if __name__ == "__main__":
    main("death_far", SURFACES, STRIPS)
