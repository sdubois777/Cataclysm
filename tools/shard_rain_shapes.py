"""The pieces of black broken glass of Shard Rain (`generate_shard_rain.py`), in plain Python as `void_form_shapes.py`.

EVERY PIECE LIES ALONG X, one metre long: its broken end at -50, its point at 50. Beside the three pieces lie the torn edge of the wound one of them goes into,
the flash as it goes in, and the splinters that come off it in the air. They are ONE MODEL, because the game draws all of it as one thing; the whole part of a
corner's first number says which of them it belongs to, and the material draws only what is asked for.

WHAT A CORNER CARRIES: for the glass the rest of the first number says which FACET its face belongs to, `FACET_SLOTS` of them to one: a few flat faces to each
side of a piece, each of which the material lets look its own way, and the last is the broken edge itself. For a splinter it is which splinter. The second is how far
the corner is from the outline, `EDGE_CM` of them to one, AND `UNLIT` MORE on a face whose piece of the outline did not break: only `BROKE` carries a light.
"""
from __future__ import annotations

import math

from void_form_shapes import WITHIN, _grid, _other_side

WOUND, FLASH, TAIL = 3, 4, 5
EDGE_CM = 20.0
#: Where the skin of the body lies along it. `CataclysmShardRainLook.h` holds the same number as `SkinAtCm`.
SKIN_AT = 12.0
#: Half of how thick the broken edge is.
RIM = 0.9
#: THREE PIECES, NONE LIKE THE NEXT. For each its line from the point round over the left side, every corner with the place on its ridge it is joined to, and
#: those places: how far along, to the side and up. A long one with a notch broken out of its end, a broad one with a step, and one like a hook with a spur.
PIECES = (
    (((50, 1, 0), (22, 9, 0), (-8, 12.5, 1), (-30, 10, 2), (-50, 6.5, 2), (-37, 1, 2), (-46, -6, 2), (-26, -10, 2), (6, -11.5, 1), (30, -6, 0)),
     ((26, 0.5, 2.4), (-6, 2.0, 3.2), (-27, 1.0, 2.8))),
    (((50, -8, 0), (37, 10, 0), (9, 13, 0), (4, 8, 1), (-30, 11, 2), (-50, 3, 2), (-40, -9, 2), (-10, -13, 1), (24, -11.5, 0)),
     ((25, 0.0, 2.8), (-6, -1.5, 3.2), (-30, 0.0, 2.6))),
    (((50, 11, 0), (27, 12.5, 0), (2, 6, 1), (-15, 7, 2), (-23, 13, 2), (-29, 5, 2), (-50, 4, 2), (-43, -7, 2), (-20, -10.5, 2), (10, -7, 1), (34, 1.5, 0)),
     ((28, 6.0, 2.0), (5, -0.5, 2.8), (-27, -2.0, 3.0))),
)
#: WHERE EACH PIECE BROKE, by the number of the outline's piece that begins at that corner: at its point, at its broken end and at one chip between, 30 to 40
#: of 100 of the way round. ONLY THERE THE EDGE IS LIT; all round it was the line of a sticker (the coordinating session, 2026-12-30).
BROKE = ((0, 4, 5, 7), (8, 2, 4, 5), (10, 3, 4, 5, 6))
#: Added to the second number of every corner of a face whose piece of the outline did not break.
UNLIT = 2.0
#: THREE TO FIVE FACETS TO A SIDE, none like the next: which one a face lies in, by the place on the ridge it rises to and by whether it lies left of the ridge.
#: The lower side has the same, `LOWER` further on, and the broken edge itself is the last.
FACETS = ({(0, True): 0, (1, True): 1, (2, True): 2, (0, False): 3, (1, False): 3, (2, False): 4},
          {(0, True): 0, (1, True): 0, (2, True): 1, (0, False): 2, (1, False): 3, (2, False): 3},
          {(0, True): 0, (1, True): 1, (2, True): 1, (0, False): 2, (1, False): 3, (2, False): 3})
LOWER, EDGE_FACET, FACET_SLOTS = 5, 10, 11
WOUND_ROUND = 11
#: How far back from the skin each ring of the wound lies, and how wide it is.
LIPS = ((-6.0, 8.6), (0.0, 8.2), (2.6, 6.4), (0.6, 4.9), (-1.0, 0.0))
#: As broad as the glass, which is flat, and a little more.
WOUND_WIDER = 1.7
#: How far each spike of the flash reaches.
SPIKES = (31.0, 13.0, 24.0, 17.0, 34.0, 11.0, 22.0, 15.0, 28.0)
SPLINTERS = 9


def _lot(*of: float) -> float:
    return math.sin(sum(one * by for one, by in zip(of, (12.9, 39.3, 7.7), strict=False)) + 1.3) * 43758.5453 % 1.0


def _far(at, one, two) -> float:
    """How far this place is from the line between those two."""
    along = (two[0] - one[0], two[1] - one[1])
    return abs(along[0] * (at[1] - one[1]) - along[1] * (at[0] - one[0])) / math.hypot(*along)


