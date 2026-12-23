"""The shapes of the Void's forms that no Blender model is needed for, in plain Python: the editor builds them, a check can look at them.

AN ARM LIES STRAIGHT ALONG X, one metre long, its foot at 0 with a radius of 10 cm, its suckers on the side of -Z. The material bends it,
sets its real length and its real thickness (`generate_void_forms.py`). Any arm made elsewhere with this layout can take its place.

A TEAR carries only where each corner belongs: the wet edge as (round the slit, round the edge), the light behind it as (round the slit,
1 + how far in). The material works out the place from the slit's length, its width and how far it is open.
"""
from __future__ import annotations

import math

ARM_LONG, ARM_THICK = 100.0, 10.0
RINGS, SIDES = 44, 14
SUCKERS, CUP_SIDES = 15, 8
ROUND, EDGE, INWARD = 72, 8, 7

Corner = tuple[tuple[float, float, float], tuple[float, float], int]


def arm_radius(along: float) -> float:
    """As thick at its foot as a leg, thin at its tip, in parts of the foot's radius."""
    return (1.0 - along) ** 0.72 * 0.94 + 0.06


def _grid(points, rows: int, columns: int, first: int):
    """The triangles between rows of corners, front side toward the right-hand rule's normal."""
    made = []
    for row in range(rows):
        for step in range(columns):
            a, b = first + row * (columns + 1) + step, first + row * (columns + 1) + step + 1
            c, d = b + columns + 1, a + columns + 1
            made += [(a, b, c), (a, c, d)]
    return [tuple((points[i][0], points[i][1], i) for i in face) for face in made]


def arm() -> list[tuple[Corner, Corner, Corner]]:
    points: list = []
    for ring in range(RINGS + 1):
        along = ring / RINGS
        # A FOLD every few centimetres, deeper toward the foot, never quite even.
        fold = 1 + 0.035 * math.sin(along * 71) * (1 - along) + 0.02 * math.sin(along * 23 + 1.3)
        for side in range(SIDES + 1):
            turn = side / SIDES * math.tau
            # FLATTER BELOW, where the suckers sit.
            flat = 1 - 0.16 * max(0.0, -math.sin(turn)) ** 2
            wide = arm_radius(along) * ARM_THICK * fold
            points.append(((along * ARM_LONG, wide * math.cos(turn), wide * flat * math.sin(turn)), (side / SIDES, along)))
    faces = _grid(points, RINGS, SIDES, 0)
    # THE TIP IS CLOSED by its last ring's middle.
    tip = len(points)
    points.append(((ARM_LONG + 0.8, 0.0, 0.0), (0.5, 1.0)))
    last = RINGS * (SIDES + 1)
    faces += [tuple((points[i][0], points[i][1], i) for i in (last + side, last + side + 1, tip)) for side in range(SIDES)]
    # TWO ROWS OF CUPS, smaller toward the tip. Their corners count `across` from 2 on, so that the material knows them.
    profile = ((1.0, 0.0), (1.08, 0.42), (0.86, 0.58), (0.55, 0.3), (0.06, 0.12))
    for cup in range(SUCKERS * 2):
        along = 0.05 + 0.88 * (cup // 2 + 0.5 * (cup % 2)) / SUCKERS
        thick = arm_radius(along) * ARM_THICK
        wide = 0.34 * thick
        middle = ((-1) ** cup * 0.40 * thick, -0.80 * thick * 0.93)
        first = len(points)
        for row, (out, down) in enumerate(profile):
            for side in range(CUP_SIDES + 1):
                turn = side / CUP_SIDES * math.tau
                points.append(((along * ARM_LONG + wide * out * math.cos(turn) * 0.8, middle[0] + wide * out * math.sin(turn),
                                middle[1] - wide * down), (2 + row / (len(profile) - 1), along)))
        faces += _grid(points, len(profile) - 1, CUP_SIDES, first)
    return faces


def tear() -> list[tuple[Corner, Corner, Corner]]:
    """Drawn here half open, 100 cm long and 30 cm wide, so that the editor shows something; only the numbers on it are used."""
    points: list = []

    def edge(turn):
        return 50 * math.cos(turn), 15 * math.copysign(abs(math.sin(turn)) ** 1.4, math.sin(turn))
    for row in range(EDGE + 1):
        for step in range(ROUND + 1):
            turn, about = step / ROUND * math.tau, row / EDGE * math.tau
            x, z = edge(turn)
            wide = 2.5 * math.cos(about)
            points.append(((x + wide * math.cos(turn), 2.5 * math.sin(about), z + wide * math.sin(turn)), (step / ROUND, row / EDGE)))
    faces = _grid(points, EDGE, ROUND, 0)
    first = len(points)
    for row in range(INWARD + 1):
        for step in range(ROUND + 1):
            turn, left = step / ROUND * math.tau, 1 - row / INWARD
            x, z = edge(turn)
            points.append(((x * left, -14 * (1 - left ** 2), z * left), (step / ROUND, 2 + row / INWARD)))
    return faces + _grid(points, INWARD, ROUND, first)


def normal(face) -> tuple[float, float, float]:
    p, q, r = (corner[0] for corner in face)
    u, v = [q[i] - p[i] for i in range(3)], [r[i] - p[i] for i in range(3)]
    return (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])


SHAPES = {"SM_Void_Arm": arm, "SM_Void_Tear": tear}
