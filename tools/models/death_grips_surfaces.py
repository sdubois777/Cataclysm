"""The one set of pictures for what Death's Fist and Whip hold and leave: old bone, dead stalks, rusted iron, dirty glass, cork, grey rope and the print of a hand in skin.

    python death_grips_surfaces.py <folder> [<surface> ...]

It writes `death_grips_colour.png`, `death_grips_normal.png` (Unreal's way round) and `death_grips_orm.png`: how open, how rough, and its COVER, which is 1 everywhere but
outside the handprint's torn edge. NOTHING HERE IS METAL AND NOTHING GIVES LIGHT.
"""

from __future__ import annotations

import numpy as np
import war_surfaces
from demon_surfaces import CM, Dark, main
from field import noise
from war_surfaces import mix, step

STRIPS = {"bone": (0.00, 0.16), "stalk": (0.16, 0.28), "iron": (0.28, 0.44), "glass": (0.44, 0.54), "bright": (0.54, 0.57), "cork": (0.57, 0.61), "rope": (0.61, 0.66), "hand": (0.66, 1.00)}
#: The print is painted so many times larger than it is, so that it is sharp from near; it takes this part of its strip's length.
LARGER = 2.0


class Grips(Dark):
    strips, luck = STRIPS, 9800


def bone():
    """Old bone, yellow-grey, brown in its pores and split along its length."""
    s = Grips("bone")
    fibres, old, broad = s.rough(0.7, 1, 3, long=8), s.rough(3.2, 2, 5), s.rough(12, 3, 3)
    pores, split = step(s.n(0.6, 4) + 0.5 * s.rough(4, 5, 3), 0.8, 1.25), s.lines(90, 9, 0.05, 6, tilt=0.08)
    colour = mix((0.070, 0.057, 0.036), (0.172, 0.150, 0.104), step(0.8 * old + 0.35 * fibres + 0.5 * broad, -1.0, 0.8))
    colour = mix(colour, (0.040, 0.029, 0.017), 0.70 * step(s.rough(5, 7, 5) - 0.3 * old, 0.3, 0.9))
    colour = mix(colour, (0.020, 0.014, 0.009), np.maximum(split, 0.6 * pores))
    return colour, 0.03 * fibres + 0.05 * old - 0.08 * pores - 0.15 * split, 0.72 + 0.10 * old, 1 + 0 * old


def stalk():
    """A stalk that died standing: straw-grey, ribbed along its length, brown blotches, grey mould, and its skin split open."""
    s = Grips("stalk")
    ribs = 0.5 + 0.5 * np.cos(s.v * 2 * np.pi / 0.32)
    fibres, blotch, broad = s.rough(0.5, 1, 3, long=22), s.rough(1.8, 2, 5, long=2.2), s.rough(9, 3, 3, long=2)
    split = s.lines(110, 12, 0.07, 4, tilt=0.01)
    colour = mix((0.105, 0.088, 0.056), (0.262, 0.232, 0.160), step(0.5 * fibres + 0.7 * broad + 0.4 * ribs, -0.8, 1.0))
    colour = mix(colour, (0.052, 0.034, 0.022), 0.80 * step(blotch + 0.3 * broad, 0.32, 0.62))
    colour = mix(colour, (0.150, 0.150, 0.128), 0.5 * step(s.rough(3, 6, 4), 0.4, 0.8))
    colour = mix(colour, (0.016, 0.011, 0.007), split)
    return colour, 0.07 * ribs + 0.03 * fibres - 0.16 * split, 0.90 + 0.04 * fibres, 1 + 0 * ribs


