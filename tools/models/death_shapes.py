"""Death's bones, linen, iron and faces, as numbers only: no Blender in here.

THE FRONT IS +X AND UP IS +Z, in centimetres, and every piece has its fixed end at nought unless its text says otherwise. What a corner
knows (`death_models_agreed_with_skill_models_2026-12-23.md`, agreed with the session that makes Death's materials):

    `along`   how far from the fixed end, 0 to 1: vertex colour red, and the first number of the second picture place
    `phase`   the piece's number (0, 1, 2 ...) plus a random share below 0.95: the second number of the second picture place
    `glow`    how far a corner goes with the jaw, 0 to 1: vertex colour green. Only a face has one
    `fold`    how deep in an eye socket it lies, 0 to 1: vertex colour blue, for the cold light

The pictures' third file holds how rough, how shaded, and in blue where there is cloth at all: linen is torn by that and not by corners.
"""

from __future__ import annotations

import numpy as np
from field import noise, ridges, spline
from skill_shapes import ALONE, Body, _grid, body, join, step

#: Where each part lies in the one shared picture: left, bottom, wide, high. The free place is at 0.375, 0.
BOXES = {
    "cloth": (0.0, 0.5, 0.5, 0.5),
    "face": (0.5, 0.5, 0.25, 0.5),
    "linen": (0.75, 0.5, 0.25, 0.5),
    "shaft": (0.0, 0.375, 1.0, 0.125),
    "knife": (0.0, 0.25, 0.5, 0.125),
    "iron": (0.5, 0.25, 0.5, 0.125),
    "rope": (0.0, 0.1875, 0.5, 0.0625),
    "horn": (0.0, 0.125, 0.5, 0.0625),
    "marrow": (0.0, 0.0, 0.125, 0.125),
    "teeth": (0.125, 0.0, 0.25, 0.125),
    "skull": (0.5, 0.0, 0.25, 0.25),
    "wood": (0.75, 0.0, 0.25, 0.125),
    "grass": (0.75, 0.125, 0.25, 0.125),
}
TAU = 2 * np.pi


def sheet(corners, u, v, box, closed=False, tips=(None, None), flip=False, **known) -> Body:
    """Rows of corners as one skin. `u` and `v`, 0 to 1 in the box, have one column more than the corners when the skin is closed round.

    `tips` closes the first and the last row with a point. What a corner knows may be given as one number, one a row or one a corner.
    """
    corners = np.asarray(corners, float)
    rows, columns = corners.shape[:2]
    wide = columns + 1 if closed else columns
    u, v = (np.broadcast_to(np.asarray(k, float), (rows, wide)) for k in (u, v))
    x0, y0, w, h = BOXES[box] if isinstance(box, str) else box
    spot = lambda a, b: (x0 + w * (0.006 + 0.988 * float(a)), y0 + h * (0.02 + 0.96 * float(b)))  # noqa: E731
    faces, places = [], []
    for i in range(rows - 1):
        for j in range(wide - 1):
            n = (j + 1) % columns
            faces.append((i * columns + j, i * columns + n, (i + 1) * columns + n, (i + 1) * columns + j))
            places.append(tuple(spot(u[p, q], v[p, q]) for p, q in ((i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j))))
    points = [corners.reshape(-1, 3)]
    values = {name: list(np.broadcast_to(np.asarray(value, float).reshape(-1, 1) if np.ndim(value) == 1 else value, (rows, columns)).ravel()) for name, value in known.items()}
    for end, tip in enumerate(tips):
        if tip is None:
            continue
        row, last = (rows - 1 if end else 0), sum(len(p) for p in points)
        points.append(np.asarray(tip, float).reshape(1, 3))
        for name in values:
            values[name].append(float(np.mean(values[name][row * columns : (row + 1) * columns])))
        for j in range(wide - 1):
            n = (j + 1) % columns
            pair = (row * columns + j, row * columns + n) if end else (row * columns + n, row * columns + j)
            faces.append((*pair, last))
            spots = [spot(u[row, j], v[row, j]), spot(u[row, j + 1], v[row, j + 1])]
            places.append((*(spots if end else spots[::-1]), spot(u[row].mean(), (v[row, j] + v[row, j + 1]) / 2)))
    if flip:
        faces, places = [f[::-1] for f in faces], [p[::-1] for p in places]
    full = np.vstack(points)
    return body(full, full, faces, places, **{name: np.array(value) for name, value in values.items()})


def to_and_fro(x):
    """0 to 1 and back again, so that a long thing can use a short picture without a break."""
    return np.abs((np.asarray(x, float) + 1) % 2 - 1)


def frames(middle):
    """At each point of a line: two directions across it that do not spin."""
    ahead = np.gradient(np.asarray(middle, float), axis=0)
    ahead /= np.linalg.norm(ahead, axis=1, keepdims=True)
    side = np.cross(ahead[0], (0, 0, 1.0) if abs(ahead[0][2]) < 0.9 else (0, 1.0, 0))
    sides = []
    for way in ahead:
        side = side - (side @ way) * way
        side = side / np.linalg.norm(side)
        sides.append(side)
    sides = np.array(sides)
    return sides, np.cross(ahead, sides)


def hose(middle, thick, sides, box, u, flat=1.0, spin=0.0, tips=True, v=(0.0, 1.0), **known) -> Body:
    """A tube round a line. `thick` is one number a row or one a corner, `flat` squeezes it across, `u` is one number a row."""
    middle = np.asarray(middle, float)
    one, two = frames(middle)
    a = TAU * np.arange(sides) / sides
    thick = np.asarray(thick, float)
    thick = np.broadcast_to(thick[:, None] if thick.ndim == 1 else thick, (len(middle), sides))[..., None]
    turn = a[None] + np.broadcast_to(np.asarray(spin, float).reshape(-1, 1), (len(middle), 1))
    corners = middle[:, None] + thick * (np.cos(turn)[..., None] * one[:, None] + flat * np.sin(turn)[..., None] * two[:, None])
    ends = (middle[0], middle[-1]) if tips is True else (None, None)
    return sheet(corners, np.asarray(u, float)[:, None], np.linspace(*v, sides + 1)[None], box, True, ends, **known)


def numbered(one: Body, number: int, rng) -> Body:
    one.phase[:] = number + rng.uniform(0, 0.95)
    return one


def lengthwise(one: Body, axis=0) -> Body:
    """How far along its own length each corner lies."""
    x = one.open[:, axis]
    one.along[:] = (x - x.min()) / np.ptp(x)
    return one


def placed(one: Body, matrix=None, move=(0, 0, 0)) -> Body:
    one.open = one.open @ (np.eye(3) if matrix is None else np.asarray(matrix, float)).T + np.asarray(move, float)
    one.shut = one.open
    return one


# bones ------------------------------------------------------------------------------------------------------------------------------
#
# A long bone lies along +X, the middle of one joint at 0 and that of the other at 100. The first joint is two knuckles beside each
# other, the second a ball that stands aside on a neck with a knob behind it.

BONE_FROM, BONE_TO = -5.2, 105.0
KNUCKLES = ((0.0, 3.5, 0.3, 4.7), (0.6, -3.3, -0.2, 4.2), (4.5, 0.0, 1.2, 4.0))
HEAD = ((100.0, 2.3, 0.8, 4.9), (92.5, -3.7, 0.2, 3.3), (87.0, -1.6, -1.8, 3.0), (95.0, 0.3, 0.4, 3.6))


def bone_middle(x, kind=0):
    bow, twist = ((2.0, 0.6), (-1.4, 1.3), (1.6, -0.9))[kind]
    t = np.clip(np.asarray(x, float) / 100, 0, 1)
    return np.stack((np.asarray(x, float), twist * np.sin(np.pi * 2 * t), bow * np.sin(np.pi * t)), -1)


def bone_place(turn, x, kind=0, lift=0.0, ends=True):
    """A point on a long bone's surface: the shaft, and the balls of its joints grown together with it."""
    turn, x = np.broadcast_arrays(np.asarray(turn, float), np.asarray(x, float))
    stout = (1.0, 0.90, 1.05)[kind]
    # THE SHAFT is three-sided with a crest along one side, and thinnest a little before its middle.
    r = stout * (2.75 + 0.95 * ((x - 44) / 50) ** 2) * (1 + 0.075 * np.cos(3 * turn + 0.7 + 0.012 * x) + 0.11 * np.exp(-(((turn - 2.2 + np.pi) % TAU - np.pi) / 0.42) ** 2))
    r = np.where(x < 0, 3.6 * np.sqrt(np.clip(1 - (x / BONE_FROM) ** 2, 0, 1)), r)
    r = np.where(x > 98, r * np.sqrt(np.clip(1 - ((x - 98) / (BONE_TO - 98)) ** 2, 0, 1)), r)
    whole = np.exp(np.clip(r, 0.05, None) * 2.2)
    for at, y, z, ball in (*KNUCKLES, *HEAD) if ends else ():
        flat = ball**2 - (x - at) ** 2
        b = y * np.cos(turn) + z * np.sin(turn)
        inside = flat - y * y - z * z + b * b
        reach = np.where((flat > 0) & (inside > 0), b + np.sqrt(np.maximum(inside, 0)), 0.0)
        whole = whole + np.exp(np.clip(reach * stout, 0, None) * 2.2) - 1
    r = np.log(whole) / 2.2
    r = r + lift
    return bone_middle(x, kind) + np.stack((0 * r, r * np.cos(turn), r * np.sin(turn)), -1)


