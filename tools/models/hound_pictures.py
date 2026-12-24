"""The Hellhound's own skin: burnt hide drawn tight, and raw muscle where it is torn open. Crust only on its forehead and shoulders.

    python tools/models/hound_pictures.py <folder> [2048]

With 2048 they are twice as fine and called hound_...png: these go into the game. Without it they are the 1024 ones the work is looked at with.

The pictures lie as those of the imps do and are read by the same material: `CALM` is the crust, `BROKEN` the hide, `COALS` the coals, and `BARE` below each
of them the muscle. Hide and muscle run along the picture's long side, because `blender_kit.laid` turns the long side of each piece of skin that way.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import imp_pictures as imp  # noqa: E402
from field import noise, ridges  # noqa: E402
from imp_pictures import ASLANT, BROKEN, CALM, CRUST, FINE, SIZE, mix, step  # noqa: E402


def sheet(wide, high):
    """The places of a piece of skin in centimetres, and the same drawn out eight times along its fibres; both aslant in the noise."""
    y, x = np.meshgrid(np.arange(high) / FINE, np.arange(wide) / FINE, indexing="ij")
    flat = np.stack((x, y, 0 * x), -1).reshape(-1, 3)
    bent = flat + (0, 1, 0) * (1.3 * noise(flat @ ASLANT, 9, 601) + 0.35 * noise(flat @ ASLANT, 3, 602))[:, None]
    return flat @ ASLANT, (bent * (0.125, 1, 1)) @ ASLANT


def hide(wide, high):
    """Thin burnt skin over bone and sinew: long fine creases, cords that stand up under it, scorched places, and here and there a small split."""
    p, long = sheet(wide, high)
    cords, creases, fine = ridges(long, 3.6, 611, 2), ridges(long, 0.75, 612, 2), 0.6 * noise(p, 0.7, 613) + 0.4 * noise(p, 0.3, 614)
    scorched = step(noise(p, 7, 615) + 0.4 * noise(p, 2, 616), 0.0, 0.5)
    split = step(ridges(long, 2.3, 617, 1), 0.955, 0.99) * step(noise(p, 6, 618), 0.05, 0.35)
    lift = 0.20 * step(cords, 0.55, 0.95) + 0.055 * (creases - 0.5) + 0.02 * fine - 0.22 * split
    colour = mix((0.045, 0.024, 0.016), (0.110, 0.062, 0.038), step(cords + 0.3 * noise(p, 4, 619) + 0.15 * fine, 0.35, 0.95))
    colour = mix(colour, (0.170, 0.105, 0.066), 0.6 * step(cords, 0.86, 0.99) * (1 - scorched))
    colour = mix(colour, (0.014, 0.010, 0.009), 0.85 * scorched)
    colour = mix(colour, (0.090, 0.012, 0.008), split)
    return lift, colour, np.clip(0.64 + 0.12 * fine + 0.16 * scorched, 0.3, 1), np.clip(1 - 0.5 * split - 0.25 * (1 - creases) * step(0.5 - cords, 0, 0.4), 0, 1), 0 * fine


def muscle(wide, high):
    """Raw: bundles of fibres side by side, dark red between them, a pale strand of sinew on some."""
    p, long = sheet(wide, high)
    bundles, fibres, fine = ridges(long, 2.1, 621, 1), ridges(long, 0.55, 622, 2), noise(p, 0.4, 623)
    gaps = step(0.42 - bundles, 0.0, 0.3)
    sinew = step(ridges(long, 2.9, 624, 1), 0.90, 0.97) * step(noise(p, 6, 625), -0.1, 0.25)
    dried = step(noise(p, 6, 626), 0.1, 0.6)
    lift = 0.34 * bundles + 0.07 * (fibres - 0.5) + 0.10 * sinew + 0.015 * fine
    colour = mix((0.060, 0.007, 0.006), (0.165, 0.021, 0.014), step(bundles + 0.35 * (fibres - 0.5) + 0.12 * fine, 0.25, 0.95))
    colour = mix(colour, (0.045, 0.012, 0.009), 0.7 * dried)
    colour = mix(mix(colour, (0.020, 0.003, 0.003), 0.8 * gaps), (0.330, 0.200, 0.135), 0.8 * sinew)
    return lift, colour, np.clip(0.42 + 0.10 * fine + 0.25 * dried, 0.25, 1), np.clip(1 - 0.6 * gaps, 0, 1), 0 * fine


def bone(wide, high):
    """What is under the crust of the forehead and along the muzzle: bone that has lain in fire, brown and black, with long splits and pores."""
    p, long = sheet(wide, high)
    fine, pores = 0.6 * noise(p, 0.8, 631) + 0.4 * noise(p, 0.3, 632), step(noise(p, 0.45, 633), 0.45, 0.75)
    split = step(ridges(long, 1.9, 634, 1), 0.955, 0.985) * step(noise(p, 5, 635), -0.2, 0.2)
    charred = step(noise(p, 5, 636) + 0.4 * noise(p, 1.6, 637), 0.0, 0.7)
    colour = mix((0.300, 0.215, 0.140), (0.175, 0.105, 0.062), step(noise(long, 1.6, 638) + 0.4 * fine, -0.5, 0.6))
    colour = mix(mix(colour, (0.030, 0.020, 0.016), 0.85 * charred), (0.016, 0.009, 0.007), np.maximum(split, 0.6 * pores))
    return 0.05 * fine - 0.20 * split - 0.05 * pores, colour, np.clip(0.55 + 0.12 * fine + 0.2 * charred, 0.3, 1), np.clip(1 - 0.6 * split - 0.3 * pores, 0, 1), 0 * fine


def finer(size):
    """The same skin with more dots for each centimetre: everything keeps its place in the picture."""
    global SIZE, FINE
    FINE, SIZE = FINE * size / SIZE, size
    imp.SIZE, imp.FINE = SIZE, FINE


def pictures():
    colour, normal, third = imp.pictures()
    x, y, wide, high = (round(k * SIZE) for k in BROKEN)
    below = round((CRUST[1] - imp.BARE) * SIZE)
    for (left, low, w), one in (((x, y, wide), hide), ((0, below, SIZE), muscle), ((0, below, round(CALM[2] * SIZE)), bone)):
        lift, tint, rough, shade, heat = (k.reshape(high, w, *k.shape[1:]) for k in one(w, high))
        here = slice(low, low + high), slice(left, left + w)
        colour[here], normal[here], third[here] = tint, imp.normal_of(lift, FINE), np.stack((rough, shade, heat), -1)
    return colour, normal, third


def main():
    folder = pathlib.Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    called = "imp"
    if len(sys.argv) > 2:
        finer(int(sys.argv[2]))
        called = "hound"
    for name, picture in zip(("colour", "normal", "rough_shade_heat"), pictures(), strict=True):
        imp.save(folder / f"{called}_{name}.png", imp.to_file(picture) if name == "colour" else picture)


if __name__ == "__main__":
    main()
