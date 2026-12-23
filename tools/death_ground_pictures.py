"""The height picture of Open Grave's pit, in the form `tools/ground_pictures.py` explains: the only hole of Death's that has real depth on this scale.

    python tools/death_ground_pictures.py <folder outside the repository>

By our own arithmetic, the same picture every time. It also saves `preview.png`, how the pit looks from the game's camera, without Unreal.
"""
from __future__ import annotations

import pathlib
import sys

import numpy as np
from ground_pictures import blocks, finished, grid, noise, seen, smooth
from PIL import Image

#: How wide the pit is and how deep it looks, in cm. The row in `CataclysmDeathGround.cpp` states the same depth.
RADIUS_CM, DEPTH_CM = 500.0, 130.0


def open_grave(seed=57, size=1024):
    """A floor that fell in: walls of black earth almost straight down, one broken step on the way, and heaps of what fell at the bottom."""
    rng = np.random.default_rng(seed)
    x, y = grid(size)
    broad, middle, fine = noise(rng, 6, size), noise(rng, 21, size), noise(rng, 75, size)
    # HOW FAR INSIDE THE RIM. The rim stays between 0.86 and 1.0 of what is struck, so that nobody stands safe on what looks fallen in.
    torn = 0.045 * (np.abs(2 * middle - 1) - 0.35) + 0.035 * (fine - 0.5)
    into = 0.93 + 0.12 * (broad - 0.5) + torn - np.hypot(x, y)
    step = 0.13 + 0.14 * noise(rng, 9, size) + 0.05 * (middle - 0.5)
    walls = 0.52 * smooth(0.0, 0.035, into) + 0.42 * smooth(0.0, 0.04, into - step)
    heaps = 0.20 * smooth(0.35, 0.8, noise(rng, 8, size)) * smooth(0.2, 0.5, into) + 0.10 * (middle - 0.5) + 0.07 * (fine - 0.5)
    depth = walls - heaps * smooth(0.0, 0.05, into)
    # CRUMBS on the floor round it.
    crumbs = smooth(0.70, 0.78, fine) * smooth(-0.10, -0.01, into)
    inside = smooth(1.2, 1.08, np.hypot(x, y))
    cover = np.maximum(smooth(-0.012, 0.004, into), 0.8 * crumbs)
    return finished(np.clip(depth, 0, 1) * inside, np.zeros_like(depth), cover * inside, size)


def everything():
    """The name of each look, its two pictures, how wide and how deep it is in play."""
    return {"OpenGrave": (*open_grave(), RADIUS_CM, DEPTH_CM)}


if __name__ == "__main__":
    folder, looks = pathlib.Path(sys.argv[1]), everything()
    for name, (a, b, _, _) in looks.items():
        for letter, picture in (("A", a), ("B", b)):
            Image.fromarray((picture * 255 + 0.5).astype(np.uint8), "RGBA").save(folder / f"T_Ground_Death_{name}_{letter}.png")
    shown = [np.vstack([seen(a, b, blocks(level), radius=radius, deep=deep, wide=900, high=560) for level in (0.45, 0.07)])
             for a, b, radius, deep in looks.values()]
    Image.fromarray((np.hstack(shown) * 255).astype(np.uint8)).save(folder / "preview.png")
    print("made")
