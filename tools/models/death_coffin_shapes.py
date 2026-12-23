"""The coffin of a funeral procession, as numbers only: whole on its two carrying poles, and fallen and broken open.

    carried_coffin    nought is the middle between the poles at the height of the hands that carry them. The foot goes first, toward +X
    fallen_coffin     the same coffin on the floor, nought on the floor below its middle

Directions, sizes and what a corner knows are those of `death_shapes.py`. `along` is the height from the lowest corner to the highest, and
`phase` counts the boards, the irons and the poles, so that a material can move one alone.
"""

from __future__ import annotations

import numpy as np
from death_grave_shapes import plank, torn
from death_shapes import TAU, hose, numbered, placed, sheet, to_and_fro
from field import noise
from skill_shapes import Body, join

#: Along the coffin: where its boards have a row of corners, half its width there, and the height of its boards.
ROWS = np.linspace(-110, 110, 9)
WIDE = np.interp(ROWS, (-110, -55, 110), (21.0, 34.0, 19.0))
BOTTOM, HIGH, RIDGE = 10.4, 31.0, 8.5
#: The poles: how far from the middle, how thick, and where they end.
APART, THICK, BACK, FRONT = 44.0, 4.2, -172.0, 170.0
BARS = (-66.0, 4.0, 72.0)
BANDS = (-76.0, -8.0, 66.0)


def _in_the_wood(rows, rng):
    """A place in the picture for each row: up and down again, so that no board stretches a metre of picture over two."""
    return to_and_fro((np.arange(rows) + rng.integers(0, 8)) / 4)


def _line(y, z, rows=ROWS):
    return np.stack(np.broadcast_arrays(rows, y, z), -1).astype(float)


def outline(x):
    """The coffin cut across at x, from the lower left corner over the lid to the lower right one: side and height."""
    w = float(np.interp(x, ROWS, WIDE))
    top = BOTTOM + HIGH
    half = np.array(((-w, BOTTOM - 0.4), (-w - 1.8, top + 0.6), (-0.5 * w, top + RIDGE + 1.6)))
    return np.vstack((half, half[::-1] * (-1, 1)))


def _board(left, right, away, rng, ends, u, dark=0.42) -> Body:
    """A board of the coffin: old and dark outside, `fold` being its darkness, and nearly black inside."""
    one = plank(left, right, away, 2.2, rng, ends, u=u)
    side = np.shape(left)[0] * 4
    one.fold[:] = dark + rng.uniform(-0.12, 0.10)
    one.fold[side : 2 * side] = 0.80
    return one


def _box(rng, broken) -> list[Body]:
    """Floor, sides and ends. Broken, one side has lost its upper board and the head end is gone."""
    top, parts = BOTTOM + HIGH, []

    def add(left, right, away, ends=None):
        ends = ends or (rng.uniform(-1.8, 1.2, 4), rng.uniform(-1.2, 1.8, 4))
        parts.append(_board(left, right, away, rng, ends, _in_the_wood(len(left), rng)))

    split = rng.uniform(-4, 4)
    add(_line(-WIDE + 1, BOTTOM), _line(split - 0.5, BOTTOM), (0, 0, -1))
    add(_line(split + 0.5, BOTTOM), _line(WIDE - 1, BOTTOM), (0, 0, -1))
    for sign in (-1, 1):
        middle = BOTTOM + HIGH * (0.55, 0.44)[sign > 0]
        add(_line(sign * WIDE, BOTTOM), _line(sign * (WIDE + 0.8), middle - 0.5), (0, sign, 0))
        if broken and sign < 0:
            # OF THE UPPER BOARD only the foot's end still holds.
            add(_line(sign * (WIDE + 1.0), middle + 0.5)[6:], _line(sign * (WIDE + 1.8), top)[6:], (0, sign, 0), ends=(torn(rng, deep=11), None))
        else:
            add(_line(sign * (WIDE + 1.0), middle + 0.5), _line(sign * (WIDE + 1.8), top), (0, sign, 0))
    for k, sign in ((0, -1), (-1, 1)):
        if broken and k == 0:
            continue
        w, x = WIDE[k] + 2.4, sign * 111.5
        z = np.array((BOTTOM - 1.5, BOTTOM + 14.0, top, top + RIDGE - 0.5))
        half = np.array((w, w + 0.5, w + 1.0, 0.5 * w))
        parts.append(_board(np.stack((0 * z + x, -half, z), 1), np.stack((0 * z + x, half, z), 1), (sign, 0, 0), rng, (None, None), np.linspace(0.1, 0.55, 4)))
    return parts


