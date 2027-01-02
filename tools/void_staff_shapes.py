"""The shapes of the forms that only the Void's Staff and its Greatsword have, in plain Python as in `void_form_shapes.py`: a ball, the stones a well draws in, a sack of
skin, a strip of floor that folds, a round piece of it that turns over, one that is drawn together like a cloth, and an eye that lies in a blade. `generate_void_staff.py` builds them.

EACH IS DRAWN HERE AT REST; the material (`void_staff_texts.py`) works out where every corner goes. A BALL is one metre wide. A STONE lies round its
own middle, a tenth as large as its number says it may be, and the whole part of its first number says which stone it is. THE SACK carries only where a
corner belongs: how far round, and how far up. THE FOLD is one metre long and one wide, and lies flat.
"""
from __future__ import annotations

import math

from void_form_shapes import _ball, _grid

BALL_SIDES, BALL_ROWS = 40, 24
#: Larger stones first, then chips, which are seen as dust. A chip has fewer corners.
STONES, CHIPS = 18, 30
SACK_ROUND, SACK_UP = 144, 30
#: How many times the floor folds up. Each fold has as many quads as `FOLD_STEPS` on each of its two slopes, so that its edges lie on corners.
FOLDS, FOLD_STEPS, FOLD_ACROSS = 5, 4, 12
#: A page's quads from the line it turns about to its rim, and round that rim.
PAGE_OUT, PAGE_ROUND = 16, 40
#: A cloth's quads from its middle to its edge, and round it: four across its narrowest fold, 30 cm wide and three meters out.
CLOTH_OUT, CLOTH_ROUND = 30, 224
#: An eye's quads round it, from its middle to the lids' edge, and over the lids.
EYE_ROUND, EYE_BALL, EYE_LID = 40, 6, 6


def lens():
    points: list = []
    return _ball(points, (0.0, 0.0, 0.0), (50.0, 50.0, 50.0), 0.0, BALL_SIDES, BALL_ROWS)


def ball():
    """The ball: round, and nothing hangs on it (torn into tongues, with threads behind it, it was a flat star: the coordinating session, 2026-12-30). The disc
    of dust round it, the ring of bent light over it and what it trails are drawn by its lens (`LENS_LIGHT` in `void_staff_texts.py`)."""
    return lens()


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


def page():
    """One half of a round piece of floor: the first number says how far from the line it turns about, the second how far round. Only those are used."""
    points = []
    for across in range(PAGE_ROUND + 1):
        for step in range(PAGE_OUT + 1):
            points.append(((100.0 * step / PAGE_OUT, 100.0 * across / PAGE_ROUND - 50.0, 0.0), (step / PAGE_OUT, across / PAGE_ROUND)))
    return _grid(points, PAGE_ROUND, PAGE_OUT, 0)


def cloth():
    """A round piece of floor from its middle to its edge: the first number says how far round, the second how far out. Only those are used. Its corners stand closer near the
    middle, where the folds are narrow."""
    points = []
    for out in range(CLOTH_OUT, -1, -1):
        far = (out / CLOTH_OUT) ** 1.3
        for step in range(CLOTH_ROUND + 1):
            turn = step / CLOTH_ROUND * math.tau
            points.append(((50 * far * math.cos(turn), 50 * far * math.sin(turn), 0.0), (step / CLOTH_ROUND, far)))
    return _grid(points, CLOTH_OUT, CLOTH_ROUND, 0)


def blade_eye():
    """An eye that lies in a flat, 100 long and 60 wide: the first number says how far round, the second how far out, over 1 on its lids. Only those are used. ITS OWN +X IS OUT OF THE FLAT."""
    points = []
    for out in range(EYE_BALL + EYE_LID, -1, -1):
        far = out / EYE_BALL if out <= EYE_BALL else 1 + (out - EYE_BALL) / EYE_LID
        for step in range(EYE_ROUND + 1):
            turn = step / EYE_ROUND * math.tau
            points.append(((3.0 * (2 - far), 25 * far * math.cos(turn), 15 * far * math.sin(turn)), (step / EYE_ROUND, far)))
    return _grid(points, EYE_BALL + EYE_LID, EYE_ROUND, 0)


SHAPES = {"SM_Void_BladeEye": blade_eye, "SM_Void_Ball": ball, "SM_Void_Clot": lens, "SM_Void_Cloth": cloth, "SM_Void_Lens": lens, "SM_Void_Stones": stones, "SM_Void_Sack": sack, "SM_Void_Fold": fold, "SM_Void_Page": page}
