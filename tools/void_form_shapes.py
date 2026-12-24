"""The shapes of the Void's forms that no Blender model is needed for, in plain Python: the editor builds them, a check can look at them.

AN ARM LIES STRAIGHT ALONG X, one metre long, its foot at 0 with a radius of 10 cm, its suckers on the side of -Z. The material bends it,
sets its real length and its real thickness (`generate_void_forms.py`). Any arm made elsewhere with this layout can take its place.

A TEAR carries only where each corner belongs: the wet edge as (round the slit, round the edge), the light behind it as (round the slit,
2 + how far in). The material works out the place from the slit's length, its width and how far it is open.

THREADS are five thin strings along X, one metre long, and SHARDS seven splinters that point along X. Which one a corner belongs to is the
whole part of its first number, so that the material gives each a place, a beat and a size of its own.
"""
from __future__ import annotations

import math

ARM_LONG, ARM_THICK = 100.0, 10.0
RINGS, SIDES = 44, 14
SUCKERS, CUP_SIDES = 15, 8
ROUND, EDGE, INWARD = 72, 8, 7
STRINGS, PIECES, STRING_SIDES = 5, 26, 5
SPLINTERS = 7
#: How far round goes within one string's or splinter's whole number, so that the last corner does not count as the next one's.
WITHIN = 0.96
#: Whose faces keep hard edges between them.
SHARP = {"SM_Void_Shards"}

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


def _other_side(faces):
    """The same triangles, their front on the other side."""
    return [face[::-1] for face in faces]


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
    return _other_side(faces + _grid(points, INWARD, ROUND, first))


def hole() -> list[tuple[Corner, Corner, Corner]]:
    """The tear laid on its back and made round: a wet edge, and a flat disc in which the material draws the depth."""
    points: list = []
    for row in range(EDGE + 1):
        for step in range(ROUND + 1):
            turn, about = step / ROUND * math.tau, row / EDGE * math.tau
            out = 50 + 3 * math.cos(about)
            points.append(((out * math.cos(turn), -out * math.sin(turn), 1.2 * math.sin(about)), (step / ROUND, row / EDGE)))
    faces = _grid(points, EDGE, ROUND, 0)
    first = len(points)
    for row in range(2):
        for step in range(ROUND + 1):
            turn = step / ROUND * math.tau
            points.append(((50 * (1 - row) * math.cos(turn), -50 * (1 - row) * math.sin(turn), 0), (step / ROUND, 2 + row)))
    return _other_side(faces + _grid(points, 1, ROUND, first))


def threads() -> list[tuple[Corner, Corner, Corner]]:
    points: list = []
    faces: list = []
    for string in range(STRINGS):
        first = len(points)
        for piece in range(PIECES + 1):
            along = piece / PIECES
            for side in range(STRING_SIDES + 1):
                turn = side / STRING_SIDES * math.tau
                points.append(((along * 100, 6.0 * (string - STRINGS // 2) + math.cos(turn), math.sin(turn)),
                               (string + WITHIN * side / STRING_SIDES, along)))
        faces += _grid(points, PIECES, STRING_SIDES, first)
    return faces


def shards() -> list[tuple[Corner, Corner, Corner]]:
    """Each splinter 34 cm long, its root at 0 and a third of it behind that, in the body; uneven, as broken glass is."""
    points: list = []
    faces: list = []
    rings = ((-10.0, 0.25), (-1.0, 1.0), (9.0, 0.78), (18.0, 0.3))
    for splinter in range(SPLINTERS):
        sides = 4 + splinter % 2
        first = len(points)
        for x, wide in rings:
            for side in range(sides + 1):
                turn = side / sides * math.tau + 0.5 * math.sin(splinter * 3.1 + side % sides * 1.9)
                out = 3.6 * wide * (1 + 0.3 * math.sin(splinter * 5.3 + side % sides * 2.7))
                points.append(((x + 1.6 * math.sin(side % sides * 2.3 + splinter), out * math.cos(turn), out * math.sin(turn) * 0.7),
                               (splinter + WITHIN * side / sides, (x + 10) / 34)))
        faces += _grid(points, len(rings) - 1, sides, first)
        for ring, x, up in ((len(rings) - 1, 24.0, True), (0, -10.0, False)):
            tip = len(points)
            points.append(((x, 0.4, 0.2), (splinter + WITHIN / 2, (x + 10) / 34)))
            at = first + ring * (sides + 1)
            order = [(at + side, at + side + 1, tip) if up else (at + side + 1, at + side, tip) for side in range(sides)]
            faces += [tuple((points[i][0], points[i][1], i) for i in face) for face in order]
    return faces


def normal(face) -> tuple[float, float, float]:
    p, q, r = (corner[0] for corner in face)
    u, v = [q[i] - p[i] for i in range(3)], [r[i] - p[i] for i in range(3)]
    return (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])


SHAPES = {"SM_Void_Arm": arm, "SM_Void_Tear": tear, "SM_Void_Hole": hole, "SM_Void_Threads": threads, "SM_Void_Shards": shards}