def iron():
    """A collar's iron: dark grey and hammered, and in a few places as large as a hand thick rust that lifts in scales."""
    s = Grips("iron")
    grain, broad, middle, hammered = s.rough(0.7, 2, 4), s.rough(15, 3, 3), s.rough(3.0, 4, 5), s.rough(2.4, 9, 2)
    # A THIRD of it is rust, in patches as large as a hand.
    field = broad + 0.22 * middle + 0.06 * grain
    line = np.quantile(field, 0.66)
    rust = step(field, line - 0.05, line + 0.06)
    scale = step(s.rough(1.6, 5, 4) + 0.3 * middle, 0.05, 0.12) * rust
    pits = step(s.n(0.9, 6) + 0.4 * middle, 0.55, 0.9)
    colour = mix((0.026, 0.026, 0.027), (0.066, 0.066, 0.068), step(0.4 * grain + 0.6 * hammered + 0.3 * middle, -0.9, 0.9))
    colour = mix(colour, mix((0.036, 0.018, 0.010), (0.084, 0.043, 0.023), step(0.6 * grain + 0.8 * scale, -0.4, 1.0)), rust)
    colour = mix(colour, (0.012, 0.008, 0.006), 0.75 * pits)
    return colour, 0.05 * hammered + 0.10 * scale + 0.04 * rust - 0.10 * pits + 0.02 * grain, 0.55 + 0.36 * rust + 0.05 * grain, 1 + 0 * rust


def bright():
    """Where iron strikes iron it is rubbed bare: light grey, with scratches one way."""
    s = Grips("bright")
    grain = s.rough(0.35, 2, 3, long=12)
    return mix((0.24, 0.24, 0.245), (0.42, 0.42, 0.42), step(grain, -0.8, 0.8)), 0.03 * grain, 0.42 + 0.06 * grain, 1 + 0 * grain


def glass():
    """Thick bad glass, grey-green under a crust of dirt, with bubbles. It is not seen through."""
    s = Grips("glass")
    broad, fine, drawn = s.rough(6, 1, 4), s.rough(1.2, 2, 4), s.rough(1.0, 3, 3, long=5)
    dirt, bubble = step(broad + 0.45 * fine, -0.25, 0.35), step(s.n(0.5, 5), 0.85, 1.05)
    colour = mix((0.070, 0.078, 0.066), (0.135, 0.145, 0.122), step(broad + 0.5 * drawn, -0.8, 0.8))
    colour = mix(colour, (0.180, 0.168, 0.132), 0.60 * dirt)
    colour = mix(colour, (0.030, 0.038, 0.032), 0.8 * bubble)
    return colour, 0.05 * drawn + 0.02 * dirt * fine - 0.05 * bubble, 0.42 + 0.42 * dirt, 1 + 0 * dirt


def cork():
    s = Grips("cork")
    grain, holes = s.rough(0.6, 1, 4), step(s.n(0.45, 3) + 0.4 * s.rough(1.5, 4, 3), 0.55, 0.85)
    colour = mix((0.110, 0.078, 0.048), (0.215, 0.165, 0.110), step(grain, -0.8, 0.9))
    return mix(colour, (0.020, 0.013, 0.009), holes), 0.05 * grain - 0.12 * holes, 0.94 + 0 * grain, 1 + 0 * grain


def rope():
    """War's rope, but grey: it has hung in the wind for years."""
    was = war_surfaces.Strip
    war_surfaces.Strip = Grips
    try:
        colour, high, rough, _ = war_surfaces.rope()
    finally:
        war_surfaces.Strip = was
    return 1.75 * (0.25 * colour + 0.75 * colour.mean(-1, keepdims=True) * (1.06, 1.0, 0.90)), high, rough, 1 + 0 * rough


# the print -------------------------------------------------------------------------------------------------------------------

#: A right hand pressed flat, seen from before the chest, its fingers up: y goes to the seer's right, z up, in centimetres from the middle of the piece.
#: Each: from where, to where, how thick at both ends.
FINGERS = (((-3.9, 1.6), (-5.7, 10.6), 1.38, 1.18), ((-0.9, 2.4), (-1.5, 13.0), 1.42, 1.22), ((2.1, 1.8), (2.8, 11.7), 1.36, 1.15), ((4.7, 0.2), (6.9, 8.1), 1.20, 1.00),
           ((-4.0, -6.0), (-7.9, -2.2), 1.75, 1.50), ((-7.9, -2.2), (-9.9, 1.4), 1.50, 1.18))
#: The hand lies so much lower on its piece than it is written here, so that there is skin above its longest finger.
LOWER = 1.3
PALM = (((-3.4, 0.6), (-2.3, -8.2), 2.5, 3.1), ((3.7, -0.6), (2.3, -8.6), 2.3, 3.1), ((0.2, 0.4), (0.0, -8.6), 2.9, 3.0))