def _curved(at):
    """A LITTLE BENT, as glass breaks along a curve."""
    return at[0], at[1], at[2] + 2.5 * (at[0] / 50.0) ** 2


def _pane(line, ridge, part: int):
    """One closed flat piece: two sides that rise to their ridge, and the broken edge between them."""
    faces, count = [], len(line)
    root = min(range(count), key=lambda index: line[index][0])

    def face(corners, far, facet, piece):
        lot = part + WITHIN * (facet + 0.5) / FACET_SLOTS
        more = 0.0 if piece in BROKE[part] else UNLIT
        faces.append(tuple((_curved(at), (lot, one / EDGE_CM + more), 1000 * part + 3 * len(faces) + i) for i, (at, one) in enumerate(zip(corners, far, strict=True))))

    for side in (1, -1):
        for index in range(count):
            (ax, ay, a), (bx, by, b) = line[index], line[(index + 1) % count]
            one, two = (ax, ay, side * RIM), (bx, by, side * RIM)
            tops = [(x, y, side * z * (1.0 if side > 0 else 0.7)) for x, y, z in ridge]
            order = (lambda three: three) if side > 0 else (lambda three: three[::-1])
            facet = FACETS[part][(a, index < root)] + (0 if side > 0 else LOWER)
            face(order((one, two, tops[a])), order((0.0, 0.0, _far(tops[a], one, two))), facet, index)
            if a != b:
                # BETWEEN TWO PLACES ON THE RIDGE: only its one corner lies on the edge.
                face(order((two, tops[b], tops[a])), order((0.0, _far(tops[b], one, two), _far(tops[a], one, two))), facet, index)
    for index in range(count):
        (ax, ay, _), (bx, by, _) = line[index], line[(index + 1) % count]
        up, down = [(ax, ay, RIM), (bx, by, RIM)], [(ax, ay, -RIM), (bx, by, -RIM)]
        face((up[0], down[0], down[1]), (0.0, 0.0, 0.0), EDGE_FACET, index)
        face((up[0], down[1], up[1]), (0.0, 0.0, 0.0), EDGE_FACET, index)
    return faces


def _wound():
    points = []
    for row, (back, wide) in enumerate(LIPS):
        for step in range(WOUND_ROUND + 1):
            turn = step / WOUND_ROUND * math.tau
            torn = math.sin(step % WOUND_ROUND * 2.4) if 0 < row < 4 else 0.0
            out = wide * (1 + 0.26 * torn)
            points.append(((SKIN_AT - back - (2.6 * torn if row == 2 else 0.0), out * math.cos(turn) * WOUND_WIDER, out * math.sin(turn) * 0.8),
                           (WOUND + WITHIN * step / WOUND_ROUND, row / 4)))
    return _other_side(_grid(points, len(LIPS) - 1, WOUND_ROUND, 0))


def _flash():
    """A star of uneven spikes that looks along +X. The second number of a corner is how far out it is, from 0 to 1."""
    faces, count, most = [], len(SPIKES), max(SPIKES)
    for index, long in enumerate(SPIKES):
        lot = FLASH + WITHIN * _lot(FLASH, index)
        turn = (index + 0.5 * _lot(index, 3)) / count * math.tau
        tip = (0.0, long * math.cos(turn), long * math.sin(turn))
        foot = [(0.0, 3.4 * math.cos(turn + side), 3.4 * math.sin(turn + side)) for side in (-0.55, 0.55)]
        for three, out in (((foot[0], tip, foot[1]), (0.12, long / most, 0.12)), ((foot[0], foot[1], (1.5, 0.0, 0.0)), (0.12, 0.12, 0.0))):
            faces.append(tuple((at, (lot, one), 9000 + index) for at, one in zip(three, out, strict=True)))
    return faces


def _tail():
    """Splinters of glass, each round its own middle: where it is behind the piece and how it tumbles is the material's."""
    faces = []
    for which in range(SPLINTERS):
        long, wide = 7.5 + 4.0 * _lot(which, 1), 3.2 + 1.8 * _lot(which, 2)
        line = ((long, 0.4 * wide), (-0.3 * long, wide), (-long, 0.2 * wide), (-0.2 * long, -wide))
        for side in (1, -1):
            top = (0.0, 0.0, 1.7 * side)
            for index in range(4):
                one, two = (*line[index], 0.0), (*line[(index + 1) % 4], 0.0)
                three, far = (one, two, top), (0.0, 0.0, _far(top, one, two))
                if side < 0:
                    three, far = three[::-1], far[::-1]
                faces.append(tuple((at, (TAIL + WITHIN * (which + 0.5) / SPLINTERS, away / EDGE_CM), 9100 + which) for at, away in zip(three, far, strict=True)))
    return faces


def glass():
    faces = []
    for part, (line, ridge) in enumerate(PIECES):
        faces += _pane(line, ridge, part)
    return faces + _wound() + _flash() + _tail()


SHAPES = {"SM_Void_Glass": glass}