BONE_STOPS = np.array((-4.6, -2.8, 0.6, 4.6, 8.5, 15, 27, 42, 58, 72, 81, 87, 91.5, 95.5, 100, 103.0))


def long_bone(kind=0, sides=10, stops=BONE_STOPS) -> Body:
    turn = TAU * np.arange(sides) / sides
    stops = np.asarray(stops, float)
    corners = bone_place(turn[None], stops[:, None], kind)
    tips = [bone_middle(x, kind) + (0, corners[k, :, 1].mean() - bone_middle(stops[k], kind)[1], 0) for k, x in ((0, BONE_FROM), (-1, BONE_TO))]
    u = (stops - BONE_FROM) / (BONE_TO - BONE_FROM)
    return sheet(corners, u[:, None], np.linspace(0, 1, sides + 1)[None], "shaft", True, tips, along=np.clip(stops / 100, 0, 1))


def broken_bone(kind=2, sides=10) -> Body:
    """The last of the three: broken off, a long splinter on one side that ends in a point at 100, and the hollow inside to be seen."""
    turn = TAU * np.arange(sides) / sides
    stops = np.array((*BONE_STOPS[:8], 60.0))
    outer = bone_place(turn[None], stops[:, None], kind)
    # HOW FAR EACH STRIP OF THE WALL REACHES: no two alike, one of them the point.
    reach = np.array((78, 71, 75, 66, 72, 69, 83, 91, 100, 90))[:sides].astype(float)
    late = []
    for t in (0.45, 0.8, 1.0):
        x = 60 + (reach - 60) * t
        ring = bone_place(turn, x, kind, ends=False)
        # THE POINT DRAWS TOGETHER toward its own strip of the wall.
        near = (reach.max() - reach) / np.ptp(reach)
        to = bone_place(turn[8], x, kind, ends=False)
        late.append(ring + (to - ring) * (0.55 * t**2 * step(x, 80, 100) * (near > 0))[:, None])
    outer = np.concatenate((outer, np.array(late)))
    x = outer[..., 0]
    u = np.where(x < 60, x, 120 - x) - BONE_FROM
    u = np.concatenate((u, u[:, :1]), 1) / (BONE_TO - BONE_FROM)
    made = [sheet(outer, u, np.linspace(0, 1, sides + 1)[None], "shaft", True, (bone_middle(BONE_FROM, kind), None))]
    middle = bone_middle(outer[-1, :, 0], kind)
    inner = np.stack((outer[-1], middle + (outer[-1] - middle) * 0.62 - (2.5, 0, 0), bone_place(turn, np.full(sides, 58.0), kind, ends=False) * (1, 0.45, 0.45)))
    made.append(sheet(inner, np.array((0.0, 0.35, 1.0))[:, None], np.linspace(0, 1, sides + 1)[None], "marrow", True, (None, bone_middle(56.0, kind))))
    made = join(made)
    made.along = np.clip(made.open[:, 0] / 100, 0, 1)
    return made


def bones(seed=1) -> Body:
    """The bone that comes out of the floor: three long bones at the same place, the third broken to a point."""
    rng = np.random.default_rng(seed + 2000)
    return join([numbered(one, k, rng) for k, one in enumerate((long_bone(0), long_bone(1), broken_bone(2)))])


def splinter(seed: int) -> Body:
    """A piece of a bone's wall: rounded outside, hollow and dark inside, both ends broken. Its middle lies at nought."""
    rng = np.random.default_rng(seed + 2100)
    long = (5.0, 8.0, 11.5, 15.5, 20.0, 25.0)[(seed - 1) % 6]
    thick = 0.75 + 0.085 * long
    t = np.array((0.0, 0.14, 0.45, 0.78, 1.0))
    open_ = np.array((0.06, rng.uniform(0.7, 1.0), 1.0, rng.uniform(0.5, 0.85), 0.05)) * rng.uniform(1.1, 1.7)
    drift = rng.uniform(-0.5, 0.5) * (t - 0.5) * 2
    a = drift[:, None] + open_[:, None] * np.linspace(-1, 1, 5)[None]
    x = (t[:, None] - 0.5) * long + 0.10 * long * np.sin(3 * a + seed) * (np.array((0.4, 1, 0.3, 1, 0.4))[:, None])
    bow = 0.05 * long * np.sin(np.pi * t)[:, None]
    outside = np.stack((x, thick * np.sin(a), thick * (np.cos(a) - 0.75) + bow), -1)
    first = rng.uniform(0.15, 0.55)
    made = [sheet(outside, first + t[:, None] * long / 110, 0.5 + a / TAU, "shaft", flip=True)]
    inside = outside[:, [0, 2, 4]].copy()
    inside[:, 1, 2] -= 0.62 * thick * np.minimum(open_, 1)
    made.append(sheet(inside, np.linspace(0.05, 0.6, 5)[:, None], np.array((0.0, 0.25, 0.5))[None], "marrow"))
    return numbered(lengthwise(join(made)), 0, rng)


def rib(seed=1, sides=6) -> Body:
    rng = np.random.default_rng(seed + 2200)
    a = np.radians(np.array((-8, 6, 24, 48, 76, 104, 130, 150)))
    line = np.stack((10.5 * np.sin(a) - 6, 0.9 * np.sin(a * 1.3), 9.5 * np.cos(a) - 1), 1)
    thick = np.array((0.95, 0.70, 0.92, 1.0, 0.95, 0.90, 0.80, 0.45)) * 1.05
    return numbered(lengthwise(hose(line, thick, sides, "shaft", 0.22 + 0.22 * np.linspace(0, 1, 8), 0.50)), 0, rng)


def vertebra(seed=1) -> Body:
    """The drum of a backbone along X with a long thorn behind it and one to each side."""
    rng = np.random.default_rng(seed + 2300)
    x = np.array((-1.7, 0.1, 1.6))
    parts = [hose(np.stack((x, 0 * x, 0 * x), 1), np.array((2.5, 2.0, 2.4)), 7, "shaft", np.array((0.0, 0.035, 0.07)))]
    for tip, root, thick in (((-3.8, 0.3, 7.6), (0.2, 0, 1.4), 1.15), ((-0.6, 5.2, 2.6), (0.2, 1.1, 1.1), 0.95), ((-1.0, -4.9, 2.9), (0.1, -1.1, 1.1), 0.9)):
        root, tip = np.array(root), np.array(tip)
        line = np.stack([root + (tip - root) * t + np.array((0.5, 0, 0)) * np.sin(np.pi * t) for t in (0, 0.55, 0.93)])
        parts.append(hose(line, thick * np.array((1.1, 0.72, 0.85)), 4, "shaft", np.array((0.92, 0.87, 0.80)), 0.75, tips=False))
        # Only the outer end is closed: the inner one lies in the drum.
        ring, tip_at = parts[-1].open[-4:], len(parts[-1].open)
        parts[-1] = join([parts[-1], _lid(ring, tip * 1.02, "shaft", 0.79)])
        assert tip_at == 12
    return numbered(lengthwise(placed(join(parts), move=(0.3, 0, -1.5))), 0, rng)


def _lid(ring, tip, box, u) -> Body:
    many = len(ring)
    corners = np.vstack((ring, tip))
    x0, y0, w, h = BOXES[box]
    spots = [(x0 + w * u, y0 + h * (0.1 + 0.8 * k / many)) for k in range(many + 1)]
    faces = [(k, (k + 1) % many, many) for k in range(many)]
    return body(corners, corners, faces, [(spots[k], spots[k + 1], ((spots[k][0] + 0.004), (spots[k][1] + spots[k + 1][1]) / 2)) for k in range(many)])


def small_bone(seed=1) -> Body:
    """A whole bone of a hand or a forearm, 24 cm, its middle at nought."""
    rng = np.random.default_rng(seed + 2400)
    made = long_bone(1, 6, (-4.0, 1.5, 9, 26, 54, 80, 90, 97, 102.5))
    return numbered(lengthwise(placed(made, np.diag((0.24, 0.31, 0.31)), (-12, 0, -0.3))), 0, rng)


# a skull ----------------------------------------------------------------------------------------------------------------------------