def aslant(y, z):
    """The places of the print, laid aslant through the noise and bent: noise that is cut along its own rows shows them as squares."""
    y, z = np.asarray(y, float).ravel(), np.asarray(z, float).ravel()
    bent = 0.9 * np.sin(0.83 * y + 0.61 * z), 0.9 * np.sin(0.57 * z - 0.92 * y + 1.0)
    return np.stack((0.80 * (y + bent[0]) + 0.36 * z, 0.62 * (z + bent[1]) - 0.48 * y, 0.70 * z + 0.36 * y), -1)


def capsule(y, z, a, b, r0, r1):
    a, b = np.asarray(a, float), np.asarray(b, float)
    d = b - a
    t = np.clip(((y - a[0]) * d[0] + (z - a[1]) * d[1]) / (d @ d), 0, 1)
    return np.hypot(y - a[0] - t * d[0], z - a[1] - t * d[1]) - (r0 + (r1 - r0) * t)


def off_the_hand(y, z):
    """How far a place lies outside the hand; inside it is below 0."""
    out, z = np.full(np.shape(y), 99.0), np.asarray(z, float) + LOWER
    for one in (*PALM, *FINGERS):
        out = np.minimum(out, capsule(y, z, *one))
    return out


def deep(y, z):
    """How deep the skin lies at a place, in cm: 2 under the heel and the knuckles, less at the creases, and pushed up a little round it."""
    d = off_the_hand(y, z)
    at = aslant(y, z)
    soft = noise(at, 3.5, 31).reshape(np.shape(y))
    sunk = np.clip(-d / 1.05, 0, 1) ** 0.7
    return (1.72 + 0.28 * soft) * sunk - 0.42 * np.exp(-(((d - 0.75) / 0.8) ** 2)) * (1 + 0.7 * soft)


def torn_at(y, z):
    """How far from the hand the cracked skin reaches at a place."""
    at = aslant(y, z)
    return (2.35 + 1.5 * noise(at, 3.4, 41) + 0.7 * noise(at, 1.1, 42)).reshape(np.shape(y))


def hand():
    """The print: black in its deepest places, grey and cracked at its edge."""
    s = Grips("hand")
    y, z = s.u / LARGER - 12.5, s.v / LARGER - (s.last - s.first) * CM / LARGER / 2
    y = np.minimum(y, 40)
    d, down = off_the_hand(y, z), deep(y, z)
    at = aslant(y, z)
    cells = [noise(at, size, seed).reshape(y.shape) for size, seed in ((1.7, 51), (1.0, 52), (0.35, 53))]
    crack = np.maximum(step(-np.abs(cells[0]), -0.055, -0.012), 0.8 * step(-np.abs(cells[1]), -0.045, -0.010)) * np.exp(-(((d - 0.7) / 1.5) ** 2))
    colour = mix((0.150, 0.146, 0.132), (0.290, 0.283, 0.258), step(0.6 * cells[1] + 0.4 * cells[2], -0.8, 0.8))
    colour = mix(colour, (0.040, 0.035, 0.032), step(down, 0.05, 0.75))
    colour = mix(colour, (0.0045, 0.0040, 0.0042), step(down + 0.25 * cells[0], 0.75, 1.55))
    colour = mix(colour, (0.010, 0.008, 0.008), crack)
    # THE PIECE ENDS at 12 and 15 cm: before that its edge is torn as well, or it would be cut straight.
    within = np.minimum(11.7 - np.abs(y), 14.8 - np.abs(z)) - 0.45 * np.abs(cells[1]) - 0.35 * np.abs(cells[0])
    cover = 1.0 * ((d < torn_at(y, z) - 0.5 * crack) & (within > 0))
    return colour, LARGER * (0.05 * cells[1] + 0.02 * cells[2] - 0.10 * crack), 0.86 + 0.08 * cells[2], cover


SURFACES = {"bone": bone, "stalk": stalk, "iron": iron, "glass": glass, "bright": bright, "cork": cork, "rope": rope, "hand": hand}


if __name__ == "__main__":
    main("death_grips", SURFACES, STRIPS)
