"""The town's houses by name: eight whole, four ruins, three kept low, three heaps of what fell. Each is one body with one slot, its front toward -y.

    python void_piece_houses.py                 names, triangles, sizes, cells

THE GAME'S PLAN GIVES A HOUSE 2 x 2, 3 x 2, 2 x 3, 3 x 3, 4 x 3 or 3 x 4 cells of 4 m. One roof over 12 m of depth would be 7.5 m high and cost 20,000
triangles, so the forms here are for two cells of depth under one ridge (`cells` below), and the large plots take two of them: 4 x 3 is two of 2 x 3,
3 x 4 two of 3 x 2, 3 x 3 one of 3 x 2 with a low wall or a heap before or behind it.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_town_plan as planning  # noqa: E402
from void_piece_house import Body, House  # noqa: E402

#: name: half its length along the ridge, half its depth, seed, how whole its roof is, what else `House` is told; `cells` across and deep.
WHOLE = {
    "house_1": ((535, 318), 7101, 1.45, {"door": -150, "reach": 0}, (3, 2)),
    "house_2": ((500, 300), 7212, 0.62, {"door": 190, "fallen": (-0.95, 0.9), "reach": 230, "plastered": 0.2, "much": 0.7}, (3, 2)),
    "house_3": ((510, 322), 7333, 0.95, {"door": 60, "fallen": (-1.0, 0.1), "reach": 250, "gable_front": True, "much": 0.6}, (2, 3)),
    "house_4": ((335, 325), 7447, 1.40, {"door": 90, "reach": 0, "plastered": 0.34}, (2, 2)),
    "house_5": ((328, 290), 7556, 0.58, {"door": -70, "fallen": (-0.9, -0.9), "reach": 190, "gable_front": True}, (2, 2)),
    "house_6": (None, 5, None, {"plastered": 0.2}, (2, 2)),
    "house_7": ((440, 330), 7778, 0.72, {"door": 0, "fallen": (0.9, -0.85), "reach": 270, "plastered": -0.2}, (3, 2)),
    "house_8": ((430, 245), 7881, 0.88, {"door": 40, "fallen": (-0.9, 0.8), "reach": 150, "gable_front": True, "plastered": -1.0}, (2, 3)),
}
RUIN = {
    "ruin_1": ((520, 310), 8101, 0.5, {"door": 200, "fallen": (-0.9, -0.9), "reach": 700, "plastered": 0.1}, (3, 2)),
    "ruin_2": ((335, 320), 8212, 0.5, {"door": -60, "fallen": (0.9, -0.9), "reach": 480}, (2, 2)),
    "ruin_3": ((330, 300), 8323, 0.5, {"door": 80, "fallen": (0.0, -0.2), "reach": 355, "plastered": -0.05}, (2, 2)),
    "ruin_4": ((500, 300), 8434, 0.5, {"door": 20, "fallen": (0.9, 0.6), "reach": 640, "gable_front": True}, (2, 3)),
}
LOW = {
    "low_1": ((520, 315), 9101, 0.5, {"door": -120}, (3, 2)),
    "low_2": ((330, 320), 9212, 0.5, {"door": 80}, (2, 2)),
    "low_3": ((340, 180), 9323, 0.5, {"door": 0}, (2, 1)),
    "low_4": ((520, 315), 9434, 0.5, {"door": 150}, (3, 2)),
    "low_5": ((330, 320), 9545, 0.5, {"door": -90}, (2, 2)),
}
#: Where nothing is left of a low wall: the middle and the radius of each gap, in the house's own places.
GAPS = {"low_4": ((-520, 190, 170), (-90, -315, 120), (330, 315, 190)), "low_5": ((330, -210, 185), (-130, 320, 150), (-330, -60, 75))}
#: name: seed, half its length, half its depth, stones, broken pieces, slates; a long one before a wall, one round a corner, one alone
HEAPS = {"heap_1": (51, 260, 95, 44, 44, 90), "heap_2": (52, 190, 190, 40, 46, 100), "heap_3": (53, 130, 110, 50, 40, 70)}
CELLS = {name: row[4] for group in (WHOLE, RUIN, LOW) for name, row in group.items()}
CATALOGUE = (*WHOLE, *RUIN, *LOW, *HEAPS)


def heap(name):
    seed, wide, deep, *many = HEAPS[name]
    rng, body = np.random.default_rng(seed), Body()
    q = rng.normal(0, 0.42, (900, 2)) * (wide, deep)
    if name == "heap_2":
        # ROUND A CORNER: two arms of it, along its left and its back.
        arm = rng.random(len(q)) < 0.5
        q = np.where(arm[:, None], np.c_[-120 + 0.5 * q[:, 0], rng.uniform(-170, 130, len(q))], np.c_[rng.uniform(-130, 170, len(q)), 120 + 0.5 * q[:, 1]])
        up = 26 * np.exp(-np.minimum(np.abs(q[:, 0] + 120), np.abs(q[:, 1] - 120)) / 34)
    else:
        up = 34 * np.exp(-1.6 * np.hypot(*(q / (wide, deep)).T))
    House.lie(None, body, rng, q, up, *many)
    return body


def piece(name):
    """Its corners (cm), four-sided faces, tones, and places on the houses' pictures (cm)."""
    if name in HEAPS:
        return heap(name).all()
    half, seed, whole, more, _ = (WHOLE | RUIN | LOW)[name]
    if half is None:
        frame = planning.make_plan(4).houses[seed]
        more = more | {"door": planning.door_of(frame)}
    else:
        # ITS PLACE only feeds the dice of its noise: each form another stretch of them.
        frame = planning.House(np.array((seed * 7.0, seed * 3.0)), np.array(half, float), 0.0, name in LOW, seed, whole)
    if name in GAPS:
        def held(p):
            """Whether the wall still stands there; the line between is ragged."""
            q = p[:, :2] - frame.middle
            return np.min([np.hypot(*(q - g[:2]).T) + 16 * np.sin(q @ (0.11, 0.17) + k) - g[2] for k, g in enumerate(GAPS[name])], 0) > 0
        more = more | {"held": held}
    if name in RUIN:
        more = more | {"roofless": True, "much": 0.31}
    house = House(frame, **more)
    body = house.make()
    dice = np.random.default_rng(seed + 3)
    for x, y, reach in GAPS.get(name, ()):
        # WHAT STOOD THERE lies round the gap, most of it on its two sides.
        q = np.array((x, y)) + dice.normal(0, 0.45, (50, 2)) * (reach if abs(y) > abs(x) * 0.7 else 70, 70 if abs(y) > abs(x) * 0.7 else reach)
        House.lie(None, body, dice, q, np.full(len(q), 5.0), 6, 10, 4)
    corners, faces, tone, laid = body.all()
    if more.get("gable_front"):
        corners = np.c_[corners[:, 1], -corners[:, 0], corners[:, 2]]
    return corners, faces, tone, laid


if __name__ == "__main__":
    for name in CATALOGUE:
        c, f, *_ = piece(name)
        print(f"{name:8} {2 * len(f):6,} triangles, {c.min(0).round().astype(int)} to {c.max(0).round().astype(int)}, cells {CELLS.get(name, '')}")