def bumps(y, z, where, deep, wide, high=None):
    """A soft hill, or a hollow when `deep` is below nought, on both sides of the face."""
    high = high or wide
    return deep * np.exp(-(((np.abs(y) - where[0]) / wide) ** 2) - ((z - where[1]) / high) ** 2)


BREAK = np.array((-0.62, 0.52, 0.59)), 5.6  # the plane that the blow took off: its direction, and how far from the middle


def skull_place(round_, up, lift=0.0, fine=False):
    """A skull without its jaw, looking along +X, the back of its left side broken in. `round_` and `up` are degrees."""
    a, b = np.broadcast_arrays(np.radians(np.asarray(round_, float)), np.radians(np.asarray(up, float)))
    way = np.stack((np.cos(b) * np.cos(a), np.cos(b) * np.sin(a), np.sin(b)), -1)
    r = 1 / np.linalg.norm(way / np.array((9.6, 7.2, 8.2)), axis=-1)
    x, y, z = np.moveaxis(way * r[..., None], -1, 0)
    front = step(x, 0.5, 4.5)
    # A FACE BELOW THE BROW: narrower than the head, with a flat front down to the upper teeth.
    r = r * (1 - 0.13 * step(-z, 1.5, 7) * step(np.abs(y), 1, 6)) + front * (
        bumps(y, z, (3.2, 1.7), 0.9, 2.4, 0.9) + bumps(y, z, (3.3, -1.3), -4.6, 1.75, 1.6) + bumps(y, z, (5.4, -3.6), 1.1, 1.5, 1.2) + bumps(y, z, (0.4, -4.4), -2.8, 0.8, 1.35)
        + bumps(y, z, (0, -1.8), 0.9, 0.8, 1.3) + bumps(y, z, (0, -7.2), 1.5, 2.6, 1.3) + bumps(y, z, (4.8, -6.6), -1.5, 1.6, 1.6))
    r = r + step(x, -3, 3) * bumps(y, z, (6.8, 1.0), -0.9, 1.6, 2.6)
    # THE BROKEN PLACE: a flat cut with an uneven edge; the fine shape is hollow behind its wall.
    plane, far = BREAK
    lean = np.maximum(way @ plane, 0.05)
    cut = (far + (0.55 * noise(way * 10, 2.6, 5) if fine else 0.0)) / lean
    gone = r - cut
    if fine:
        r = np.where(gone > 0, cut - 4.2 * step(gone, 0.55, 1.1), r)
    else:
        r = np.minimum(r, cut)
    return way * (r + lift)[..., None], gone


def skull(seed=1) -> Body:
    rng = np.random.default_rng(seed + 2500)
    round_ = np.array((-180, -112, -66, -40, -17, 0, 17, 40, 66, 112), float)
    up = np.array((-52, -27, -9, 13, 48), float)
    corners, _ = skull_place(round_[None], up[:, None])
    tips = [skull_place(0.0, k)[0] for k in (-89.0, 89.0)]
    made = sheet(corners, (np.r_[round_, 180.0] + 180)[None] / 360, (up[:, None] + 90) / 180, "skull", True, tips)
    made.places = [tuple((u, BOXES["skull"][1] + (0.004 if f[-1] == 50 else 0.246)) if k == 2 and len(f) == 3 else (u, v) for k, (u, v) in enumerate(p))
                   for f, p in zip(made.faces, made.places, strict=True)]
    return numbered(lengthwise(placed(made, move=(0, 0, 0))), 0, rng)


# linen ------------------------------------------------------------------------------------------------------------------------------


def linen(seed=1, rows=18, columns=4) -> Body:
    """Three torn strips from nought down to -100, 10 cm wide along X, all at the same place. Their picture tears them."""
    rng = np.random.default_rng(seed + 2600)
    down, across = np.linspace(0, 1, rows + 1), np.linspace(0, 1, columns + 1)
    made = []
    for k in range(3):
        corners = np.stack(np.broadcast_arrays((across[None] - 0.5) * 10, 0.6 * (k - 1.0), -100 * down[:, None]), -1)
        made.append(numbered(sheet(corners, (k + 0.02 + 0.96 * across[None]) / 3, 1 - down[:, None], "linen", along=down), k, rng))
    return join(made)


def frayed(at, size):
    """Places turned and shaken, so that a hole made of noise is ragged and does not lie square to the threads."""
    turned_ = at @ np.array(((0.81, 0.59, 0), (-0.59, 0.81, 0), (0.3, 0.2, 1.0))) + (0, 0, 3.3)
    return turned_ + 0.45 * size * np.stack((noise(at, size * 0.55, 201), noise(at, size * 0.55, 202), 0 * at[..., 0]), -1)


def cloth_cover(u, v):
    """Where the burial cloth is, 0 to 1, for places on it from 0 to 1: a ragged hem, slits torn in from it, and moth holes."""
    at = np.stack((u * 200, v * 200, 0 * u), -1)
    inward = 200 * np.minimum(np.minimum(u, 1 - u), np.minimum(v, 1 - v))
    corner = 200 * np.minimum(np.hypot(np.minimum(u, 1 - u), np.minimum(v, 1 - v)), 0.5)
    hem = 8.0 + 9.0 * noise(at, 37, 3) + 2.6 * noise(at, 7, 4) + 1.2 * noise(at, 2.2, 5)
    cover = np.minimum(inward - hem, corner - 11 - 5 * noise(at, 9, 6))
    rng = np.random.default_rng(77)
    around = np.stack((u - 0.5, v - 0.5), -1) * 200
    for k in range(17):
        turn = TAU * (k + rng.uniform(-0.35, 0.35)) / 17
        out = np.array((np.cos(turn), np.sin(turn)))
        edge, long, wide = 100 / np.abs(out).max(), rng.uniform(16, 52), rng.uniform(1.6, 5.0)
        t = around @ out - (edge - long)
        aside = around @ (-out[1], out[0])
        # Only the places beside this slit are worked out: over the whole cloth it took a minute and a half.
        near = (t > 0) & (np.abs(aside) < 22)
        aside = aside[near] - 5 * noise(at[near], 19, 30 + k) - 1.5 * noise(at[near], 4, 60 + k)
        cover[near] = np.minimum(cover[near], np.abs(aside) - wide * (t[near] / long) ** 0.8)
    lie = frayed(at, 9)
    holes = noise(lie, 12, 9) + 0.40 * noise(lie, 4.0, 10)
    return np.minimum(cover, (0.86 - holes) * 9)


def linen_cover(u, v):
    """The same for the three strips side by side; `v` 1 is the end that is fastened."""
    k = np.minimum(np.floor(u * 3), 2)
    x, down = (u * 3 - k - 0.5) * 10, (1 - v) * 100
    at = np.stack((x + 40 * k, down, 0 * x), -1)
    wide = np.choose(k.astype(int), (4.1 - 0.012 * down, 3.4 + 0.5 * np.sin(down / 13), 4.0 - 0.8 * step(down, 35, 60)))
    edges = [wide + 0.9 * noise(np.stack((side * 9 + 70 * k, down, 0 * down), -1), 9, 21) + 0.45 * noise(np.stack((side * 9 + 70 * k, down, 0 * down), -1), 2.1, 22) - side * x for side in (1, -1)]
    long = np.choose(k.astype(int), (93.0, 84.0, 97.0))
    end = long - 13 * np.abs(noise(at * (1, 0, 0), 2.3, 23)) * 1.6 - 7 * np.abs(noise(at * (1, 0, 0), 0.7, 24)) - 0.9 * np.abs(x + np.choose(k.astype(int), (1.5, -2.5, 0.5))) ** 1.3 - down
    cover = np.minimum(np.minimum(*edges), end * 0.5)
    for q, (piece, side, where, deep) in enumerate(((0, 1, 38, 4.5), (0, -1, 66, 5.0), (1, -1, 27, 3.5), (1, 1, 58, 4.8), (2, 1, 47, 5.5), (2, -1, 74, 4.0))):
        # A TEAR runs in from the side and a little down.
        inside = side * x - 3.6 + deep
        slant = down - where - 0.7 * inside - 1.2 * noise(at, 2.5, 40 + q)
        cover = np.where((k == piece) & (inside > 0), np.minimum(cover, np.abs(slant) - 0.42 * inside), cover)
    lie = frayed(at * (1, 0.55, 1), 2.6)
    holes = noise(lie, 3.4, 27) + 0.4 * noise(lie, 1.2, 28)
    cover = np.minimum(cover, (0.90 - holes) * 4)
    # LOOSE THREADS hang where the cloth is gone.
    thread = 0.10 - np.abs((x * 1.15 + 0.5 * noise(at * (0, 1, 0) + (0, 0, 9), 8, 29)) % 1.0 - 0.5) + 0.0
    kept = (np.minimum(*edges) > -0.35) & (end > -9 * np.abs(noise(at * (1, 0, 0), 1.0, 31)) - 1)
    return np.maximum(cover, np.where(kept, thread * 3, -1))


