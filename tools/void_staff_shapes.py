"""The shapes of the forms that only the Void's Staff has, in plain Python as in `void_form_shapes.py`: a ball with its threads, the stones a well draws in, a sack of
skin and a strip of floor that folds. `generate_void_staff.py` builds them.

EACH IS DRAWN HERE AT REST; the material (`void_staff_texts.py`) works out where every corner goes. A BALL is one metre wide. A STONE lies round its
own middle, a tenth as large as its number says it may be, and the whole part of its first number says which stone it is. THE SACK carries only where a
corner belongs: how far round, and how far up. THE FOLD is one metre long and one wide, and lies flat.
"""
from __future__ import annotations

import math

from void_form_shapes import _ball, _grid

BALL_SIDES, BALL_ROWS = 40, 24
#: THREE OR FOUR TORN THREADS trail behind the ball of the basic attack.
THREADS, THREAD_RINGS, THREAD_SIDES = 4, 9, 3
#: Larger stones first, then chips, which are seen as dust. A chip has fewer corners.
STONES, CHIPS = 18, 30
SACK_ROUND, SACK_UP = 144, 30
#: How many times the floor folds up. Each fold has as many quads as `FOLD_STEPS` on each of its two slopes, so that its edges lie on corners.
FOLDS, FOLD_STEPS, FOLD_ACROSS = 5, 4, 12


def lens():
    points: list = []
    return _ball(points, (0.0, 0.0, 0.0), (50.0, 50.0, 50.0), 0.0, BALL_SIDES, BALL_ROWS)


def ball():
    """The ball, and the torn threads behind it: each a thin body of three sides along -X, a metre long and one centimetre thick here. The material says how
    long and how thick it is, and where it hangs. THE WHOLE PART OF ITS FIRST NUMBER SAYS WHICH THREAD IT IS, the second how far along it a corner lies; each
    lies a centimetre further back than the one before, so that no two corners of two threads are one place."""
    points: list = []
    faces = _ball(points, (0.0, 0.0, 0.0), (50.0, 50.0, 50.0), 0.0, BALL_SIDES, BALL_ROWS)
    for which in range(1, THREADS + 1):
        first = len(points)
        for ring in range(THREAD_RINGS + 1):
            along = ring / THREAD_RINGS
            for side in range(THREAD_SIDES + 1):
                turn = side / THREAD_SIDES * math.tau
                points.append(((-100.0 * along - which, math.cos(turn), -math.sin(turn)), (which + 0.48, along)))
        faces += _grid(points, THREAD_RINGS, THREAD_SIDES, first)
    return faces


def stones():
    points, faces = [], []
    for which in range(STONES + CHIPS):
        sides, rows = (6, 4) if which < STONES else (4, 2)
        first = len(points)
        faces += _ball(points, (0.0, 0.0, 0.0), (5.0, 3.6 + 0.9 * math.sin(which * 2.3), 2.7 + 0.7 * math.sin(which * 3.7)), float(which), sides, rows)
        for index in range(first, len(points)):
            at, on = points[index]
            # BROKEN AND NOT ROUND: each corner is in or out by its own place, the same for corners that lie on one another.
            lot = math.sin(at[0] * 12.9 + at[1] * 7.7 + at[2] * 3.1 + which * 4.2)
            points[index] = (tuple(one * (1 + 0.24 * lot) for one in at), on)
    return [tuple((*points[i], i) for _, _, i in face) for face in faces]


def sack():
    """Drawn here as a low open wall, so that the editor shows something; only the numbers on it are used."""
    points = []
    for up in range(SACK_UP + 1):
        for step in range(SACK_ROUND + 1):
            turn = step / SACK_ROUND * math.tau
            points.append(((50 * math.cos(turn), 50 * math.sin(turn), 25.0 * up / SACK_UP), (step / SACK_ROUND, up / SACK_UP)))
    return _grid(points, SACK_UP, SACK_ROUND, 0)


def fold():
    along, points = FOLDS * 2 * FOLD_STEPS, []
    for across in range(FOLD_ACROSS + 1):
        for step in range(along + 1):
            points.append(((100.0 * step / along, 100.0 * across / FOLD_ACROSS - 50.0, 0.0), (step / along, across / FOLD_ACROSS)))
    return _grid(points, FOLD_ACROSS, along, 0)


SHAPES = {"SM_Void_Ball": ball, "SM_Void_Lens": lens, "SM_Void_Stones": stones, "SM_Void_Sack": sack, "SM_Void_Fold": fold}
