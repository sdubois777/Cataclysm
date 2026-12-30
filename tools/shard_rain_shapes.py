"""One long piece of black broken glass, for Shard Rain (`generate_shard_rain.py`), in plain Python as `void_form_shapes.py`.

IT LIES ALONG X, one metre long: its broken end at -50, its point at 50. Beside it, round the place where it goes into a body, lies the torn edge of that
wound, which opens toward the broken end; the material draws that only while the piece is stuck. The whole part of a corner's first number says which of
the two it belongs to: 0 the glass, 1 the wound.
"""
from __future__ import annotations

import math

from void_form_shapes import WITHIN, _grid, _other_side

#: Where the skin of the body lies along it. `CataclysmShardRainLook.h` holds the same number as `SkinAtCm`.
SKIN_AT = 12.0
#: Four edges, none like the next: how far each is to the side, and how far up. Wide and thin, as a piece of a pane is.
EDGES = ((9.6, 0.6), (1.8, 3.6), (-8.4, 0.9), (-2.6, -3.0))
#: How far along each ring lies and how wide it is there. THE LAST BUT THE POINT is still broad, so that the point is short and sharp.
RINGS = ((-46.0, 0.62), (-27.0, 1.0), (4.0, 0.84), (31.0, 0.5))
#: The broken end is slanted: how much farther back each edge runs there.
SLANT = (-4.0, 3.0, 9.0, -1.0)
WOUND_ROUND = 11
#: How far back from the skin each ring of the wound lies, and how wide it is.
LIPS = ((-6.0, 8.6), (0.0, 8.2), (2.6, 6.4), (0.6, 4.9), (-1.0, 0.0))


def _glass():
    points, sides = [], len(EDGES)
    for ring, (x, wide) in enumerate(RINGS):
        for side in range(sides + 1):
            y, z = EDGES[side % sides]
            along = x + (SLANT[side % sides] if ring == 0 else 2.5 * math.sin(ring * 2.1 + side % sides * 1.7))
            # A LITTLE BENT, as glass breaks along a curve.
            points.append(((along, y * wide + 3.0 * (x / 50.0) ** 2, z * wide), (WITHIN * side / sides, (along + 50.0) / 100.0)))
    faces = _grid(points, len(RINGS) - 1, sides, 0)
    for ring, tip, front in ((len(RINGS) - 1, (50.0, 3.4, 0.2), True), (0, (-45.0, 2.0, 0.4), False)):
        at, end = ring * (sides + 1), len(points)
        points.append((tip, (0.0, (tip[0] + 50.0) / 100.0)))
        for side in range(sides):
            face = (at + side, at + side + 1, end) if front else (at + side + 1, at + side, end)
            # A SHARE OF ITS OWN SIDE FOR EACH, so that its edges are found there too.
            faces.append(tuple((points[i][0], (WITHIN * (side + (0.5 if i == end else i - at - side)) / sides, points[i][1][1]), i) for i in face))
    return faces


def _wound():
    points = []
    for row, (back, wide) in enumerate(LIPS):
        for step in range(WOUND_ROUND + 1):
            turn = step / WOUND_ROUND * math.tau
            torn = math.sin(step % WOUND_ROUND * 2.4) if 0 < row < 4 else 0.0
            out = wide * (1 + 0.26 * torn)
            points.append(((SKIN_AT - back - (2.6 * torn if row == 2 else 0.0), out * math.cos(turn), out * math.sin(turn) * 0.8),
                           (1 + WITHIN * step / WOUND_ROUND, row / 4)))
    return _other_side(_grid(points, len(LIPS) - 1, WOUND_ROUND, 0))


def glass():
    return _glass() + _wound()


SHAPES = {"SM_Void_Glass": glass}