def burial_cloth(seed=1, squares=26) -> Body:
    """Two metres on each side, flat on the floor's level, its middle at nought. `along` is the distance from the middle."""
    rng = np.random.default_rng(seed + 2700)
    t = np.linspace(0, 1, squares + 1)
    corners = np.stack(np.broadcast_arrays((t[:, None] - 0.5) * 200, (t[None] - 0.5) * 200, 0.0), -1)
    # `sheet` turns its front toward (columns x rows); here that is down.
    return numbered(sheet(corners, t[:, None], t[None], "cloth", flip=True, along=np.clip(np.hypot(corners[..., 0], corners[..., 1]) / 141.5, 0, 1)), 0, rng)


# a starved face ------------------------------------------------------------------------------------------------------------------------

FACE_TOP, FACE_CHIN, LIPS, LIPS_WIDE = 24.0, -24.0, -12.0, 6.4
HINGE = np.array((-3.0, 0.0, -3.0))  # the jaw turns about the line through here from side to side


def face_place(round_, z, lift=0.0, fine=False):
    """The front of a starved head, 48 cm high, as a mask from ear to ear. `round_` is in degrees, 0 in front."""
    a, z = np.broadcast_arrays(np.radians(np.asarray(round_, float)), np.asarray(z, float))
    low = (-24, -21, -17, -12, -7, -2, 4, 11, 17, 21.5, 24)
    wide = np.interp(z, low, (3.4, 6.4, 8.6, 10.6, 12.4, 13.6, 14.0, 13.6, 11.6, 7.6, 2.5))
    deep = np.interp(z, low, (8.6, 11.4, 12.2, 12.6, 12.8, 13.2, 13.4, 13.3, 11.6, 8.0, 3.0))
    y = wide * np.sin(a)
    front = step(np.cos(a), 0.05, 0.45)
    crooked = 0.35 * noise(np.stack((y, z, 0 * y), -1), 9, 71)
    out = front * (
        bumps(y, z, (4.6, 8.0), 1.7, 3.6, 1.35) + bumps(y, z, (5.2, 3.6), -6.6, 3.0, 2.7) + bumps(y, z, (8.8, -1.2), 2.4, 2.4, 1.7) + bumps(y, z, (7.0, -8.6), -3.9, 2.5, 4.0)
        + bumps(y, z, (0.0, -20.5), 1.5, 2.6, 2.2) + bumps(y, z, (0, 5.5), -0.8, 1.6, 1.4) + bumps(y, z, (0, -12.0), 1.3, 5.2, 3.0))
    out = out + bumps(y, z, (12.6, 8.5), -1.6, 2.6, 4.2)
    nose = np.clip((7.0 - z) / 11.0, 0, 1) * step(z, -5.6, -3.6)
    out = out + front * (4.0 * nose**0.85 * np.exp(-((y / (0.95 + 0.85 * nose)) ** 2)) + bumps(y, z, (1.15, -5.0), -1.6, 0.75, 0.8))
    out = out + crooked
    if fine:
        # THE MOUTH'S LINE, dark and uneven, and the skin drawn into it from above and below.
        line = LIPS + 0.45 * noise(np.stack((y, 0 * y, 0 * y), -1), 3.0, 72)
        within = step(-np.abs(y), -LIPS_WIDE - 0.4, -LIPS_WIDE + 1.0)
        out = out - 1.7 * within * np.exp(-(((z - line) / 0.42) ** 2)) + 0.35 * within * np.exp(-(((np.abs(z - line) - 1.15) / 0.55) ** 2))
    r = np.stack((deep * np.cos(a), y, z), -1)
    way = np.stack((np.cos(a), np.sin(a) * 0.8, 0 * a), -1)
    return r + way * (out + lift)[..., None]


def jaw_share(y, z, below):
    """How far a corner goes with the jaw: all below the lips' slit, and beside the mouth less and less upward."""
    beside = step(np.abs(y), LIPS_WIDE - 2.0, LIPS_WIDE + 1.6)
    return (1 - beside) * below + beside * step(-np.asarray(z, float), 5.0, 16.0)


def jaw_down(points, share, degrees=30.0):
    """The corners with the jaw let down by so many degrees: what the game's material has to do."""
    a = np.radians(degrees) * np.asarray(share, float)
    x, z = points[:, 0] - HINGE[0], points[:, 2] - HINGE[2]
    return np.stack((x * np.cos(a) + z * np.sin(a) + HINGE[0], points[:, 1], z * np.cos(a) - x * np.sin(a) + HINGE[2]), 1)


def face(seed: int, small=False) -> Body:
    """A soul's face with torn linen behind it, a metre long in all. The small one keeps its mouth shut and has a third of the corners."""
    rng = np.random.default_rng(seed + 2800)
    round_ = np.array((0, 19, 40, 66, 95), float) if small else np.array((0, 6, 12, 19, 26, 34, 44, 57, 74, 95), float)
    round_ = np.r_[-round_[:0:-1], round_]
    upper = (22.8, 17, 9, 3.6, -1.5, -5.8, LIPS) if small else (23.0, 20.5, 16, 11.5, 8.4, 6.2, 3.8, 1.4, -1.0, -3.4, -5.3, -7.6, -10.4, LIPS)
    lower = (LIPS, -20.0, -23.5) if small else (LIPS, -13.6, -16.2, -19.0, -21.5, -23.6)
    parts = []
    for rows, below in ((upper, 0.0), (lower, 1.0)):
        rows = np.array(rows)
        corners = face_place(round_[None], rows[:, None])
        y, z = corners[..., 1], corners[..., 2]
        dark = np.exp(-(((np.abs(y) - 5.2) / 2.6) ** 2) - ((z - 3.6) / 2.3) ** 2)
        parts.append(sheet(corners, (round_[None] + 96) / 192, (rows[:, None] - FACE_CHIN) / (FACE_TOP - FACE_CHIN), "face",
                           glow=np.zeros(y.shape) if small else jaw_share(y, z, below), fold=np.clip(dark * 1.3, 0, 1)))
    if not small:
        lip = [k for k, a in enumerate(round_) if abs(face_place(a, LIPS)[1]) < LIPS_WIDE + 0.3]
        top = face_place(round_[lip], LIPS)
        # THE HOLLOW OF THE MOUTH: from the upper lip back and down to the lower lip, unseen while they lie on each other.
        back = top * (1, 0.8, 1) - (7.5, 0, 0)
        hollow = np.stack((top, back + (0, 0, 0.8), back - (0, 0, 0.8), top))
        share = np.array((0.0, 0.05, 0.85, 1.0))[:, None] * np.ones(len(lip))
        ends = jaw_share(top[:, 1], top[:, 2], 0.0), jaw_share(top[:, 1], top[:, 2], 1.0)
        share[0], share[-1] = ends
        parts.append(sheet(hollow, np.array((0.35, 0.8, 0.9, 0.35))[:, None], np.linspace(0, 1, len(lip))[None], "marrow", flip=True, glow=share))
        for sign, goes in ((1, 0.0), (-1, 1.0)):
            plate = np.stack([top * (1, 0.93, 1) + (-1.25 - 0.4 * k, 0, sign * h) for k, h in enumerate((-0.35, 2.7))])
            rows = np.array((0.02, 0.98)) if sign > 0 else np.array((0.98, 0.02))
            glow = np.broadcast_to(jaw_share(top[:, 1], top[:, 2], goes), plate.shape[:2])
            parts.append(sheet(plate, np.linspace(0, 1, len(lip))[None], np.array((0.02, 0.98))[:, None] if sign > 0 else rows[::-1, None], "teeth", flip=sign < 0, glow=glow))
    made = _welded_with_jaw(join(parts))
    made.phase[:] = 0
    # TORN LINEN BEHIND: strips from the edge of the face backward, each with its own length, wave and drift.
    layers = ((9, 1.0, 0.0),) if small else ((12, 1.0, 0.0), (9, 0.62, 0.5))
    rest = [made]
    number = 1
    for many, near, off in layers:
        for k in range(many):
            turn = TAU * (k + off + rng.uniform(-0.18, 0.18)) / many
            out, side = np.array((0, np.cos(turn), np.sin(turn))), np.array((0, -np.sin(turn), np.cos(turn)))
            low = turn_radius(turn) * near
            rows = 5 if small else 8
            t = np.linspace(0, 1, rows)
            long, wide = rng.uniform(46, 82) * (0.9 if near < 1 else 1.0), rng.uniform(7.5, 11.5) * (1.25 if small else 1.0)
            wave, drift = rng.uniform(0, TAU, 2), rng.uniform(-6, 6, 2)
            swell = low * (1 - 0.55 * t**1.3) + 2.6 * np.sin(t * 5 + wave[0]) * t
            middle = np.stack((2.5 - long * t, 0 * t, 0 * t - 2.0 * t), 1) + swell[:, None] * out + (drift[0] * t**1.5 + 2.4 * np.sin(t * 6 + wave[1]) * t)[:, None] * side
            across = np.linspace(-0.5, 0.5, 2 if small else 3)
            corners = middle[:, None] + (across[None] * (wide * (1 - 0.30 * t))[:, None])[..., None] * side - ((np.abs(across) * 2) ** 2)[None, :, None] * out * 1.1
            strip = sheet(corners, (k % 3 + 0.03 + 0.94 * (across[None] + 0.5)) / 3, 1 - t[:, None], "linen", along=t)
            strip.phase[:] = number + rng.uniform(0, 0.95)
            rest.append(strip)
            number += 1
    made = join(rest)
    if small:
        made = placed(made, np.eye(3) * 0.4)
    return made


