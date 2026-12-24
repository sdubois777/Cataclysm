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


def iron():
    """A bell's iron: how dark or how rusty it is says each corner's shade. Scales that lift, black pits, here and there still metal."""
    s = Arms("iron")
    grain, broad, middle = s.rough(1.0, 2, 4), s.rough(10, 3, 4), s.rough(3.2, 4, 5)
    layers = sum(step(middle + 0.45 * broad + 0.12 * grain, at, at + 0.05) for at in (-0.35, 0.05, 0.42)) / 3
    pits = step(s.n(1.3, 6) + 0.4 * broad, 0.50, 0.85)
    colour = mix((0.034, 0.021, 0.015), (0.100, 0.049, 0.025), step(0.5 * grain + 0.9 * layers + 0.4 * broad, -0.5, 1.4))
    colour = mix(colour, (0.110, 0.066, 0.040), 0.35 * step(s.rough(2.2, 5, 4) + 0.3 * layers, 0.45, 1.0))
    colour = mix(colour, (0.010, 0.007, 0.005), 0.75 * pits)
    return 0.62 * colour, 0.20 * layers + 0.05 * grain - 0.16 * pits, 0.88 + 0.04 * grain + 0.05 * layers, 0.06 - 0.05 * layers


def bone():
    """Old bone, yellow-grey and stained by the earth, and nowhere as light as fresh bone."""
    colour, high, rough, metal = grave.bone()
    grey = colour.mean(-1, keepdims=True)
    return (0.72 * colour + 0.28 * grey * (1.12, 1.02, 0.80)) * 0.54, high, rough + 0.06, metal


def earth():
    """Black grave earth that was dug up: clods of a hand, of a fist and of a thumb lie side by side, crumbs and roots between them. Nothing in it repeats."""
    s = Arms("earth")
    crumbs, broad, where = s.rough(0.9, 2, 5), s.rough(13, 3, 4), s.rough(16, 9, 3)
    (big, luck_big), (mid, luck_mid), (fine, luck_fine) = s.lumps(11.0, 1), s.lumps(4.3, 11), s.lumps(1.7, 21)
    of_big, of_fine = step(where, 0.10, 0.35), step(-where, 0.05, 0.35)
    of_mid = np.clip(1 - of_big - of_fine, 0, 1)
    luck = of_big * luck_big + of_mid * luck_mid + of_fine * luck_fine
    high = of_big * 0.9 * step(big, 0, 2.4) * (0.3 + luck_big) + of_mid * 0.5 * step(mid, 0, 1.1) * (0.3 + luck_mid) + of_fine * 0.22 * step(fine, 0, 0.5) * (0.3 + luck_fine)
    root = np.maximum(s.lines(26, 34, 0.11, 4, tilt=0.7), s.lines(24, 16, 0.06, 5, tilt=1.2))
    pebble = of_fine * step(luck_fine, 0.88, 0.92) * step(fine, 0.1, 0.35)
    colour = mix((0.011, 0.0090, 0.0072), (0.046, 0.037, 0.029), step(0.6 * crumbs + 0.6 * broad + 0.5 * luck, -0.7, 1.1))
    colour = mix(colour, (0.105, 0.100, 0.092), 0.8 * pebble)
    colour = mix(colour, (0.090, 0.070, 0.048), 0.7 * root)
    return colour, high + 0.16 * crumbs + 0.10 * root, 0.95 - 0.1 * pebble, 0 * broad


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
    # WHAT IS TAKEN from Death's things in the dungeon is painted into this set's own strip.
    grave.Grave.strips = STRIPS
    main("death_arms", {"slab": slab, "stone": stone, "iron": iron, "bone": bone, "earth": earth}, STRIPS)
