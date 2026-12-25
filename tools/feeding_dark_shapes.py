"""The two jaws and the broken floor of Feeding Dark, in plain Python: the editor builds them, a check can look at them.

THE JAWS stand SHUT, as wide as high, 100 being the radius they close round, their hinge along Y on the floor. The one on the side of +X has a first
number of its corners under 1, the other one 2 more. The numbers are places in the pictures of the Void's mouth (`T_Void_Forms_*`), so both have its skin
and its teeth. The material swings them open, shuts them and takes them down (`generate_feeding_dark.py`).

THE BREAK is what they come through: a dark place as wide as they are open, `LEANING` slabs of the floor round its edge that are pushed up and drop back,
and `THROWN` pieces out of its middle. The whole part of a corner's first number says which it is: 0 the dark, then the slabs, then the pieces.
"""
from __future__ import annotations

import math

from void_form_shapes import _grid, _other_side

COLUMNS = 40
#: The line from the bottom of the throat over the lip to the outer edge, as (how far back from the rim in radians, how far from the middle).
INSIDE = ((1.45, 0.78), (1.15, 0.79), (0.88, 0.80), (0.64, 0.81), (0.44, 0.82), (0.28, 0.84), (0.15, 0.87), (0.07, 0.91))
OUTSIDE = ((0.03, 0.97), (0.05, 1.03), (0.12, 1.07), (0.22, 1.07), (0.34, 1.04), (0.52, 1.03), (0.78, 1.01), (1.10, 0.98), (1.56, 0.97))
#: How many teeth, how far back, how far from the middle, how long, how far they lean toward the other jaw, and which tooth of the picture.
TEETH = ((13, 0.08, 0.95, 30.0, 1.25, 1), (15, 0.28, 0.87, 21.0, 0.75, 2), (13, 0.52, 0.84, 15.0, 0.35, 3), (10, 0.80, 0.83, 11.0, 0.15, 4))
TOOTH_SIDES = 6
#: A tooth's thickness along its length: the gum round its root, then bone.
THICK = ((0.0, 0.34), (0.12, 0.22), (0.23, 0.13), (0.62, 0.085))
SUNK = 0.13
#: Where the pictures lie: left, bottom, wide, high.
MOUTH_BOX = (0.0, 0.5, 1.0, 0.5)
TOOTH_BOXES = {1: (0.5, 0.19, 0.25, 0.06), 2: (0.75, 0.19, 0.25, 0.06), 3: (0.5, 0.13, 0.25, 0.06), 4: (0.75, 0.13, 0.25, 0.06)}
#: The second jaw's corners have so much more in their first number.
OTHER_JAW = 2.0

LEANING, THROWN = 11, 7
DARK_ROUND = 33


def _lot(number: float) -> float:
    """A number from 0 to 1 that is always the same for the same one."""
    return math.sin(number * 12.9898 + 4.1) * 43758.5453 % 1.0


def _on(box, along: float, up: float, more: float) -> tuple[float, float]:
    """A place in the picture. THE EDITOR COUNTS FROM THE TOP, the picture's own list from the bottom."""
    left, low, wide, high = box
    return left + wide * along + more, 1.0 - (low + high * up)


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _unit(a):
    long = math.sqrt(sum(one * one for one in a))
    return tuple(one / long for one in a)


def _tooth(points, faces, root, way, bend, long: float, wide: float, box, more: float) -> None:
    """One tooth that stands at `root`, points along `way` and is bent toward `bend`."""
    way = _unit(way)
    aside = _unit(_cross(bend, way))
    over = _cross(way, aside)
    first = len(points)

    def at(x, y, z):
        return tuple(root[i] + long * (x * wide * aside[i] + y * wide * over[i] + (z - SUNK) * way[i]) for i in range(3))

    for along, thick in THICK:
        for side in range(TOOTH_SIDES + 1):
            turn = side / TOOTH_SIDES * math.tau
            points.append((at(thick * math.cos(turn), 0.8 * thick * math.sin(turn) + 0.22 * along * along / wide, along),
                           _on(box, 0.02 + 0.96 * along, 0.06 + 0.88 * side / TOOTH_SIDES, more)))
    faces += _grid(points, len(THICK) - 1, TOOTH_SIDES, first)
    last = len(points) - TOOTH_SIDES - 1
    for side in range(TOOTH_SIDES):
        tip = (at(0.0, 0.22 / wide, 1.0), _on(box, 0.98, 0.06 + 0.88 * (side + 0.5) / TOOTH_SIDES, more), -1)
        faces.append(((*points[last + side], last + side), (*points[last + side + 1], last + side + 1), tip))