def turn_radius(turn):
    """How far the face's edge lies from its middle, for a direction seen from the front, 0 being +y."""
    c, s = abs(np.cos(turn)), np.sin(turn)
    return 1 / np.sqrt((c / 13.2) ** 2 + (s / (22.0 if s > 0 else 21.0)) ** 2)


def _welded_with_jaw(one: Body) -> Body:
    """Corners at the same place that also move alike become one, so that no edge shows; the two lips stay apart."""
    key = np.column_stack((one.open.round(3), one.glow.round(3)))
    _, keep, new = np.unique(key, axis=0, return_index=True, return_inverse=True)
    faces = [tuple(int(new.ravel()[k]) for k in face) for face in one.faces]
    return Body(one.open[keep], one.shut[keep], faces, one.places, **{name: getattr(one, name)[keep] for name in (*ALONE, "root")})


# iron, rope and hooks -----------------------------------------------------------------------------------------------------------------

LINKS, IRON_LONG = 6, 48.0  # links in a metre of chain; how many centimetres of bar the picture holds


def link(number=0, sides=4, steps=12) -> Body:
    """One link of a heavy chain, 20 cm long, along X; every second one lies flat."""
    rng = np.random.default_rng(number + 2900)
    a = TAU * (np.arange(steps) + 0.5) / steps
    # A STADIUM: two half rings and two straight sides, forged by hand, so not quite even.
    line = np.stack((5.0 * np.sign(np.cos(a)) * np.abs(np.cos(a)) ** 0.5 + 3.6 * np.cos(a), 3.9 * np.sin(a) * (1 - 0.06 * np.cos(2 * a)), 0 * a), 1)
    line[:, 2] += rng.uniform(-0.25, 0.25, steps)
    ahead = np.roll(line, -1, 0) - np.roll(line, 1, 0)
    ahead /= np.linalg.norm(ahead, axis=1, keepdims=True)
    side = np.cross(ahead, (0, 0, 1.0))
    b = TAU * np.arange(sides) / sides
    thick = rng.uniform(1.18, 1.42, steps)
    # WORN THIN where it hangs in the next one.
    thick *= 1 - 0.14 * np.abs(np.cos(a)) ** 6
    corners = line[:, None] + thick[:, None, None] * (np.cos(b)[None, :, None] * side[:, None] + np.sin(b)[None, :, None] * np.array((0, 0, 1.0)))
    corners = np.concatenate((corners, corners[:1]))
    far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.vstack((line, line[:1])), axis=0), axis=1))]
    # The bar's picture runs once there and once back round the link, so that its two ends meet.
    made = sheet(corners, to_and_fro(2 * far / far[-1])[:, None] * far[-1] / 2 / IRON_LONG + 0.13 * (number % 5), np.linspace(0, 1, sides + 1)[None], "iron", True, flip=True)
    keep = len(line) * sides
    made.faces = [tuple(k % keep for k in f) for f in made.faces]
    made.open = made.shut = made.open[:keep]
    for name in (*ALONE, "root"):
        setattr(made, name, getattr(made, name)[:keep])
    if number % 2:
        made = placed(made, ((1, 0, 0), (0, 0, -1), (0, 1, 0)))
    return made


def chain() -> Body:
    """A straight metre of chain from 0 to 100 along X that repeats: the next piece begins with a flat link again."""
    rng = np.random.default_rng(2950)
    made = []
    for k in range(LINKS):
        one = placed(link(k), move=(100 * (k + 0.5) / LINKS, 0, 0))
        one.along = np.clip(one.open[:, 0] / 100, 0, 1)
        made.append(numbered(one, k, rng))
    return join(made)


def one_link() -> Body:
    return numbered(lengthwise(link(0)), 0, np.random.default_rng(2951))


ROPE_THICK = 1.7


def rope(sides=6, rows=17) -> Body:
    """A straight metre of grey rope along X that repeats."""
    x = np.linspace(0, 100, rows)
    made = hose(np.stack((x, 0 * x, 0 * x), 1), np.full(rows, ROPE_THICK), sides, "rope", x / 100, tips=False, along=x / 100)
    return numbered(made, 0, np.random.default_rng(2960))


def noose(sides=6) -> Body:
    """The rope's end: seven turns wound round it, and a loop as wide as a neck. The rope comes in at nought, the loop lies toward +X."""
    rng = np.random.default_rng(2970)
    a = np.linspace(np.pi - 0.16, -np.pi + 0.16, 22)
    loop = np.stack((35 + 17.5 * np.cos(a) * (1 + 0.05 * np.sin(a)), 15.5 * np.sin(a) * (1 + 0.12 * np.cos(a)), 1.2 * np.sin(2 * a + 0.4)), 1)
    line = np.vstack(((8, 1.2, 0), loop, (8, -1.2, 0)))
    gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    parts = [hose(line, np.full(len(line), ROPE_THICK), sides, "rope", to_and_fro(gone / 100), tips=False)]
    x = np.linspace(0, 6, 3)
    parts.append(hose(np.stack((x, 0 * x, 0 * x), 1), np.full(3, ROPE_THICK), sides, "rope", x / 100, tips=False))
    turns, steps = 5, 6
    b = np.linspace(0, TAU * turns, turns * steps + 1)
    coil = np.stack((4.5 + 14.0 * b / b[-1], (3.5 + 0.25 * np.sin(b * 0.7)) * np.cos(b), (2.7 + 0.2 * np.sin(b * 0.9)) * np.sin(b)), 1)
    gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(coil, axis=0), axis=1))]
    parts.append(hose(coil, np.full(len(coil), ROPE_THICK * 0.95), 4, "rope", to_and_fro(gone / 100)))
    return numbered(lengthwise(join(parts)), 0, rng)


HOOK_LONG = 47.0  # along its bend


def hook_line(t):
    """The bend of the hook: a shank, then round and back, its point a little outward again. Fixed at nought, it hangs along +X."""
    at = np.array(((0, 0, 0), (7, 0.2, -0.6), (15, 0.3, -1.4), (22.5, 0.2, 0.4), (27.6, 0, 5.5), (27.2, -0.3, 12.2), (21.6, -0.4, 16.4), (14.6, -0.2, 16.2), (10.2, 0.2, 12.8)))
    dense = spline(at, 400)
    gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(dense, axis=0), axis=1))]
    gone /= gone[-1]
    return np.stack([np.interp(t, gone, dense[:, k]) for k in range(3)], -1)


def hook_thick(t):
    return np.interp(t, (0, 0.05, 0.12, 0.3, 0.5, 0.7, 0.88, 1), (1.9, 2.15, 1.65, 1.75, 1.95, 1.55, 0.85, 0.04))


def horn_place(turn, share, lift=0.0):
    """The hook laid straight, for its picture."""
    turn, share = np.broadcast_arrays(np.asarray(turn, float), np.asarray(share, float))
    r = hook_thick(share) + lift * np.minimum(hook_thick(share), 1)
    return np.stack((share * HOOK_LONG, r * np.cos(turn), 0.78 * r * np.sin(turn)), -1)


def hook(sides=8, rows=18) -> Body:
    """A hook cut from old bone, 30 cm, with a rusted ring through its end for a chain or a rope."""
    t = np.linspace(0, 1, rows) ** 0.92
    made = hose(hook_line(t), hook_thick(t), sides, "horn", t, 0.78)
    ring = placed(link(7, 5, 9), np.diag((0.42, 0.62, 0.62)) @ np.array(((1, 0, 0), (0, 0, -1), (0, 1, 0))), (-1.6, 0, 0))
    made = join([made, ring])
    return numbered(lengthwise(made), 0, np.random.default_rng(2980))


# the Wraith Knife ---------------------------------------------------------------------------------------------------------------------

KNIFE_HALF = 35.0


