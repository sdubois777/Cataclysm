"""What the Void's spear needs that no other look has, in plain Python: the hooks of bone and the flesh that climbs up the standing spear. The editor builds them
(`tools/generate_void_spear.py`), a check can look at them.

THE HOOKS sit round the shaft's own line, +Z toward the spear's point, in cm as they are. Every corner's two numbers are a place in the pictures of the Void's mouth,
inside one of its teeth. THE COLUMN stands on the floor, 100 high and 10 thick: its first number says how far round a corner is, the second how high. Only those are used.
"""
from __future__ import annotations

import math

from feeding_dark_shapes import TOOTH_BOXES, _cross, _lot, _on, _unit
from void_form_shapes import _grid

#: How far round the shaft in degrees, how far along it, how long, how far it stands out, and which tooth of the picture. NO TWO ALIKE AND NONE OPPOSITE ANOTHER.
HOOKS = ((8.0, 2.0, 34.0, 0.72, 1), (83.0, -5.0, 24.0, 0.60, 2), (141.0, 4.0, 30.0, 0.80, 3), (212.0, -2.0, 21.0, 0.55, 4), (286.0, 1.0, 31.0, 0.68, 2))
HOOK_RINGS, HOOK_SIDES = 9, 8
#: The ring of bone they grow out of: where along the shaft and how far from its line.
COLLAR = ((-11.0, 2.4), (-8.0, 4.0), (-3.0, 4.9), (2.0, 5.3), (6.0, 4.4), (10.0, 2.4))
COLLAR_SIDES = 14
#: Past the gum of the picture's teeth, where there is only bone.
BONE_FROM, BONE_TO = 0.34, 0.97
COLUMN_RINGS, COLUMN_SIDES = 56, 24


def _hook(points, degrees: float, along: float, long: float, out: float, picture: int) -> list:
    """OUT OF THE COLLAR AND BACK TOWARD THE HAND, as a barb: what is in the enemy does not come out again. It leans to one side, each its own way."""
    turn = math.radians(degrees)
    away, aside = (math.cos(turn), math.sin(turn), 0.0), (-math.sin(turn), math.cos(turn), 0.0)
    leans = 0.35 * (_lot(degrees) - 0.5)
    first, line = len(points), []
    for ring in range(HOOK_RINGS + 1):
        s = ring / HOOK_RINGS
        # FIRST FORWARD AND OUT, then bent over and back.
        bend = 2.3 * s ** 1.15
        line.append((s, tuple(away[i] * (3.2 + long * out * math.sin(min(bend, 1.75)) * 0.72) + aside[i] * long * leans * s
                              + (along + long * (0.24 * math.sin(bend) - 0.80 * s * s) if i == 2 else 0.0) for i in range(3))))
    for ring, (s, at) in enumerate(line):
        before, behind = line[max(ring - 1, 0)][1], line[min(ring + 1, HOOK_RINGS)][1]
        way = _unit(tuple(b - a for a, b in zip(before, behind, strict=True)))
        beside = _unit(_cross(way, aside))
        over = _cross(way, beside)
        thick = 0.115 * long * (1 - s) ** 0.75 * (1 + 0.10 * math.sin(7 * s + degrees)) + 0.12
        for side in range(HOOK_SIDES + 1):
            round_ = side / HOOK_SIDES * math.tau
            points.append((tuple(at[i] + thick * (1.15 * math.cos(round_) * beside[i] + 0.8 * math.sin(round_) * over[i]) for i in range(3)),
                           _on(TOOTH_BOXES[picture], BONE_FROM + (BONE_TO - BONE_FROM) * s, 0.06 + 0.88 * side / HOOK_SIDES, 0.0)))
    return _grid(points, HOOK_RINGS, HOOK_SIDES, first)


def hooks():
    points: list = []
    for row, (along, out) in enumerate(COLLAR):
        for side in range(COLLAR_SIDES + 1):
            turn = side / COLLAR_SIDES * math.tau
            # GROWN AND NOT TURNED ON A LATHE: a lump under each hook.
            lump = out * (1 + 0.13 * math.sin(5 * turn + 0.4) + 0.07 * math.sin(3 * turn + row))
            points.append(((lump * math.cos(turn), lump * math.sin(turn), along + 0.8 * math.sin(2 * turn + 1)),
                           _on(TOOTH_BOXES[1], BONE_FROM + 0.4 * row / (len(COLLAR) - 1), 0.06 + 0.88 * side / COLLAR_SIDES, 0.0)))
    faces = _grid(points, len(COLLAR) - 1, COLLAR_SIDES, 0)
    for one in HOOKS:
        faces += _hook(points, *one)
    return faces


def column():
    points = []
    for ring in range(COLUMN_RINGS + 1):
        high = ring / COLUMN_RINGS
        # IT CLOSES OVER THE SPEAR at the top.
        out = 10.0 if ring < COLUMN_RINGS else 0.0
        for side in range(COLUMN_SIDES + 1):
            turn = side / COLUMN_SIDES * math.tau
            points.append(((out * math.cos(turn), out * math.sin(turn), 100.0 * high), (side / COLUMN_SIDES, high)))
    return _grid(points, COLUMN_RINGS, COLUMN_SIDES, 0)


SHAPES = {"SM_Void_Hooks": hooks, "SM_Void_Column": column}