def _lid(rng, broken) -> list[Body]:
    """Four boards: two that slope and two on the ridge. Broken, one hangs on and the others are splintered stumps at the foot."""
    top, high, parts = BOTTOM + HIGH + 1.8, BOTTOM + HIGH + RIDGE + 1.0, []
    split = rng.uniform(-3, 3)
    lines = (
        (_line(-WIDE - 3.2, top - 0.6), _line(-0.5 * WIDE - 0.6, high), (0, -0.45, 1)),
        (_line(-0.5 * WIDE, high + 0.8), _line(split - 0.5, high + 1.5), (0, 0, 1)),
        (_line(split + 0.5, high + 1.2), _line(0.5 * WIDE, high + 0.5), (0, 0, 1)),
        (_line(0.5 * WIDE + 0.6, high - 0.2), _line(WIDE + 3.2, top - 0.6), (0, 0.45, 1)),
    )
    for k, (left, right, away) in enumerate(lines):
        left, right = left + (rng.uniform(-1, 1), 0, 0), right + (rng.uniform(-1, 1), 0, 0)
        ends = (rng.uniform(-3, 2, 4), rng.uniform(-2, 3, 4))
        if broken and k < 3:
            first = (6, 5, 4)[k]
            left, right, ends = left[first:], right[first:], (torn(rng, deep=12), ends[1])
        parts.append(_board(left, right, away, rng, ends, _in_the_wood(len(left), rng), 0.34))
    return parts


def _nail(at, way, out) -> Body:
    """The head of a nail, five-sided."""
    a = TAU * np.arange(5) / 5
    turn = 1 if np.cross((1, 0, 0), way) @ out > 0 else -1
    ring = at + 1.25 * (np.cos(a)[:, None] * (1, 0, 0) + turn * np.sin(a)[:, None] * way)
    return sheet(np.stack((ring, at + (ring - at) * 0.45 + out * 1.2)), [[0.1], [0.14]], np.linspace(0, 1, 6)[None], "iron", True, (None, at + out * 1.25))


def _band(x, rng, wide=7.4, sprung=0) -> list[Body]:
    """An iron round the coffin, a nail at each corner. `sprung` pieces of it have torn loose: they stand off, more and more."""
    points, parts = outline(x), []
    middle = points.mean(0)
    for k in range(len(points) - 1):
        a, b = points[k], points[k + 1]
        way = (b - a) / np.linalg.norm(b - a)
        out = np.array((way[1], -way[0]))
        out = out if out @ ((a + b) / 2 - middle) > 0 else -out
        if k < sprung - 1:
            continue
        t = np.linspace(0, 1, 5 if k == sprung - 1 else 2)[:, None]
        run = a + (b - a) * t + out * (0.9 + (24 * (1 - t) ** 2.0 if k == sprung - 1 else 0))
        run[0] -= way * 0.5
        run[-1] += way * 0.5
        side = x + rng.uniform(-0.8, 0.8)
        left, right = (np.column_stack((np.full(len(run), side + s * wide / 2), run)) for s in (-1, 1))
        first = rng.uniform(0, 0.3)
        parts.append(plank(left, right, (0, *out), 0.9, rng, columns=2, u=first + 0.6 * np.linspace(0, 1, len(run)), box="iron", warp=0.1))
        for t in (0.12, 0.88):
            spot = a + (b - a) * t + out * 0.8
            parts.append(_nail(np.array((side, *spot)), np.array((0, *way)), np.array((0, *out))))
    return parts