def knife_lines(x):
    """At each place along the knife: its lower edge, its back, where its ridge runs from 0 to 1 between them, and how thick it is there."""
    x = np.asarray(x, float)
    at = (-35, -34.4, -32.5, -30.6, -29.4, -26, -20, -13, -10.6, -9.6, -8.0, -7.0, -5.0, 0, 8, 16, 23, 29, 33, 35)
    back = np.interp(x, at, (0.2, 1.3, 2.1, 1.5, 1.15, 1.35, 1.65, 1.45, 1.5, 3.0, 3.1, 1.9, 1.7, 1.75, 1.9, 1.7, 0.9, -0.4, -1.6, -2.35))
    edge = np.interp(x, at, (-0.2, -1.5, -2.3, -1.6, -1.2, -1.35, -1.55, -1.4, -1.6, -3.7, -3.6, -2.6, -3.6, -4.7, -5.6, -5.7, -5.2, -4.4, -3.2, -2.45))
    thick = np.interp(x, at, (0.2, 1.2, 1.7, 1.2, 1.0, 1.15, 1.35, 1.15, 1.2, 1.55, 1.45, 0.75, 0.62, 0.58, 0.54, 0.48, 0.42, 0.32, 0.18, 0.03))
    # NICKS in the edge, each its own size.
    for where, wide, deep in ((3.2, 0.7, 0.55), (12.4, 1.1, 0.8), (14.6, 0.5, 0.35), (21.0, 0.8, 0.6), (27.2, 0.5, 0.35)):
        edge = edge + deep * np.maximum(1 - np.abs(x - where) / wide, 0)
    return edge, back, np.interp(x, (-9, -6, 30, 35), (0.5, 0.74, 0.66, 0.5)), thick


def knife_place(x, t, lift=0.0):
    """A point on the knife's upper side; `t` runs from the edge at 0 to the back at 1."""
    x, t = np.broadcast_arrays(np.asarray(x, float), np.asarray(t, float))
    edge, back, ridge, thick = knife_lines(x)
    blade = np.where(t < ridge, (t / ridge) ** 0.85, 1 - 0.72 * ((t - ridge) / (1 - ridge)) ** 2)
    grip = np.sqrt(np.clip(1 - (2 * t - 1) ** 2, 0, 1))
    share = step(x, -8.4, -6.6)
    z = thick * (grip * (1 - share) + blade * share)
    return np.stack((x, edge + (back - edge) * t, z + lift * np.minimum(1, 6 * t * (1 - t))), -1)


KNIFE_STOPS = np.array((-34.8, -33.6, -31.6, -29.6, -26, -20, -13, -10.5, -9.5, -8.0, -6.8, -4.5, -1, 2.5, 3.2, 3.9, 7.5, 11.3, 12.4, 13.5, 17, 20.2, 21, 21.8, 26, 30, 33, 34.9))


def knife() -> Body:
    """A long pale blade with a grip of bound linen, 70 cm, its middle at nought and its point toward +X."""
    t = np.array((0.0, 0.16, 0.42, 0.72, 0.92, 1.0))
    top = knife_place(KNIFE_STOPS[:, None], t[None])
    parts = [sheet(top * (1, 1, sign), (KNIFE_STOPS[:, None] + KNIFE_HALF) / (2 * KNIFE_HALF), t[None], "knife", flip=sign > 0) for sign in (1, -1)]
    # The back of the blade is a narrow strip between its two sides, and the grip is closed by its own shape.
    rim = np.stack((top[:, -1], top[:, -1] * (1, 1, -1)), 1)
    parts.append(sheet(rim, (KNIFE_STOPS[:, None] + KNIFE_HALF) / (2 * KNIFE_HALF), np.array((0.94, 0.99))[None], "knife", flip=True))
    return numbered(lengthwise(join(parts)), 0, np.random.default_rng(2990))


# what is photographed -------------------------------------------------------------------------------------------------------------------


def _around(down, around):
    t, a = np.meshgrid(np.linspace(0, 1, down), np.linspace(0, TAU, around, endpoint=False), indexing="ij")
    return t.ravel(), a.ravel()


def fine_bone(around=420, down=2600):
    """Cracks along the grain, a worn and pitted joint at each end, and flakes gone from the surface."""
    t, a = _around(down, around)
    x = BONE_FROM + (BONE_TO - BONE_FROM) * t
    smooth = bone_place(a, x)
    joint = np.maximum(1 - step(x, 4, 17), step(x, 80, 93))
    at = smooth * (0.10, 1, 1)
    grain = ridges(at, 0.85, 3, 3)
    veins = ridges(smooth * (0.16, 1, 1) + 0.6 * noise(smooth, 9, 6)[:, None], 3.4, 11, 2)
    # LONG CRACKS: thin, dark, along the bone, and gone again after a hand's breadth.
    crack = step(veins, 0.90, 0.985) * step(noise(smooth, 15, 12), -0.10, 0.25)
    pits = np.clip(noise(smooth, 0.75, 13) + 0.5 * noise(smooth, 0.36, 14) - 0.25, 0, 1) * joint
    flaked = step(noise(smooth * (0.45, 1, 1), 5.0, 15) + 0.35 * noise(smooth, 1.2, 16), 0.34, 0.40) * (1 - joint)
    lift = 0.10 * (grain - 0.6) * (1 - 0.6 * joint) - 0.42 * crack - 0.40 * pits - 0.13 * flaked + 0.14 * noise(smooth, 3.0, 17)
    corners = bone_place(a, x, 0, lift)
    dirt = np.clip(0.75 * joint * step(noise(smooth, 3.6, 18), -0.5, 0.4) + 0.25 * flaked, 0, 1)
    return corners, _grid(down, around)[:, ::-1], {"open": np.clip(1 - 1.3 * crack - 1.2 * pits, 0, 1), "rim": step(grain, 0.62, 0.9), "wet": dirt, "inside": flaked}


def marrow_place(turn, share, lift=0.0):
    turn, share = np.broadcast_arrays(np.asarray(turn, float), np.asarray(share, float))
    r = 3.0 + lift
    return np.stack((share * 14, r * np.cos(turn), r * np.sin(turn)), -1)


def fine_marrow(around=300, down=300):
    """The inside of a broken bone: a pale broken rim, then a spongy dark hollow."""
    t, a = _around(down, around)
    smooth = marrow_place(a, t)
    holes = np.clip(noise(smooth, 0.8, 41) + 0.6 * noise(smooth, 0.4, 42), -1, 1)
    corners = marrow_place(a, t, 0.35 * holes)
    return corners, _grid(down, around)[:, ::-1], {"open": np.clip(1 - 1.5 * step(t + 0.12 * holes, 0.05, 0.55), 0, 1) * np.clip(0.75 + 0.5 * holes, 0, 1), "wet": step(t, 0.0, 0.3)}


def fine_horn(around=360, down=1700):
    t, a = _around(down, around)
    smooth = horn_place(a, t)
    grain = ridges(smooth * (0.10, 1, 1), 0.7, 51, 3)
    # CUT BY HAND: flat places left by the knife, longer than wide.
    cuts = noise(smooth * (0.35, 1, 1), 1.5, 52)
    crack = step(ridges(smooth * (0.14, 1, 1) + 0.4 * noise(smooth, 6, 53)[:, None], 2.6, 54, 2), 0.90, 0.985) * step(noise(smooth, 9, 55), -0.1, 0.3)
    corners = horn_place(a, t, 0.07 * (grain - 0.6) + 0.10 * cuts - 0.30 * crack)
    return corners, _grid(down, around)[:, ::-1], {"open": 1 - 0.9 * crack, "rim": np.maximum(step(grain, 0.6, 0.9), step(t, 0.78, 0.98)), "wet": np.maximum(1 - step(t, 0.03, 0.22), 0.5 * step(cuts, 0.3, 0.6) * (t < 0.8)),
                                                    "inside": 0 * t}


def iron_place(turn, share, lift=0.0):
    turn, share = np.broadcast_arrays(np.asarray(turn, float), np.asarray(share, float))
    r = 1.3 + lift
    return np.stack((share * IRON_LONG, r * np.cos(turn), r * np.sin(turn)), -1)


def fine_iron(around=360, down=1900):
    """Hammered iron that has lain in wet earth: scales of rust stand off it and fall away."""
    t, a = _around(down, around)
    smooth = iron_place(a, t)
    dents = noise(smooth, 2.0, 61)
    scale = step(noise(smooth, 1.7, 62) + 0.5 * noise(smooth, 0.7, 63), -0.05, 0.10)
    pits = np.clip(noise(smooth, 0.42, 64) - 0.25, 0, 1)
    corners = iron_place(a, t, 0.08 * dents + 0.055 * scale - 0.13 * pits)
    return corners, _grid(down, around)[:, ::-1], {"open": np.clip(1 - 1.4 * pits, 0, 1), "rim": step(dents, 0.15, 0.6) * (1 - scale), "iron": scale, "wet": 0 * t}