def jaws():
    points, faces = [], []
    line = [(back, out, 0.5 * number / len(INSIDE)) for number, (back, out) in enumerate(INSIDE)]
    line += [(back, out, 0.5 + 0.5 * (number / (len(OUTSIDE) - 1)) ** 1.3) for number, (back, out) in enumerate(OUTSIDE)]
    for jaw, side in enumerate((1.0, -1.0)):
        more = OTHER_JAW * jaw

        def place(back, out, round_, side=side, jaw=jaw):
            # NO LIP IS A STRAIGHT EDGE and no side is smooth: it hangs in folds and lumps.
            near = math.exp(-back * back / 0.12)
            back = back + near * (0.045 * math.sin(3 * round_ + 1.3 + 2 * jaw) + 0.025 * math.sin(7 * round_ + 4 * jaw))
            out = out * (1 + 0.022 * math.sin(5 * round_ + 6 * back + 3 * jaw) + 0.014 * math.sin(11 * round_ - 9 * back))
            level = math.cos(back) * out * 100
            return side * math.sin(back) * out * 100, level * math.cos(round_), level * math.sin(round_)

        first = len(points)
        for back, out, share in line:
            for column in range(COLUMNS + 1):
                # A LITTLE BELOW THE FLOOR at both ends of the hinge, where the two would show a gap.
                round_ = -0.12 + (math.pi + 0.24) * column / COLUMNS
                points.append((place(back, out, round_), _on(MOUTH_BOX, 0.5 * (jaw + column / COLUMNS), 0.004 + 0.992 * share, more)))
        skin = _grid(points, len(line) - 1, COLUMNS, first)
        faces += skin if side > 0 else _other_side(skin)
        for row, (many, back, out, long, leans, picture) in enumerate(TEETH):
            for number in range(many):
                key = 100 * jaw + 20 * row + number
                # THE TEETH OF ONE JAW STAND IN THE GAPS OF THE OTHER, so that they cross.
                spot = (number + (0.25 if side > 0 else 0.75) + 0.24 * (_lot(key) - 0.5)) / many
                round_ = math.pi * (0.03 + 0.94 * spot)
                size = long * (0.78 + 0.42 * _lot(key + 0.3)) * (0.75 + 0.25 * math.sin(round_)) * (0.5 if _lot(key + 0.7) < 0.09 else 1.0)
                inward = (0.0, -math.cos(round_), -math.sin(round_))
                way = tuple(inward[i] + (-side * leans if i == 0 else 0.0) + 0.22 * (_lot(key + 0.1 * i) - 0.5) for i in range(3))
                bend = tuple(inward[i] + (0.0 if i else -side * 0.2) for i in range(3)) if row == 0 else (-side, 0.0, 0.0)
                _tooth(points, faces, place(back, out, round_), way, bend, size, 0.95 + 0.35 * _lot(key + 0.5), TOOTH_BOXES[picture], more)
    return faces


def _slab(points, faces, outline, number: int, thick: float) -> None:
    """A flat piece of the floor, its top at nought. Its second number is 0 below, 1 at the upper edge and 2 on its top."""
    first, sides = len(points), len(outline)
    for z, up in ((-thick, 0.0), (0.0, 1.0)):
        for side in range(sides + 1):
            x, y = outline[side % sides]
            points.append(((x, y, z), (number + 0.96 * side / sides, up)))
    faces += _grid(points, 1, sides, first)
    top = [((x, y, 0.0), (number + 0.5, 2.0), -1) for x, y in outline]
    faces += [(top[0], top[side], top[side + 1]) for side in range(1, sides - 1)]


def slab_turn(number: int) -> float:
    """Which way from the middle a leaning slab lies, from 1. THE MATERIAL WORKS OUT THE SAME (`BREAK`)."""
    return (number + 0.24 * math.sin(number * 2.7)) / LEANING * math.tau


def broken():
    points, faces = [], []
    rim = []
    for step in range(DARK_ROUND):
        turn = step / DARK_ROUND * math.tau
        far = 100 * (0.99 + 0.07 * math.sin(3 * turn + 1) + 0.05 * math.sin(7 * turn) + 0.05 * (_lot(step) - 0.5))
        rim.append(((far * math.cos(turn), far * math.sin(turn), 0.0), (0.96 * step / DARK_ROUND, 1.0), -1))
    middle = ((0.0, 0.0, 0.0), (0.5, 0.0), -1)
    faces += [(middle, rim[step], rim[(step + 1) % DARK_ROUND]) for step in range(DARK_ROUND)]
    for number in range(1, LEANING + 1):
        turn, half = slab_turn(number), math.pi / LEANING * (0.70 + 0.30 * _lot(number))
        near, far = 72 + 14 * _lot(number + 0.2), 112 + 26 * _lot(number + 0.6)
        outline = [(near + 6, -0.85 * half), (far - 8, -half), (far, -0.1 * half), (0.93 * far, 0.8 * half), (near, 0.75 * half)]
        _slab(points, faces, [(out * math.cos(turn + aside), out * math.sin(turn + aside)) for out, aside in outline], number, 9.0)
    for number in range(LEANING + 1, LEANING + THROWN + 1):
        # ROUND ITS OWN MIDDLE: the material says where it flies.
        size, corners = 13 + 15 * _lot(number + 0.4), 5
        outline = [(size * (0.75 + 0.5 * _lot(number + k * 0.13)) * math.cos(k / corners * math.tau),
                    size * (0.6 + 0.4 * _lot(number + k * 0.17)) * math.sin(k / corners * math.tau)) for k in range(corners)]
        _slab(points, faces, outline, number, 7.0)
    return faces


SHAPES = {"SM_Void_Jaws": jaws, "SM_Void_Break": broken}
