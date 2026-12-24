"""The one set of pictures for the five things that Death's Greatsword and Wand bring out of the ground: gravestone, rusted iron, old bone, black earth.

    python death_arms_surfaces.py <folder> [<surface> ...]

It writes `death_arms_colour.png`, `death_arms_normal.png` and `death_arms_orm.png` in the way of `death_things_surfaces.py`. In the dungeon's own light its stone and
bone stand clearly above the floor, its iron and its earth clearly below it.
"""

from __future__ import annotations

import death_things_surfaces as grave
import numpy as np
from demon_surfaces import CM, Dark, main
from grave_slab import FIRST, LONG, UNDER_AT, picture
from war_surfaces import mix, step

STRIPS = {"slab": (0.00, 0.34), "stone": (0.34, 0.56), "iron": (0.56, 0.75), "bone": (0.75, 0.87), "earth": (0.87, 1.00)}


#: The gravestones and the broken sides are of the Barrow Guard's stone, a little lighter than his weathered face: his mean is 0.128, theirs 0.145.
AS_HIS = 0.80


class Arms(Dark):
    strips, luck = STRIPS, 9400


def stone(strip="stone"):
    """Pale stone that stood in the rain: grey where it was washed, black runs, lichen, a skin that has come off in flat scales."""
    s = Arms(strip)
    grain, broad, middle = s.rough(1.0, 1, 4), s.rough(26, 2, 4), s.rough(7, 3, 5)
    scale = step(s.rough(5.5, 5, 5) + 0.45 * broad, 0.30, 0.36)
    runs = step(s.rough(2.6, 6, 4, long=9) + 0.6 * broad, 0.25, 0.95)
    crack = s.lines(18, 40, 0.13, 4, tilt=1.1)
    pits = step(s.n(0.9, 4) + 0.5 * middle, 0.72, 1.05)
    lichen = step(s.rough(3.4, 7, 5) - 0.35 * runs, 0.50, 0.62)
    colour = mix((0.115, 0.110, 0.101), (0.265, 0.256, 0.236), step(0.45 * grain + 0.65 * broad + 0.5 * middle, -1.0, 1.0))
    colour = colour * (1 + 0.16 * scale)[..., None]
    colour = mix(colour, (0.048, 0.046, 0.041), 0.72 * runs)
    colour = mix(colour, (0.150, 0.155, 0.105), 0.45 * lichen)
    colour = mix(colour, (0.020, 0.018, 0.015), np.maximum(crack, 0.65 * pits))
    return colour * AS_HIS, 0.05 * grain + 0.09 * middle - 0.22 * scale - 0.14 * pits - 0.35 * crack, 0.88 + 0.06 * grain, 0 * broad


def slab():
    """The Barrow Guard's stone as his own pictures show it: its face with the inscription, and right of it its underside. The grain between his pixels is ours."""
    s = Arms("slab")
    colour, high, rough, metal = stone("slab")
    grain = colour.mean(-1) / colour.mean()
    tall = (s.last - s.first) * CM
    laid = np.where((s.u < 0.5 * (FIRST + LONG + UNDER_AT))[..., None], seen("face", s.u - FIRST, s.v - tall / 2), seen("under", s.u - UNDER_AT, tall / 2 - s.v))
    paint, slope = laid[..., :3], laid[..., 3:5] * 2 - 1
    paint = np.where(paint <= 0.04045, paint / 12.92, ((paint + 0.055) / 1.055) ** 2.4) * (1 + 0.16 * np.clip(grain - 1, -1, 1))[..., None]
    steep = np.sqrt(np.clip(1 - (slope**2).sum(-1), 0.09, 1))
    slope = np.concatenate((slope / steep[..., None], 0 * steep[..., None]), -1)
    return paint, 0.35 * high, np.clip(laid[..., 5] + 0.04 * (grain - 1), 0, 1), metal, slope, laid[..., 6]


def seen(side, along, across):
    """His picture at centimetres that begin at the slab's foot; `across` from its middle, to the reader's left."""
    return picture(side, along - LONG / 2, across)


if __name__ == "__main__":
    # THE OTHER THREE are painted as for Death's things in the dungeon, each into this set's own strip.
    grave.Grave.strips = STRIPS
    main("death_arms", {"slab": slab, "stone": stone, "iron": grave.iron, "bone": grave.bone, "earth": grave.earth}, STRIPS)