def rope_place(turn, share, lift=0.0):
    turn, share = np.broadcast_arrays(np.asarray(turn, float), np.asarray(share, float))
    r = ROPE_THICK + lift
    return np.stack((share * 100, r * np.cos(turn), r * np.sin(turn)), -1)


def fine_rope(around=240, down=2600):
    """Three strands, each of many threads, with fibres that stand off. It repeats after a metre: whole turns only."""
    t, a = _around(down, around)
    strand = (3 * a / TAU + 13 * t) % 1.0
    high = np.sqrt(np.clip(1 - (2 * strand - 1) ** 2, 0, 1))
    thread = 0.5 + 0.5 * np.cos(TAU * (12 * a / TAU - 20 * t + 0.4 * high))
    # The noise is taken on a ring, so that it too meets itself after a metre.
    ring_ = np.stack((16 * np.cos(TAU * t), 16 * np.sin(TAU * t), 0 * t), -1) + np.stack((np.cos(a), np.sin(a), np.cos(a + 1)), -1) * 1.2
    fray = noise(ring_, 0.55, 65)
    corners = rope_place(a, t, 0.62 * high - 0.55 + 0.09 * thread * high + 0.06 * fray)
    return corners, _grid(down, around)[:, ::-1], {"open": step(high, 0.05, 0.6), "rim": step(high, 0.7, 1.0) * thread, "wet": step(noise(ring_, 6, 66), 0.0, 0.4)}


def fine_knife(across=300, down=2200):
    x, t = (k.ravel() for k in np.meshgrid(np.linspace(-34.9, 34.95, down), np.linspace(0, 1, across), indexing="ij"))
    smooth = knife_place(x, t)
    blade = step(x, -8.6, -7.2)
    bound = (x > -29.0) & (x < -10.6)
    knob = (x < -29.0) | ((x >= -10.6) & (x < -7.4))
    # LINEN WOUND round the grip, one turn over the next, each of its own width.
    wound = (x / 1.9 + 0.42 * t + 0.10 * np.sin(x * 1.3) + 0.05 * noise(smooth, 1.0, 81)) % 1.0
    edge = np.exp(-((np.minimum(wound, 1 - wound) / 0.10) ** 2))
    weave = noise(smooth, 0.22, 82)
    hammered = noise(smooth, 2.6, 83)
    scratches = ridges(smooth * (0.25, 1.0, 1.0) @ np.array(((0.94, 0.34, 0), (-0.34, 0.94, 0), (0, 0, 1))), 0.5, 84, 3)
    pits = np.clip(noise(smooth, 0.55, 85) + 0.5 * noise(smooth, 1.6, 86) - 0.45, 0, 1)
    edge_near = np.exp(-t / 0.10) * blade
    lift = np.where(bound, 0.16 * wound**0.7 - 0.20 * edge + 0.03 * weave, np.where(knob, 0.12 * noise(smooth, 1.1, 87), 0.09 * hammered + 0.05 * (scratches - 0.6) - 0.24 * pits))
    corners = knife_place(x, t, lift)
    faces = _open_grid(down, across)
    return corners, faces, {"open": np.where(bound, 1 - 0.85 * edge, np.clip(1 - 1.3 * pits, 0, 1)), "rim": np.where(bound, step(weave, 0, 0.6), np.maximum(edge_near, 0.5 * step(scratches, 0.75, 0.95))),
                            "iron": blade * (1 - bound), "tip": knob.astype(float), "wet": np.clip(pits * 3 + step(noise(smooth, 5, 88) + 0.5 * noise(smooth, 1.5, 89), -0.1, 0.5) * 0.9 + 0.7 * np.exp(-(((x + 7) / 4.5) ** 2)), 0, 1)}


def _open_grid(rows, columns):
    r, c = np.meshgrid(np.arange(rows - 1), np.arange(columns - 1), indexing="ij")
    a = r * columns + c
    return np.stack((a, a + columns, a + columns + 1, a + 1), -1).reshape(-1, 4)


def fine_skull(around=900, down=700):
    up, round_ = (k.ravel() for k in np.meshgrid(np.linspace(-89.5, 89.5, down), np.linspace(-180, 180, around, endpoint=False), indexing="ij"))
    smooth, gone = skull_place(round_, up, 0.0, True)
    x, y, z = smooth.T
    # THE SEAMS of a skull wander in small teeth, and cracks run out from the broken place.
    seam = np.abs(x + 1.0 + 0.5 * np.sin(np.arctan2(y, z) * 37) + 0.7 * noise(smooth, 1.3, 91)) + 9 * step(-z, -2.0, 0.5)
    seam = np.exp(-((seam / 0.22) ** 2)) * (gone < 0)
    crack = step(ridges(smooth + 0.8 * noise(smooth, 3, 92)[:, None], 6.0, 93, 2), 0.93, 0.99) * np.exp(-np.clip(-gone, 0, 9) / 3.0) * (gone < 0)
    pits = np.clip(noise(smooth, 0.6, 94) - 0.3, 0, 1)
    teeth = step(x, 4, 6) * np.exp(-(((z + 8.3) / 0.9) ** 2)) * (np.abs(y) < 4.6)
    gaps = teeth * np.exp(-((((np.abs(y) / 0.95) % 1.0 - 0.5) / 0.16) ** 2))
    lift = -0.25 * seam - 0.35 * crack - 0.22 * pits - 0.5 * gaps + 0.12 * noise(smooth, 1.8, 95)
    corners, _ = skull_place(round_, up, lift, True)
    front = step(x, 1.0, 4.5)
    deep = np.clip(front * (bumps(y, z, (3.1, -1.2), 1.35, 1.7, 1.5) + bumps(y, z, (0.4, -4.3), 1.3, 0.75, 1.2)) + step(gone, 0.5, 1.2), 0, 1)
    dark = np.clip(deep + 0.8 * seam + crack + 0.7 * pits + gaps, 0, 1)
    return corners, _grid(down, around)[:, ::-1], {"open": 1 - dark, "rim": step(noise(smooth, 1.2, 96), 0, 0.6), "wet": np.clip(0.8 * step(noise(smooth, 3.2, 97), 0.0, 0.5) + step(-z, 3, 9) * 0.5, 0, 1),
                                                    "inside": 0 * x}


def skull_skin(columns=60, rows=40) -> Body:
    round_, up = np.linspace(-180, 180, columns, endpoint=False), np.linspace(-89.5, 89.5, rows)
    return sheet(skull_place(round_[None], up[:, None])[0], (np.r_[round_, 180.0] + 180)[None] / 360, (up[:, None] + 90) / 180, "skull", True)


def fine_face(across=900, down=1500):
    """Skin dried onto the bone: drawn into folds round the mouth and the eyes, thin over the cheekbones."""
    z, a = (k.ravel() for k in np.meshgrid(np.linspace(FACE_TOP - 0.1, FACE_CHIN + 0.1, down), np.linspace(-96, 96, across), indexing="ij"))
    smooth = face_place(a, z, 0.0, True)
    y = smooth[:, 1]
    front = step(np.cos(np.radians(a)), 0.05, 0.45)
    # FOLDS RUN toward the mouth from above and below, and round each socket.
    to_mouth = np.arctan2(z - LIPS, np.abs(y) + 2.0)
    near_mouth = np.exp(-((np.hypot(y * 0.8, z - LIPS) / 7.5) ** 2))
    pull = np.abs(np.sin(to_mouth * 13 + 1.6 * noise(smooth, 4, 101))) ** 0.6
    far = np.hypot(np.abs(y) - 5.2, (z - 3.6) * 1.1)
    circles = np.exp(-(((far - 4.4) / 1.8) ** 2)) * np.abs(np.sin(far * 3.0 + 1.3 * noise(smooth, 3, 102)))
    wrinkles = ridges(smooth * (1, 1, 1.8), 2.6, 103, 3)
    fine_ = ridges(smooth, 0.8, 104, 2)
    brow = np.exp(-(((z - 14) / 5) ** 2)) * np.abs(np.sin(z * 1.35 + 1.5 * noise(smooth, 6, 105)))
    torn = step(noise(smooth, 3.6, 106) + 0.6 * noise(smooth, 1.3, 107) + 0.3 * noise(smooth, 0.5, 108), 0.62, 0.86)
    lift = -0.42 * near_mouth * (1 - pull) - 0.22 * circles - 0.30 * (1 - wrinkles) - 0.10 * (1 - fine_) - 0.22 * brow - 0.30 * torn
    corners = face_place(a, z, lift, True)
    sockets = np.exp(-(((np.abs(y) - 5.2) / 2.75) ** 2) - ((z - 3.6) / 2.45) ** 2) * front
    slit = np.exp(-(((z - LIPS - 0.45 * noise(np.stack((y, 0 * y, 0 * y), -1), 3.0, 72)) / 0.6) ** 2)) * step(-np.abs(y), -LIPS_WIDE - 0.4, -LIPS_WIDE + 1.0)
    nostrils = front * bumps(y, z, (1.15, -5.0), 1.0, 0.6, 0.6)
    dark = np.clip(1.5 * sockets + 1.2 * slit + nostrils + 0.45 * near_mouth * (1 - pull) + 0.5 * (1 - wrinkles) ** 1.5, 0, 1)
    bony = front * np.clip(bumps(y, z, (8.8, -1.0), 1, 2.2, 1.4) + bumps(y, z, (4.6, 8.2), 0.8, 3.4, 1.1) + 0.9 * np.exp(-((y / 1.0) ** 2)) * ((z < 5) & (z > -4)), 0, 1)
    return corners, _open_grid(down, across), {"open": 1 - dark, "rim": bony, "inside": torn, "wet": np.clip(bumps(y, z, (7.0, -8.6), 1.0, 2.8, 4.0) + 0.8 * step(far, 7.0, 2.5), 0, 1)}


