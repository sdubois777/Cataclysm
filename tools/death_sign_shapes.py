"""The shapes of Death's signs that no Blender model is needed for, in plain Python: the editor builds them, a check can look at them.

ONLY TWO OF THE TWELVE SIGNS so far, on purpose: the way they are moved (`generate_death_signs.py`) is the Void's forms', and nobody has seen
that at the game's camera yet.

BONES are three long bones, each lying along X from 0 to 100 with its joint heads round 0 and round 100; the third ends in a broken point. The
material puts each between two joints of its own and leaves it straight, because a bone does not bend. The first number on a corner is the
bone it belongs to, its whole part, and how far round it is; the second is how far along the bone.

LINEN is three torn strips that hang down from 0 to -100, flat, side by side at the same place. The first number is the strip and how far
across it is, the second how far down. The material gives each its place along the arm, its length, its width and its beat.

A bone or a strip made in Blender with this layout can take the place of these (`skill-models` has them on its list).
"""
from __future__ import annotations

import math

BONES, BONE_SIDES = 3, 10
STRIPS, ROWS, COLUMNS = 3, 18, 5
#: How far round or across goes within one piece's whole number, so that its last corner does not count as the next piece's.
WITHIN = 0.96

Corner = tuple[tuple[float, float, float], tuple[float, float], int]

#: Along the bone, how thick it is in cm and how far its section is drawn into two knuckles.
WHOLE = ((-3.0, 2.0, 0.7), (-1.0, 4.6, 0.8), (3.0, 5.4, 0.8), (7.0, 4.9, 0.6), (13.0, 3.9, 0.25), (22.0, 3.3, 0.0), (36.0, 3.0, 0.0), (50.0, 3.1, 0.0),
         (64.0, 3.2, 0.0), (78.0, 3.5, 0.0), (87.0, 4.3, 0.25), (93.0, 5.4, 0.6), (97.0, 5.8, 0.8), (101.0, 4.9, 0.8), (103.0, 2.0, 0.7))
#: The last one is broken off: it runs out into a splintered point.
BROKEN = (*WHOLE[:8], (62.0, 3.4, 0.0), (72.0, 3.6, 0.0), (80.0, 3.1, 0.0), (89.0, 1.9, 0.0), (98.0, 0.6, 0.0))


def _grid(points, rows: int, columns: int, first: int):
    """The triangles between rows of corners, front side toward the right-hand rule's normal."""
    made = []
    for row in range(rows):
        for step in range(columns):
            a, b = first + row * (columns + 1) + step, first + row * (columns + 1) + step + 1
            c, d = b + columns + 1, a + columns + 1
            made += [(a, b, c), (a, c, d)]
    return [tuple((points[i][0], points[i][1], i) for i in face) for face in made]


def bones() -> list[tuple[Corner, Corner, Corner]]:
    points: list = []
    faces: list = []
    for bone in range(BONES):
        rings = BROKEN if bone == BONES - 1 else WHOLE
        first = len(points)
        for x, thick, knuckles in rings:
            for side in range(BONE_SIDES + 1):
                turn = side / BONE_SIDES * math.tau
                # TWO KNUCKLES beside each other at a joint, a hollow between them; and a shaft that is not quite round.
                wide = thick * (1 + knuckles * abs(math.cos(turn)) - 0.4 * knuckles * abs(math.sin(turn)))
                wide *= 1 + 0.06 * math.sin(2 * turn + bone * 1.7 + x * 0.05)
                # THE BREAK: long splinters on one side, short ones on the other.
                along = x + (7.0 * math.sin(turn * 3 + 0.8) * max(0.0, (x - 74.0) / 24.0) if rings is BROKEN else 0.0)
                points.append(((along, wide * math.cos(turn), wide * math.sin(turn) + 1.2 * math.sin(math.pi * min(max(x, 0.0), 100.0) / 100.0)),
                               (bone + WITHIN * side / BONE_SIDES, (x + 5.0) / 110.0)))
        faces += _grid(points, len(rings) - 1, BONE_SIDES, first)
        for ring, x, last in ((0, rings[0][0] - 1.0, False), (len(rings) - 1, rings[-1][0] + 1.5, True)):
            tip = len(points)
            points.append(((x, 0.0, 0.0), (bone + WITHIN / 2, (x + 5.0) / 110.0)))
            at = first + ring * (BONE_SIDES + 1)
            for side in range(BONE_SIDES):
                order = (at + side, at + side + 1, tip) if last else (at + side + 1, at + side, tip)
                faces.append(tuple((points[i][0], points[i][1], i) for i in order))
    return faces


def linen() -> list[tuple[Corner, Corner, Corner]]:
    """One layer thick: the material draws both sides and tears the holes and the edges."""
    points: list = []
    faces: list = []
    for strip in range(STRIPS):
        first = len(points)
        for row in range(ROWS + 1):
            for column in range(COLUMNS + 1):
                across, down = column / COLUMNS, row / ROWS
                points.append((((across - 0.5) * 10.0, 0.6 * (strip - 1), -100.0 * down), (strip + WITHIN * across, down)))
        faces += _grid(points, ROWS, COLUMNS, first)
    return faces


def normal(face) -> tuple[float, float, float]:
    p, q, r = (corner[0] for corner in face)
    u, v = [q[i] - p[i] for i in range(3)], [r[i] - p[i] for i in range(3)]
    return (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])


SHAPES = {"SM_Death_Bones": bones, "SM_Death_Linen": linen}