def _pole(x, y, seed, z=0.0) -> Body:
    """A young trunk without its bark: a little bent, with knots, hacked off at its ends."""
    rng = np.random.default_rng(seed)
    x = np.asarray(x, float)
    line = np.stack((x, y + 1.6 * np.sin(x / 95 + seed), z + 0.9 * np.sin(x / 70 + 2 * seed)), 1)
    a = TAU * np.arange(9) / 9
    around = np.stack(np.broadcast_arrays(x[:, None] * 0.12, 3 * np.cos(a)[None], 3 * np.sin(a)[None]), -1)
    thick = THICK * (1.0 - 0.10 * (x - x.min()) / np.ptp(x))[:, None] * (1 + 0.14 * noise(around.reshape(-1, 3), 2.2, seed).reshape(len(x), 9))
    line[[0, -1]] += rng.uniform(-0.6, 0.6, (2, 3)) * (0, 1, 1)
    return hose(line, thick, 9, "wood", to_and_fro(np.arange(len(x)) / 4), v=(0.05, 0.60), fold=0.25)


def _splintered(x, y, seed, broken_end) -> Body:
    """A part of a pole whose one end is torn: the wood stands out of it in long points."""
    one = _pole(x, y, seed)
    rng = np.random.default_rng(seed + 7)
    end = len(x) - 1 if broken_end > 0 else 0
    # THE LAST RING of corners and its middle: each reaches differently far.
    own = np.arange(end * 9, end * 9 + 9)
    one.open[own, 0] += broken_end * rng.permutation(np.linspace(-5, 15, 9))
    tip = len(x) * 9 + (1 if broken_end > 0 else 0)
    one.open[tip, 0] -= broken_end * 4
    one.shut[:] = one.open
    return one


def _lashing(x, y, seed) -> Body:
    """Rope that holds a cross bar on a pole: three rounds, not beside each other."""
    rng = np.random.default_rng(seed)
    t = np.linspace(0, 1, 19)
    a = TAU * 3 * t + rng.uniform(0, 6)
    lean = np.sin(a * 0.5 + seed)
    line = np.stack((x + 4.7 * np.cos(a), y + 3.4 * lean + 0.8 * np.cos(a), 3.4 + 8.0 * np.sin(a)), 1)
    return hose(line, np.full(19, 0.95), 4, "rope", to_and_fro(t * 1.4))


def _bar(x, half, seed) -> Body:
    y = np.array((-half, -half * 0.5, 0, half * 0.55, half))
    rng = np.random.default_rng(seed)
    line = np.stack((x + rng.uniform(-1.4, 1.4, 5), y, np.full(5, THICK + 2.9)), 1)
    return hose(line, np.array((2.9, 3.1, 2.8, 3.0, 2.7)), 7, "wood", np.linspace(0, 0.9, 5), v=(0.3, 0.75), fold=0.35)


def _rags(rng, x, y, z, long, many=2) -> list[Body]:
    """Burial linen that hangs out over the edge at the side -Y, where it is caught under the lid."""
    parts = []
    for k in range(many):
        t = np.linspace(0, 1, 7)
        wide = rng.uniform(9, 12) * (1 - 0.15 * t)
        at = x + k * rng.uniform(7, 9) + 3 * np.sin(2.5 * t + k)
        out = y - np.interp(t, (0, 0.12, 1), (-7, 1.6, 3.0 + 2 * k)) - 1.2 * np.sin(4 * t + k)
        down = z + np.interp(t, (0, 0.12, 0.2, 1), (1.0, 0.5, -3, -long * (1, 0.55, 0.8)[k]))
        across = np.linspace(-0.5, 0.5, 5)
        fold = 1.1 * np.sin(across * 8 + k)[None] * t[:, None]
        corners = np.stack((at[:, None] + wide[:, None] * across[None], out[:, None] - fold, np.repeat(down[:, None], 5, 1)), -1)
        parts.append(sheet(corners, (k % 3 + 0.02 + 0.96 * (across[None] + 0.5)) / 3, 1 - t[:, None], "linen", fold=0.35))
    return parts


def _finished(parts, seed) -> Body:
    rng = np.random.default_rng(seed)
    made = join([numbered(one, k, rng) for k, one in enumerate(parts)])
    z = made.open[:, 2]
    made.along[:] = np.clip((z - z.min()) / np.ptp(z), 0, 1)
    return made