def face_skin(columns=70, rows=90) -> Body:
    round_, z = np.linspace(-96, 96, columns), np.linspace(FACE_CHIN + 0.1, FACE_TOP - 0.1, rows)
    return sheet(face_place(round_[None], z[:, None]), (round_[None] + 96) / 192, (z[:, None] - FACE_CHIN) / (FACE_TOP - FACE_CHIN), "face")


def fine_teeth(across=900, down=420):
    """A row of long bad teeth out of dark gums, some of them gone; between them is nothing. They stand along Y, their ends toward -Z."""
    v, u = (k.ravel() for k in np.meshgrid(np.linspace(0, 1, down), np.linspace(0, 1, across), indexing="ij"))
    count = 9
    which = np.minimum((u * count).astype(int), count - 1)
    rng = np.random.default_rng(111)
    long, wide, lean = rng.uniform(0.66, 1.0, count), rng.uniform(0.36, 0.46, count), rng.uniform(-0.10, 0.10, count)
    long[[2, 6]] = 0.40, 0.55
    x = u * count - which - 0.5 - lean[which] * (1 - v)
    down_ = 1 - v
    half = wide[which] * (1 - 0.35 * (down_ / long[which]) ** 2)
    round_ = np.clip(1 - (x / half) ** 2, 0, 1) ** 0.5
    end = long[which] + 0.05 * noise(np.stack((u * 40, 0 * u, 0 * u), -1), 1.0, 112) - 0.10 * (x / half) ** 2 - down_
    gum = step(v, 0.76, 0.84 + 0.0 * u)
    cover = np.maximum(np.minimum((half - np.abs(x)) * 8, end * 14), (v - 0.78 - 0.05 * np.sin(u * count * TAU)) * 20)
    corners = np.stack((0.35 * round_ * (1 - gum) + 0.45 * gum, (u - 0.5) * 13, (v - 0.5) * 3), -1)
    # THE ROWS RUN UPWARD HERE, so the faces are turned round: they would look into the jaw.
    return corners, _open_grid(down, across)[:, ::-1], {"open": np.clip(0.35 + round_, 0, 1) * (1 - 0.9 * gum), "wet": np.clip(gum + 0.9 * step(v, 0.45, 0.8), 0, 1), "edge": np.clip(0.5 + cover, 0, 1), "rim": 0 * u}


def teeth_skin() -> Body:
    y, z = np.linspace(-6.5, 6.5, 3), np.linspace(-1.5, 1.5, 3)
    corners = np.stack(np.broadcast_arrays(0.2, y[None], z[:, None]), -1)
    return sheet(corners, (y[None] + 6.5) / 13, (z[:, None] + 1.5) / 3, "teeth")


def fine_linen(across=700, down=2000):
    """Coarse cloth, thin and stained, with creases; the three strips side by side, 30 cm in all."""
    v, u = (k.ravel() for k in np.meshgrid(np.linspace(0, 1, down), np.linspace(0, 1, across), indexing="ij"))
    x, z = (u - 0.5) * 30, (v - 1) * 100
    at = np.stack((x, z, 0 * x), -1)
    cover = linen_cover(u, v)
    weave = 0.5 * np.sin(x * TAU / 0.42 + 0.8 * noise(at, 3, 121)) + 0.5 * np.sin(z * TAU / 0.55 + 0.8 * noise(at, 3, 122))
    crease = ridges(at * (1, 0.35, 1), 3.6, 123, 3)
    slub = np.clip(noise(at * (0.12, 1, 1), 0.5, 124), 0, 1) + np.clip(noise(at * (1, 0.12, 1), 0.5, 125), 0, 1)
    corners = np.stack((x, 0.60 * (crease - 0.6) + 0.022 * weave + 0.07 * slub, z), -1)
    frayed = np.exp(-np.clip(cover, 0, 9) / 0.5)
    stain = np.clip(step(noise(at, 11, 126) + 0.3 * noise(at, 3, 127), 0.05, 0.5) + 0.8 * step(-z, 55, 95), 0, 1)
    return corners, _open_grid(down, across), {"open": np.clip(1 - 1.2 * np.clip(0.55 - crease, 0, 1) + 0.05 * weave, 0, 1), "rim": np.clip(step(crease, 0.7, 0.95) + 0.5 * frayed, 0, 1), "wet": stain,
                                                "edge": np.clip(0.5 + 2.5 * cover, 0, 1)}


def linen_skin() -> Body:
    """Seen from +y, where the fine one's front is."""
    x, z = np.linspace(-15, 15, 4), np.linspace(-100, 0, 9)
    corners = np.stack(np.broadcast_arrays(x[None], 0.0, z[:, None]), -1)
    return sheet(corners, (x[None] + 15) / 30, (z[:, None] + 100) / 100, "linen", flip=True)


def fine_cloth(many=1100):
    """Black burial cloth, dusty on its creases, worn through where it lay longest."""
    u, v = (k.ravel() for k in np.meshgrid(np.linspace(0, 1, many), np.linspace(0, 1, many), indexing="ij"))
    at = np.stack((u * 200, v * 200, 0 * u), -1)
    cover = cloth_cover(u, v)
    crease = ridges(at + 5 * noise(at, 40, 131)[:, None], 34, 132, 3)
    small = ridges(at, 7, 133, 3)
    threads = noise(at * (1, 0.08, 1), 0.8, 134) + noise(at * (0.08, 1, 1), 0.8, 135)
    corners = np.stack((at[:, 0] - 100, at[:, 1] - 100, 1.9 * (crease - 0.6) + 0.55 * (small - 0.6) + 0.10 * threads), -1)
    frayed = np.exp(-np.clip(cover, 0, 30) / 2.2)
    dust = np.clip(step(crease, 0.62, 0.90) * 0.9 + 0.75 * step(noise(at, 24, 136) + 0.4 * noise(at, 6, 137), 0.0, 0.6), 0, 1)
    return corners, _open_grid(many, many), {"open": np.clip(1 - 1.1 * np.clip(0.5 - crease, 0, 1), 0, 1), "rim": np.clip(0.5 * step(small, 0.7, 0.95) + 0.6 * frayed + 0.3 * np.clip(threads, 0, 1), 0, 1), "wet": dust,
                                             "edge": np.clip(0.5 + 0.8 * cover, 0, 1)}


# what the game's material reads -----------------------------------------------------------------------------------------------------------


def further_places(one: Body, kind: str = "") -> list[np.ndarray]:
    """The second picture place: how far from the fixed end; and the piece's number with a random share below 0.95."""
    return [np.stack((one.along, one.phase), 1)]


def corner_colours(one: Body) -> np.ndarray:
    """Red: how far from the fixed end. Green: how far it goes with the jaw. Blue: how deep in an eye socket."""
    return np.stack((one.along, one.glow, one.fold, np.ones(len(one.open))), 1)


#: Every model of part A, and how many triangles it may have.
MODELS = {
    **{f"splinter_{k}": (lambda k=k: splinter(k), 120) for k in range(1, 7)},
    "rib": (rib, 120),
    "vertebra": (vertebra, 120),
    "small_bone": (small_bone, 120),
    "skull_half": (skull, 120),
    "linen": (linen, 600),
    "burial_cloth": (burial_cloth, 4000),
    "face": (lambda: face(1), 4000),
    "face_small": (lambda: face(2, True), 600),
    "bones": (bones, 4000),
    "link": (one_link, 600),
    "chain": (chain, 600),
    "rope": (rope, 600),
    "noose": (noose, 600),
    "hook": (hook, 600),
    "wraith_knife": (knife, 600),
}
