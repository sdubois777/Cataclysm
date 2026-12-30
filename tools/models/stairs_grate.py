"""The rusted grate that lies over the opening of the dungeon's stairs while a rule holds them shut.

    python tools/models/stairs_grate.py        # only the numbers, no Blender

It lies on the low rim of `dungeon_stairs.py`, level with it. That rim has no front side, so there the bars are bent down to the step. Eight bars, 6 cm
wide with 12 cm between them, lie on three bands and are riveted to them. It wears a rust of its own (`RUST` in `tools/generate_dungeon_stairs.py`) made of the pictures of War's
rusted iron (`war_surfaces.py`).
In centimetres, its zero is the stairs' own, +y is away from the game's camera.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import numpy as np  # noqa: E402
from dungeon_stairs import BACK, BLOCKS, FRONT, WIDE  # noqa: E402
from war_parts import Pile  # noqa: E402

MOST = 1500
BARS, BAR, GAP = 8, 6.0, 12.0
#: The bars whose edges are rubbed bright, each round one place along it, by whoever stood there; everything else is old, dark rust.
RUBBED = {2: 40.0, 5: -50.0}
#: The rim's height, on which the bands' ends rest.
RIM, STEP = BLOCKS[2][1], BLOCKS[1][1]
LEFT, UP = np.eye(3)[0], np.eye(3)[2]


def rust_over(p, first, place=None):
    """Of all faces from the `first` on, only the edges round `place` stay bright: green is a worn edge."""
    at = np.vstack(p.corners)
    for k in range(first, len(p.faces)):
        near = 0.0 if place is None else np.exp(-(((at[list(p.faces[k]), 1] - place) / 30) ** 2))
        p.colours[k][:, 1] *= near


def grate():
    p = Pile(77)
    # THE BANDS lie across, their ends on the rim's two sides.
    for y in (-78.0, -12.0, 56.0):
        lean = p.rng.uniform(-0.8, 0.8)
        p.iron([(-WIDE - 13, y - lean, RIM + 1.2), (0, y, RIM + 0.4), (WIDE + 13, y + lean, RIM + 1.2)], 9.0, 2.4, UP, 0.5, 100, 0.25, "rust")
    rust_over(p, 0)
    for k in range(BARS):
        before = len(p.faces)
        x = (k - (BARS - 1) / 2) * (BAR + GAP)
        off = p.rng.uniform(-0.9, 0.9, 4)
        # ONE IS BENT, by what tried to come up.
        up = 5.0 if k == 5 else 0.0
        top = RIM + 4.0
        way = [(x + off[0], BACK + 5, top), (x + off[1], 20, top + 0.5 * up), (x + off[2] + 0.5 * up, -45, top + up), (x + off[3], FRONT - 4, top)]
        p.beam(way, BAR, BAR * 0.8, UP, "rust", "rust", 0.9, 75, 0.3, 0.3)
        # ITS FOOT before the opening.
        p.beam([(x + off[3], FRONT - 3.0, top + 1.6), (x + off[3] + 0.4, FRONT - 5.5, STEP - 5)], BAR - 0.3, BAR * 0.8, (0, 1, 0), "rust", "rust", 0.9, 40, 0.3, 0.3)
        for y in (-78.0, -12.0, 56.0):
            p.rivet((x + 0.5 * off[1], y, top + BAR * 0.4 - 0.2 + (up if y == -78.0 else 0.6 * up if y == -12.0 else 0.2 * up)), UP, 2.1, 3)
        rust_over(p, before, RUBBED.get(k))
    # ITS UNDERSIDE is never seen.
    p.drop_unseen()
    return p


STATES = {"shut": (lambda: {"grate": (grate(), (0.0, 0.0, 0.0), (0.0, 0.0, 0.0))}, 0.0)}

if __name__ == "__main__":
    made = grate()
    low, high = made.size()
    print("GRATE triangles", made.triangles(), "from", low.round(1), "to", high.round(1))