def carried_coffin() -> Body:
    rng = np.random.default_rng(3701)
    x = np.linspace(BACK, FRONT, 13)
    parts = _box(rng, False) + _lid(rng, False)
    for at in BANDS:
        parts += _band(at, rng)
    parts += [_pole(x + (0, 5)[k], sign * APART, 3 + k) for k, sign in enumerate((-1, 1))]
    parts += [_bar(at, APART + (9, 12, 8)[k], 20 + k) for k, at in enumerate(BARS)]
    parts += [_lashing(at, sign * APART, 30 + 2 * k + (sign > 0)) for k, at in enumerate(BARS) for sign in (-1, 1)]
    parts += _rags(rng, 16.0, -float(np.interp(20, ROWS, WIDE)) - 3.0, BOTTOM + HIGH + 0.4, 46.0, 3)
    return _finished(parts, 3702)


def rolled(degrees, about="x"):
    a = np.radians(degrees)
    c, s = np.cos(a), np.sin(a)
    return np.array({"x": ((1, 0, 0), (0, c, -s), (0, s, c)), "y": ((c, 0, s), (0, 1, 0), (-s, 0, c)), "z": ((c, -s, 0), (s, c, 0), (0, 0, 1))}[about])


def fallen_coffin() -> Body:
    """It fell on its side -Y: the pole there is snapped, the lid is burst open from the head, and an iron has sprung off."""
    rng = np.random.default_rng(3711)
    parts = _box(rng, True) + _lid(rng, True)
    parts += _band(BANDS[2], rng) + _band(BANDS[1], rng, sprung=4) + _band(BANDS[0], rng, sprung=5)
    parts += _rags(rng, -52.0, -float(np.interp(-46, ROWS, WIDE)) - 1.0, BOTTOM + 17.0, 30.0, 3)
    x = np.linspace(BACK, FRONT, 13)
    parts += [_pole(x + 5, APART, 4), _bar(BARS[1], APART + 10, 21), _bar(BARS[2], APART + 8, 22), _lashing(BARS[1], APART, 33), _lashing(BARS[2], APART, 35)]
    body_ = placed(join([numbered(one, k, rng) for k, one in enumerate(parts)]), rolled(6.0) @ rolled(0.8, "y"))
    # WHAT CAME OFF lies on the floor: both parts of the pole, a cross bar, a board of the lid and one of the side.
    loose = [
        placed(_splintered(x[:7], 0.0, 3, 1), rolled(-7, "z"), (-6, -66, THICK)),
        placed(_splintered(x[7:], 0.0, 3, -1), rolled(13, "z"), (6, -62, THICK)),
        placed(_bar(0.0, APART + 9, 20), rolled(38, "z") @ rolled(3), (-128, -6, -THICK + 0.6)),
    ]
    board = _board(_line(-9.0, 0.0, ROWS[:6]), _line(9.0, 0.0, ROWS[:6]), (0, 0, 1), rng, (rng.uniform(-2, 2, 4), torn(rng, deep=13)), _in_the_wood(6, rng))
    loose.append(placed(board, rolled(-24, "z") @ rolled(5), (-66, -96, 5.4)))
    board = _board(_line(-7.0, 0.0, ROWS[2:7]), _line(7.0, 0.0, ROWS[2:7]), (0, 0, 1), rng, (torn(rng, deep=9), torn(rng, deep=12)), _in_the_wood(5, rng))
    loose.append(placed(board, rolled(28, "z") @ rolled(-4), (-104, 62, 4.6)))
    body_ = placed(body_, move=(0, 0, 0.3 - body_.open[:, 2].min()))
    count = len(parts)
    made = join([body_, *(numbered(one, count + k, rng) for k, one in enumerate(loose))])
    z = made.open[:, 2]
    made.along[:] = np.clip((z - z.min()) / np.ptp(z), 0, 1)
    return made


#: Every model of the procession, and how many triangles it may have.
MODELS = {"coffin_carried": (carried_coffin, 5000), "coffin_fallen": (fallen_coffin, 5000)}
