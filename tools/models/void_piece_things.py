"""The things of the Void's town as light bodies that wear one set of pictures (`void_piece_thing_set.py`, `things_*.png`).

    python void_piece_things.py        names, triangles, sizes, and how many faces leave their panel (0 is right)

They are the approved scene's own things (`void_town.Town.make_*`, `drifting`, `sunken`), with the same measures, and what the ruins' bare floors need.
Centimetres, origin on the ground in the middle, the front toward -y. `drift_*` and `sunken_*`: the origin is the middle of their upper side.
Small loose stones, setts, slates, grass and splinters are not here: the floor sows them itself (`CataclysmTownSown`).
`fountain_eye` wears the living set and carries what the large eyes of the arms carry.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_piece_atlas as atlas  # noqa: E402
import void_piece_house as light  # noqa: E402
import void_piece_thing_set as made_of  # noqa: E402
import void_town_parts as parts  # noqa: E402
from field import noise, shards  # noqa: E402
from void_piece_house import Body, box, turns  # noqa: E402
from void_piece_thing_set import BOARD, BOARDS, CELL, CELLS, CLOTH, CLOTH_HIGH, PANELS, RIM_IN, ROUND_ONE, SETTS, SETTS_HIGH, SLATE, SLATES, STAVE_HIGH, WIDE  # noqa: E402

LEVEL = np.eye(3)


def rect(panel, left, right, low, high):
    return PANELS[panel].at(np.array((left, right, right, left)), np.array((low, low, high, high)))


def yaw(a):
    return turns(np.zeros(1), np.zeros(1), np.array([float(a)]))[0]


def tilt(x=0.0, y=0.0, z=0.0):
    return turns(np.array([float(x)]), np.array([float(y)]), np.array([float(z)]))[0]


# what the things are put together from --------------------------------------------------------------------------------------------


def grain(rng, rows=1):
    """Boards along a timber's longest side; a broad face shows `rows` of them side by side."""
    row, start = int(rng.integers(BOARDS - rows + 1)), rng.uniform(0, 1)

    def places(w, h):
        across = h > w
        long, short = min(max(w, h), WIDE - 1), min(w, h)
        left = start * (WIDE - long)
        tall = min(short, rows * BOARD) if short < 0.8 * rows * BOARD else rows * BOARD
        at = rect("boards", left, left + long, row * BOARD + 0.3, row * BOARD + tall - 0.3)
        return np.roll(at, 1, 0) if across else at

    return places


def board(body, rng, middle, half, turn=LEVEL, tone=None, without=(), rough=0.35):
    box(body, "board", middle, half, turn, grain(rng), rng.uniform(0.38, 0.64) if tone is None else tone, rough, rng, without)


def boards(body, rng, middle, half, turn, count, axis=1, missing=0.0, without=(), ragged=0.0):
    """`void_town_parts.planks`: boards side by side along one of the whole's own directions."""
    half = np.asarray(half, float)
    cuts = np.linspace(-half[axis], half[axis], count + 1) + np.r_[0, rng.normal(0, half[axis] / count * 0.12, count - 1), 0]
    longest = int(np.argmax(np.where(np.arange(3) == axis, 0, half)))
    for a, b in zip(cuts[:-1], cuts[1:], strict=True):
        if rng.random() < missing:
            continue
        own, at = half.copy(), np.zeros(3)
        own[axis], at[axis] = (b - a) / 2 - 0.4, (a + b) / 2
        cut = rng.uniform(0.955, 1.0) - ragged * rng.random()
        at[longest] = (1 - cut) * own[longest] * rng.choice((-1, 1)) * (ragged > 0)
        own[longest] *= cut
        board(body, rng, np.asarray(middle, float) + turn @ at, own, turn @ tilt(*rng.normal(0, 0.012, 3)), None, without)


def beam(body, rng, a, b, wide, high=None):
    a, b = np.asarray(a, float), np.asarray(b, float)
    way = b - a
    long = np.linalg.norm(way)
    turn = yaw(np.arctan2(way[1], way[0])) @ tilt(rng.normal(0, 0.03), -np.arcsin(way[2] / long))
    board(body, rng, (a + b) / 2, (long / 2, wide / 2, (high or wide) / 2), turn, None, (), 0.6)


def stone(body, rng, middle, half, turn=LEVEL, tone=None, around=6):
    """A worn block (`void_piece_house.stone`) in this set's own stones."""
    own = Body()
    light.stone(own, "stone", rng, middle, np.asarray(half, float), turn, rng.uniform(0.4, 0.62) * light.FALLEN if tone is None else tone, around)
    corners, faces, tones, laid = own.all()
    there, here = atlas.PANELS["dressed"], PANELS["stones"]
    body.add("stone", corners, faces, laid + (here.left - there.left, here.low - there.low), tones)


def cell_of(rng):
    i, j = int(rng.integers(CELLS[0])), int(rng.integers(CELLS[1]))

    def places(w, h):
        across = h > w
        long, short = (h, w) if across else (w, h)
        long = CELL[0] - 1.8 if long > 0.5 * CELL[0] else long
        short = CELL[1] - 1.8 if short > 0.5 * CELL[1] else short
        at = rect("stones", i * CELL[0] + 0.9, i * CELL[0] + 0.9 + long, j * CELL[1] + 0.9, j * CELL[1] + 0.9 + short)
        return np.roll(at, 1, 0) if across else at

    return places


def block(body, rng, middle, half, turn=LEVEL, tone=None, rim=1.8, rough=0.5, without=()):
    """A wall's stone: four sides, a slanting rim, a top; no under side."""
    middle, half, places = np.asarray(middle, float), np.asarray(half, float), cell_of(rng)
    ring = np.array(((-1, -1), (1, -1), (1, 1), (-1, 1)), float)
    rim = min(rim, *(half * 0.5))
    p = np.vstack((np.c_[ring * half[:2], np.full(4, -half[2])], np.c_[ring * half[:2], np.full(4, half[2] - rim)], np.c_[ring * (half[:2] - rim), np.full(4, half[2])]))
    p[4:] += rng.uniform(-rough, rough, (8, 3))
    faces, laid, share = [], [], 1 - rim / (2 * half[2])
    for k, key in enumerate(("-y", "+x", "+y", "-x")):
        n = (k + 1) % 4
        side = places(2 * half[k % 2], 2 * half[2])
        low, high = side[:2], side[:2] + (side[[3, 2]] - side[:2]) * share
        if key not in without:
            faces.append((k, n, n + 4, k + 4))
            laid.append(np.vstack((low, high[::-1])))
        faces.append((k + 4, n + 4, n + 8, k + 8))
        laid.append(np.vstack((high, side[2:])))
    faces.append((8, 9, 10, 11))
    laid.append(places(2 * half[0], 2 * half[1]))
    body.add("block", p @ turn.T + middle, faces, laid, rng.uniform(0.42, 0.62) if tone is None else tone)


def spun(body, profile, around, at=(0, 0, 0), turn=LEVEL, panel="bowl", left=0.0, wide=WIDE, low=0.0, high=None, tone=0.5, gone=None, heights=None):
    """A shape turned about its own z: `profile` is rows of (radius, height), from below on its outer side. Round it lies once the stretch `left`, `wide` of a panel,
    along it the stretch `low`, `high`. `gone(angle, row)`: what has broken out."""
    profile = np.asarray(profile, float)
    a = 2 * np.pi * np.arange(around) / around
    p = np.stack((profile[:, :1] * np.cos(a), profile[:, :1] * np.sin(a), np.repeat(profile[:, 1:], around, 1)), -1).reshape(-1, 3)
    far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(profile, axis=0), axis=1))]
    high = min(PANELS[panel].high, low + far[-1]) if high is None else high
    v = low + (high - low) * (far / far[-1] if heights is None else np.asarray(heights, float))
    faces, laid = [], []
    for i in range(len(profile) - 1):
        for j in range(around):
            if gone is not None and gone(a[j] + np.pi / around, i):
                continue
            k = (j + 1) % around
            faces.append((i * around + j, i * around + k, (i + 1) * around + k, (i + 1) * around + j))
            laid.append(rect(panel, left + wide * j / around, left + wide * (j + 1) / around, v[i], v[i + 1]))
    body.add("spun", p @ turn.T + np.asarray(at, float), faces, laid, tone)


def disc(body, rng, radius, z, around, at=(0, 0, 0), turn=LEVEL, panel="boards", tone=0.5, down=False):
    """A round level face. `around` is even."""
    a = 2 * np.pi * np.arange(around) / around
    ring = np.stack((np.cos(a), np.sin(a)), 1) * radius
    room = np.array((WIDE - 2 * radius, PANELS[panel].high - 2 * radius))
    if room[1] < 0:
        raise ValueError(f"a disc of {radius} cm is too large for {panel}")
    places = PANELS[panel].at(*(ring + radius + rng.uniform(0, 1, 2) * room).T)
    faces = np.array([(j, j + 1, around - 2 - j, around - 1 - j) for j in range(around // 2 - 1)])
    faces = faces[:, ::-1] if down else faces
    body.add("disc", np.c_[ring, np.full(around, float(z))] @ turn.T + np.asarray(at, float), faces, places[faces], tone)


def torn(field, wide, deep, step, tries=4):
    """A net of `step` cm over `wide` x `deep` whose corners near the rim of `field` > 0 lie on it: x, y, and which of its faces are there."""
    nu, nv = round(wide / step) + 1, round(deep / step) + 1
    u, v = np.meshgrid((np.arange(nu) - (nu - 1) / 2) * step, (np.arange(nv) - (nv - 1) / 2) * step, indexing="ij")
    m, start = field(u, v), (u.copy(), v.copy())
    for _ in range(tries):
        g = np.stack(((field(u + 1, v) - field(u - 1, v)) / 2, (field(u, v + 1) - field(u, v - 1)) / 2), -1)
        far = m / np.maximum((g**2).sum(-1), 1e-7)
        near = np.abs(m) / np.maximum(np.sqrt((g**2).sum(-1)), 1e-5) < 0.75 * step
        go = np.clip(-far[..., None] * g, -0.5 * step, 0.5 * step) * near[..., None]
        u, v = (np.clip(a + go[..., k], s - 0.45 * step, s + 0.45 * step) for k, (a, s) in enumerate(((u, start[0]), (v, start[1]))))
        m = field(u, v)
    good = m > -0.02
    return u, v, good[:-1, :-1] & good[1:, :-1] & good[1:, 1:] & good[:-1, 1:]


def rim_of(cells):
    """The outline of a net's faces as rings of its points, the faces to the left of the way round."""
    after = {}
    padded = np.pad(cells, 1)
    for i, j in np.argwhere(cells):
        for (di, dj), (a, b) in {(0, -1): ((0, 0), (1, 0)), (1, 0): ((1, 0), (1, 1)), (0, 1): ((1, 1), (0, 1)), (-1, 0): ((0, 1), (0, 0))}.items():
            if not padded[i + 1 + di, j + 1 + dj]:
                after.setdefault((i + a[0], j + a[1]), []).append((i + b[0], j + b[1]))
    rings = []
    while after:
        ring = [next(iter(after))]
        while ring[-1] in after:
            goes = after[ring[-1]]
            ring.append(goes.pop())
            if not goes:
                del after[ring[-2]]
        rings.append(ring[:-1])
    return rings


# wood -------------------------------------------------------------------------------------------------------------------------------


def barrel_at(body, rng, at, turn, size=1.0, hoops=False, tone=None, around=14):
    tone = rng.uniform(0.42, 0.62) if tone is None else tone
    high, t = 44 * size, np.linspace(-1, 1, 7)
    rows = [(25 + 6.5 * (1 - z * z), z) for z in t]
    if hoops:
        rows = [(25 + 6.5 * (1 - z * z), z) for z in (-1, 0.0, 1)]
        for z in made_of.HOOPS:
            r = 25 + 6.5 * (1 - z * z)
            rows += [(r, z - 0.056), (r + 1.0, z - 0.05), (r + 1.0, z + 0.05), (r, z + 0.056)]
        rows.sort(key=lambda row: row[1])
    rows = np.array(rows)
    which = ROUND_ONE * int(rng.integers(2))
    spun(body, np.c_[rows[:, 0] * size, rows[:, 1] * high], around, at, turn, "staves", which, ROUND_ONE, 0, STAVE_HIGH, tone, None, (rows[:, 1] + 1) / 2)
    r = 25 * size
    spun(body, [(r, high), (r * 0.90, high), (r * 0.88, high - 4)], around, at, turn, "boards", 20, 150, 2, 9, tone)
    disc(body, rng, r * 0.885, high - 4, around, at, turn, "boards", tone)
    disc(body, rng, r, -high, around, at, turn, "boards", tone * 0.8, True)


def barrel():
    rng, body = np.random.default_rng(101), Body()
    barrel_at(body, rng, (0, 0, 43.5), tilt(0.02, -0.02, 0.4), 1.0, True)
    return body


def barrel_lying():
    rng, body = np.random.default_rng(102), Body()
    barrel_at(body, rng, (0, 0, 30), yaw(0.5) @ tilt(0, np.pi / 2), 0.95, True)
    return body


def crate_at(body, rng, at, turn, s=30.0, open_=False):
    at = np.asarray(at, float)
    for axis in (0, 1):
        for side in (-1, 1):
            half = np.array((s, s, s * 0.82))
            half[axis] = 1.3
            p = np.zeros(3)
            p[axis] = side * s
            inner = ("-x", "+x", "-y", "+y")[2 * axis + (side < 0)]
            boards(body, rng, at + turn @ p, half, turn, 4, 2, 0.05, ("-z",) if open_ else ("-z", inner))
    if open_:
        boards(body, rng, at + turn @ (0, 0, -s * 0.74), (s, s, 1.0), turn, 4, 1, 0, ("-z", "-x", "+x"))
    else:
        boards(body, rng, at + turn @ (0, 0, s * 0.80), (s, s, 1.3), turn, 5, 1, 0.10, ("-z",))
    for x in (-1, 1):
        for y in (-1, 1):
            board(body, rng, at + turn @ (x * (s + 1), y * (s + 1), 0), (3.1, 3.1, s * 0.86), turn, None, ("-z",))
        if not open_:
            board(body, rng, at + turn @ (x * (s - 5), 0, s * 0.80 + 2.2), (3.4, s + 1, 1.2), turn, None, ("-z",))


def crate():
    rng, body = np.random.default_rng(103), Body()
    crate_at(body, rng, (0, 0, 24.5), yaw(0.15), 29)
    return body


def crates():
    """Two on each other and one that stands open beside them."""
    rng, body = np.random.default_rng(104), Body()
    crate_at(body, rng, (-24, 6, 24.5), yaw(0.1), 29)
    crate_at(body, rng, (-20, 4, 49 + 18), yaw(0.55), 21)
    crate_at(body, rng, (42, -12, 21.5), yaw(-0.35), 25, True)
    return body


def plank_at(body, rng, at, angle, count=5, long=(55, 105)):
    for k in range(count):
        p = np.r_[np.asarray(at, float)[:2] + rng.normal(0, 13, 2), 2.0 + 3.1 * k]
        board(body, rng, p, (rng.uniform(*long), rng.uniform(8, 12), 1.6), tilt(0, rng.normal(0, 0.03), angle + rng.normal(0, 0.22)))


def planks():
    rng, body = np.random.default_rng(105), Body()
    plank_at(body, rng, (0, 0), 0.1)
    return body


def wheel_at(body, rng, at, turn, r=48.0):
    at, around = np.asarray(at, float), 24
    tone = rng.uniform(0.42, 0.58)
    for profile, panel, low, high in (([(r - 3.4, 3.3), (r - 3.4, -3.3), (r + 3.4, -3.3)], "boards", 1, 14), ([(r + 3.4, -3.1), (r + 4.4, -3.0), (r + 4.4, 3.0), (r + 3.4, 3.1)], "iron", 2, 11),
                                      ([(r + 3.4, 3.3), (r - 3.4, 3.3)], "boards", 18, 24.5)):
        spun(body, profile, around, at, turn, panel, 0, WIDE, low, high, tone)
    spun(body, [(7, -10), (8.5, 0), (7, 10), (5, 10.5)], 10, at, turn, "boards", 30, 60, 35, 50, tone)
    disc(body, rng, 5.2, 10.4, 10, at, turn, "iron", 0.5)
    there = rng.random(12) > 0.12
    for k in np.nonzero(there)[0]:
        a = k * np.pi / 6 + 0.26
        board(body, rng, at + turn @ (r * 0.52 * np.cos(a), r * 0.52 * np.sin(a), 0), (r * 0.44, 1.9, 1.7), turn @ yaw(a), tone, ("-x", "+x"))


def wheel():
    rng, body = np.random.default_rng(106), Body()
    wheel_at(body, rng, (0, 0, 9.5), tilt(0.07, 0.08, 0.3), 46)
    return body


def bench_at(body, rng, turn=LEVEL, base=(0, 0, 0)):
    base = np.asarray(base, float)
    for y, z in ((-9, 44), (9, 44)):
        board(body, rng, base + turn @ (0, y, z), (88, 8.3, 2.4), turn)
    for x in (-70, 70):
        board(body, rng, base + turn @ (x, 0, 21), (3, 15, 21), turn)
        board(body, rng, base + turn @ (x, 17, 62), (3, 1.8, 24), turn)
    board(body, rng, base + turn @ (0, 18, 74), (88, 2.0, 11), turn)


def bench():
    rng, body = np.random.default_rng(107), Body()
    bench_at(body, rng)
    return body


def bench_over():
    """Fallen on its back."""
    rng, body = np.random.default_rng(108), Body()
    bench_at(body, rng, tilt(-np.pi / 2 * 1.03), (0, -42, 23))
    return body


def cart():
    """A wagon that still stands on both wheels, its shafts on the ground, with what it carried."""
    return cart_of(109, tilt(0, 0.10), 50.0, False)


def cart_broken():
    """A wagon that has lost a wheel and lies on its corner (`Town.make_cart`)."""
    return cart_of(110, tilt(0.23, -0.05), 44.0, True)


def cart_of(seed, turn, high, lost):
    rng, body = np.random.default_rng(seed), Body()
    base = np.array((0, 0, high))
    boards(body, rng, base + turn @ (0, 0, 12), (112, 58, 2.2), turn, 7, 1, 0.08, ("-z",), 0.05)
    for y in (-58, 58):
        boards(body, rng, base + turn @ (0, y, 32), (112, 2.0, 17), turn, 2, 2, 0.0, ("-z",), 0.10 if lost else 0.03)
        for x in (-104, -35, 35, 104):
            board(body, rng, base + turn @ (x, y * 1.03, 28), (3.2, 2.6, 23), turn, None, ("-z",))
        board(body, rng, base + turn @ (182, y * 0.62, 6), (88, 3.6, 4.0), turn @ tilt(0, 0.13, 0.02))
    board(body, rng, base + turn @ (-18, 0, 2), (6, 74, 6), turn)
    upright = turn @ tilt(np.pi / 2)
    for y in (-72, 72):
        if not (lost and y < 0):
            wheel_at(body, rng, base + turn @ (-18, y, 2), upright, 52)
    if lost:
        wheel_at(body, rng, (*(turn @ (-60, -128, 0))[:2], 9.5), tilt(0.05, 0.08, 1.0), 52)
    for x, y in ((-70, -18), (-25, 24), (35, -22)) if not lost else ((-70, -18), (-22, 20)):
        barrel_at(body, rng, base + turn @ (x, y, 47), turn @ tilt(0, rng.normal(0, 0.05), rng.uniform(0, 6)), 0.74, False, None, 12)
    if lost:
        barrel_at(body, rng, (40, -112, 24), yaw(0.7) @ tilt(0, np.pi / 2), 0.74, False, None, 12)
    crate_at(body, rng, base + turn @ (72, 16, 33), turn, 22)
    return body


# the market -----------------------------------------------------------------------------------------------------------------------------


def cloth_at(body, rng, middle, turn, wide=138.0, deep=98.0, sag=30.0, holes=0.04, step=8.0, hangs=None):
    """`void_town_parts.sheet`: it hangs through between its corners and is torn; `hangs(x, y)` adds to how deep."""
    a, b = rng.uniform(0, 1e3, 3), rng.uniform(0, 1e4, 3)

    def field(u, v):
        flat = np.stack((u, v, 0 * u), -1).reshape(-1, 3)
        rip = noise(flat * (1, 0.55, 1) + b, 30, 6) + 0.25 * noise(flat, 12, 7)
        edge = np.maximum(np.abs(u) / wide, np.abs(v) / deep)
        whole = 0.75 - holes - rip.reshape(u.shape) - 0.45 * np.clip((edge - 0.90) / 0.10, 0, 1)
        whole = np.where(edge < 0.3, np.maximum(whole, 0.1), whole)
        return np.minimum(whole * 20, (1 - edge) * deep)
    u, v, cells = torn(field, 2 * wide, 2 * deep, step)
    x, y = u / wide, v / deep
    flat = np.stack((u, v, 0 * u), -1).reshape(-1, 3)
    fold = 4.5 * noise(flat * (1, 0.35, 1) + a, 26, 4) + 1.6 * noise(flat + 500, 13, 5)
    z = sag * (x**2 * 0.55 + y**2 * 0.55 - 0.7) * (1 - 0.3 * x**2 * y**2) + fold.reshape(u.shape)
    z = z + (0 if hangs is None else hangs(u, v))
    n, m = u.shape
    i, j = np.nonzero(cells)
    faces = np.stack((i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1), 1)
    places = PANELS["cloth"].at(np.clip((u + wide) / (2 * wide), 0.004, 0.996) * (CLOTH - 1), np.clip((v + deep) / (2 * deep), 0.004, 0.996) * CLOTH_HIGH).reshape(-1, 2)
    p = np.stack((u, v, z), -1).reshape(-1, 3) @ turn.T + np.asarray(middle, float)
    body.add("cloth", p, faces, places[faces], np.full(len(p), 0.5))


BOWL = ((2, 0), (6, 0), (12, 7), (11, 7.5), (5, 2.5), (0.8, 2))


def stall():
    """A market stall under a torn cloth (`Town.make_stall`)."""
    rng, body = np.random.default_rng(111), Body()
    legs = {(x, y): 205 - 34 * (y < 0) - rng.uniform(0, 12) for x in (-118, 118) for y in (-78, 78)}
    for (x, y), z in legs.items():
        beam(body, rng, (x, y, -4), (x + rng.normal(0, 7), y, z), 8)
    for y in (-78, 78):
        beam(body, rng, (-124, y, legs[(-118, y)] - 4), (124, y, legs[(118, y)] - 4), 6)
    cloth_at(body, rng, (0, 0, 205), tilt(0.18))
    counter(body, rng, LEVEL, (0, 0, 0))
    for x in (-60, -5, 52):
        crate_at(body, rng, (x, 52 + rng.normal(0, 6), 17), yaw(rng.normal(0, 0.2)), 20, x == -5)
    return body


def counter(body, rng, turn, base, bowls=5):
    base = np.asarray(base, float)
    boards(body, rng, base + turn @ (0, -30, 78), (106, 36, 2), turn, 4, 1, 0.0, ("-z",), 0.04)
    for x in (-88, 88):
        board(body, rng, base + turn @ (x, -30, 38), (4, 30, 38), turn)
    for _ in range(bowls):
        x, y = rng.uniform(-95, 95), rng.uniform(-58, -6)
        spun(body, BOWL, 12, base + turn @ (x, y, 80), turn, "bowl", rng.uniform(0, 300), 75, 5, 30, rng.uniform(0.5, 0.68))


def stall_fallen():
    """Two of its posts have broken: the cloth hangs down to the ground on that side and the counter has tipped."""
    rng, body = np.random.default_rng(112), Body()
    for x, y, z in ((-118, 78, 196), (118, 78, 188), (-118, -78, 64), (118, -78, 158)):
        beam(body, rng, (x, y, -4), (x + rng.normal(0, 8), y + rng.normal(0, 5), z), 8)
    beam(body, rng, (-124, 78, 190), (124, 78, 182), 6)
    beam(body, rng, (-150, -106, 4), (112, -84, 152), 6)
    beam(body, rng, (-120, -84, 62), (-176, -122, 5), 8)

    def hangs(u, v):
        """Down to the broken post at the left front corner."""
        return -128 * np.clip((40 - u) / 178, 0, 1) ** 1.3 * np.clip((60 - v) / 158, 0, 1) ** 1.2

    cloth_at(body, rng, (-2, -2, 200), tilt(0.14), 138, 98, 30, 0.10, 8.0, hangs)
    counter(body, rng, tilt(0.0, -0.20, 0.06), (22, 12, -6), 2)
    crate_at(body, rng, (70, 48, 17), yaw(0.3), 20)
    for x, y in ((-30, -128), (28, -140), (66, -112)):
        spun(body, BOWL, 12, (x, y, 0.5), tilt(rng.normal(0, 0.1)), "bowl", rng.uniform(0, 300), 75, 5, 30, 0.6)
    return body


#: A filled sack from its closed end to its open mouth: how far along, how far from its middle, how deep it is folded there.
SACK = np.array(((-31, 3, 0), (-29, 12, 0.05), (-21, 19, 0.03), (-7, 21, 0.02), (7, 19, 0.05), (17, 13, 0.14), (24, 5.2, 0.24), (26.5, 5.0, 0.20), (31, 8.5, 0.34), (37, 12.5, 0.42)))


def sack_at(body, rng, at, turn, size=1.0, around=16):
    a = 2 * np.pi * (np.arange(around + 1) % around) / around - np.pi / 2
    x, r, deep = (SACK[:, k, None] for k in range(3))
    # FOLDS run from the cord into the cloth; five of them, no two alike.
    folds = np.sin(5 * a + rng.uniform(0, 6)) + 0.6 * np.sin(3 * a + rng.uniform(0, 6))
    r = r * (1 + deep * folds)
    p = np.stack((x + 0.12 * r * folds * (x > 28), r * np.cos(a), 0.66 * r * np.sin(a) - 4.5 * np.clip((x - 8) / 18, 0, 1)), -1)
    dents = noise(p.reshape(-1, 3) + rng.uniform(0, 1e4, 3), 13, 3).reshape(p.shape[:2])
    dents[:, -1] = dents[:, 0]
    p[:, :, 1:] *= (1 + 0.20 * dents * (x < 20))[:, :, None]
    # IT LIES on its belly.
    p[:, :, 2] = np.maximum(p[:, :, 2], -10.5)
    left, low = CLOTH + 16, rng.uniform(4, CLOTH_HIGH - 86)
    along = np.r_[0, np.cumsum(np.hypot(*np.diff(SACK[:, :2], axis=0).T))]
    for rows, tone in ((range(0, 6), rng.uniform(0.46, 0.64)), ((6,), 0.16), ((7, 8), rng.uniform(0.50, 0.64))):
        faces, laid = [], []
        for i in rows:
            for j in range(around):
                if i < 6 and (p[[i, i, i + 1, i + 1], [j, j + 1, j + 1, j], 2] < -10.4).all():
                    continue
                faces.append((i * (around + 1) + j, i * (around + 1) + j + 1, (i + 1) * (around + 1) + j + 1, (i + 1) * (around + 1) + j))
                laid.append(rect("cloth", left + 98 * j / around, left + 98 * (j + 1) / around, low + along[i], low + along[i + 1]))
        where = p.reshape(-1, 3) * size @ turn.T + np.asarray(at, float)
        body.add("sack", where, faces, laid, tone)
    # ONE SEES INTO ITS MOUTH, which has corners of its own: no two faces may share all four.
    body.add("sack", where, [f[::-1] for f in faces[-around:]], [one[::-1] for one in laid[-around:]], tone * 0.6)


def sack():
    rng, body = np.random.default_rng(113), Body()
    sack_at(body, rng, (0, 0, 11), tilt(0, 0.05, 0.4))
    return body


def sacks():
    rng, body = np.random.default_rng(114), Body()
    for at, turn in (((-26, 4, 11), (0.05, 0, 0.2)), ((30, -6, 11), (0, 0, 1.7)), ((-2, 8, 29), (0.12, 0.10, -0.5)), ((20, 42, 11), (0, 0, 2.9))):
        sack_at(body, rng, at, tilt(*turn), rng.uniform(0.95, 1.1), 12)
    return body


JAR = np.array(((11, 0), (18, 12), (20, 26), (17, 40), (9, 50), (8, 55), (11, 58), (9, 58), (7, 54), (6.5, 46)))


def jar():
    rng, body = np.random.default_rng(115), Body()
    spun(body, JAR * 1.05, 16, (0, 0, 0), tilt(0.03, 0.02), "bowl", 0, 126, 2, 80, 0.5)
    spun(body, JAR * 0.72, 14, (33, -14, 0), tilt(0.02, -0.04), "bowl", 180, 90, 4, 62, 0.42)
    del rng
    return body


def jar_broken():
    """Lies on its side with a piece out of it; its pieces lie before it."""
    rng, body = np.random.default_rng(116), Body()
    inner = np.array(((6, 53), (15.4, 39), (18.3, 26), (16.3, 13), (9.5, 2)))
    whole = np.vstack((JAR[:8], inner))

    def gone(a, row):
        up = {0: 6, 1: 19, 2: 33, 3: 45, 8: 46, 9: 32, 10: 19, 11: 7}.get(row, 54)
        return np.hypot(1.25 * np.angle(np.exp(1j * (a - 3.6))), (up - 26) / 17) < 1.0
    spun(body, whole, 18, (-14, 0, 19), yaw(0.4) @ tilt(0, np.pi / 2 - 0.04), "bowl", 30, 126, 2, 108, 0.5, gone)
    for _ in range(6):
        at = (*(rng.normal(0, 13, 2) + (12, -30)), 1.4)
        box(body, "shard", at, (rng.uniform(3, 8), rng.uniform(3, 6), 0.9), tilt(rng.normal(0, 0.2), rng.normal(0, 0.2), rng.uniform(0, 6)), lambda w, h, u=rng.uniform(0, 380): rect("bowl", u, u + w, 20, 20 + h),
            0.5, 1.2, rng, ("-z",))
    return body


# water -------------------------------------------------------------------------------------------------------------------------------------


def well():
    rng, body = np.random.default_rng(117), Body()
    for row, z in enumerate((4, 21, 38, 55, 71)):
        for k in range(22):
            b = (k + 0.5 * (row % 2)) / 22 * 2 * np.pi + rng.normal(0, 0.02)
            r = 66 + rng.normal(0, 0.6)
            if row == 4 and k in (4, 5):
                continue
            block(body, rng, (r * np.cos(b), r * np.sin(b), z), (12, 9.3, 8.2), tilt(0, 0, b), None, 1.8, 0.7, () if row > 2 else ("-x", "+y", "-y"))
    spun(body, [(55, 66), (55, 3)], 22, panel="stones", low=0, high=70, tone=0.16)
    disc(body, rng, 47, 3.2, 22, panel="gravel", tone=0.03)
    spun(body, [(56, 3), (46, 3.2)], 22, panel="gravel", low=0, high=10, tone=0.03)
    for s in (-1, 1):
        beam(body, rng, (s * 70, 0, 0), (s * 66, 0, 178), 11)
    beam(body, rng, (-84, 0, 166), (84, 0, 160), 12)
    spun(body, [(12, 0), (15, 27), (13.6, 27), (11.5, 4), (1, 4)], 12, (52, -34, 79), LEVEL, "staves", 0, 100, 0, 60, 0.5)
    # THE ROPE still hangs down its middle.
    board(body, rng, (6, 0, 90), (0.9, 0.9, 74), LEVEL, 0.5)
    return body


def fountain():
    """Dry: a wide basin of curved stones, torn open on one side, a pillar in its middle, and an upper bowl. What looks out of that is `fountain_eye`."""
    rng, body = np.random.default_rng(118), Body()
    n = 34
    for row, (r, z, half) in enumerate(((172, 7, (20, 15.7, 10)), (169, 27, (15, 15.3, 10)), (168, 46, (15, 15.2, 9)), (170, 61, (21, 15.6, 6)))):
        for k in range(n):
            a = (k + 0.5 * (row % 2)) / n * 2 * np.pi
            if row and np.abs((a - 5.2 + np.pi) % (2 * np.pi) - np.pi) <= 0.30 + 0.15 * row:
                continue
            at = (r * np.cos(a), r * np.sin(a), z)
            turn = tilt(rng.normal(0, 0.012), rng.normal(0, 0.02), a)
            tone = rng.uniform(0.46, 0.66)
            if row == 3:
                block(body, rng, at, half, turn, tone, 3.2, 1.2)
            else:
                block(body, rng, at, half, turn, tone, 2.2, 0.8)
    for _ in range(7):
        # WHAT HAS FALLEN OUT OF IT lies before the gap.
        a, r = 5.2 + rng.normal(0, 0.28), rng.uniform(200, 236)
        stone(body, rng, (r * np.cos(a), r * np.sin(a), 6), (rng.uniform(11, 19), rng.uniform(9, 14), 7.5), tilt(rng.normal(0, 0.15), rng.normal(0, 0.15), rng.uniform(0, 6)))
    spun(body, [(158, 30), (152, 10), (104, 7.5), (56, 7), (30, 7)], 34, panel="gravel", low=0, high=98, tone=0.42)
    for _ in range(26):
        p = rng.normal(0, 72, 2)
        if 46 < np.linalg.norm(p) < 138:
            s = rng.uniform(2.5, 8)
            stone(body, rng, (*p, 7.5 + 0.3 * s), s * np.array((1.1, 0.9, 0.7)), tilt(rng.normal(0, 0.3), 0, rng.uniform(0, 6)), None, 4)
    block(body, rng, (0, 0, 22), (40, 40, 16), yaw(0.3), 0.58, 3.5, 1.5)
    spun(body, [(36, 37), (34, 44), (34.5, 90), (38, 97)], 22, panel="bowl", low=5, high=70, tone=0.56)
    spun(body, [(24, 96), (30, 110), (62, 126), (70, 136), (70, 143), (62, 143), (52, 134), (25, 124)], 32, panel="bowl", low=0, high=110, tone=0.6)
    return body


def fountain_eye():
    """A dark lump that fills the upper bowl, with one large eye that looks about. It wears the living set; stand it where the fountain stands."""
    import void_piece_living as living

    body = living.arm(living.spline(np.array([(2, 10, 96), (0, 4, 112), (0, -4, 128), (0, -14, 141)], float), 40), np.interp(np.linspace(0, 1, 40), (0, 0.3, 0.7, 1), (34, 58, 60, 52)), 1180, end_eye=0.80, suckers=0.0)
    # IT LIES IN A STONE BOWL: nothing of it sways.
    for part in body.parts:
        part[3][:, 3] = 0.0
    return body


# what lies about ------------------------------------------------------------------------------------------------------------------------------


def slate_at(body, rng, at, lean=0.2, half=None):
    i, j = int(rng.integers(SLATES[0])), int(rng.integers(SLATES[1]))

    def places(w, h):
        if h > 6:
            return rect("slates", i * SLATE[0] + 0.5, (i + 1) * SLATE[0] - 0.5, j * SLATE[1] + 0.5, (j + 1) * SLATE[1] - 0.5)
        return rect("slates", i * SLATE[0] + 1, i * SLATE[0] + 1 + min(w, 48), j * SLATE[1] + 1, j * SLATE[1] + 1 + h)
    half = (rng.uniform(8, 15), rng.uniform(9, 17), 0.9) if half is None else half
    box(body, "slate", at, half, tilt(rng.normal(0, lean), rng.normal(0, lean), rng.uniform(0, 6.28)), places, rng.uniform(0.42, 0.75), 1.0, rng, ("-z",))






def stone_big():
    """One block of a wall, and what broke off it."""
    rng, body = np.random.default_rng(124), Body()
    block(body, rng, (0, 0, 13), (30, 21, 17), tilt(0.14, 0.10, 0.5), 0.54, 4.5, 2.2)
    for _ in range(6):
        s = rng.uniform(3, 8)
        stone(body, rng, (*(rng.normal(0, 17, 2) + (26, -22)), 0.5 * s), s * np.array((1.1, 0.9, 0.7)), tilt(*rng.normal(0, 0.3, 2), rng.uniform(0, 6)), None, 4)
    return body


def sett_at(body, rng, cell, middle, turn, high=6.0, sides=True, tone=None):
    """One stone of the paving, its own picture on it."""
    a, b, low, top = cell
    hx, hy = (b - a) / 2 - 0.7, (top - low) / 2 - 0.7
    ring = np.array(((-1, -1), (1, -1), (1, 1), (-1, 1)), float)
    corners = np.vstack((np.c_[ring * (hx - 0.9, hy - 0.9), np.full(4, high)], np.c_[ring * (hx, hy), np.zeros(4)]))
    faces, laid = [(0, 1, 2, 3)], [rect("setts", a + 1.4, b - 1.4, low + 1.4, top - 1.4)]
    for k in range(4) if sides is True else sides:
        n, long = (k + 1) % 4, 2 * (hx, hy)[k % 2]
        long = min(long, b - a - 3)
        faces.append((k + 4, n + 4, n, k))
        laid.append(rect("setts", a + 1.5, a + 1.5 + long, low + 1.6, low + 1.6 + min(high, top - low - 3.2)))
    body.add("sett", corners @ turn.T + np.asarray(middle, float), faces, laid, rng.uniform(0.42, 0.6) if tone is None else tone)



def fallen_wall():
    """A large piece of a wall that lies as it fell, its stones still joined (`Town.make_slab`)."""
    rng, body = np.random.default_rng(126), Body()
    cells = parts.rows(rng, (-75, 75), (-48, 48), (13, 20), (16, 38))
    turn = tilt(0.09, 0.03)
    for a, b, low, high in cells:
        x, y = (a + b) / 2, (low + high) / 2
        if np.hypot(x / 78, y / 52) + 0.2 * rng.random() < 1:
            block(body, rng, turn @ (x, y, 0) + (0, 0, 13), ((b - a) / 2 - 0.8, (high - low) / 2 - 0.8, 13 + rng.normal(0, 0.8)), turn @ tilt(*rng.normal(0, 0.02, 3)), None, 2.2, 0.8)
    for _ in range(16):
        s, a = rng.uniform(3.5, 9), rng.uniform(0, 6.28)
        r = rng.uniform(0.95, 1.35)
        stone(body, rng, (82 * r * np.cos(a), 58 * r * np.sin(a), 0.5 * s), s * np.array((1.1, 0.9, 0.7)), tilt(*rng.normal(0, 0.25, 2), a), None, 4)
    return body






# adrift -----------------------------------------------------------------------------------------------------------------------------------------


def plate(seed, size, paved, setts=True):
    """A piece of ground that has broken off (`Town.drifting`): its level upper side with what is left of its paving, and torn rock below. `size` is its radius."""
    rng, body = np.random.default_rng(seed), Body()
    normals = rng.normal(size=(9, 2))
    normals /= np.linalg.norm(normals, axis=1, keepdims=True)
    off, dice = rng.uniform(0.62, 0.98, 9), rng.uniform(0, 5000, 3)

    def field(x, y):
        q = np.stack((x, y), -1) / size
        far = (q @ normals.T / off).max(-1)
        flat = np.stack((x, y, 0 * x), -1).reshape(-1, 3) + dice
        return (1 - np.maximum(far, np.linalg.norm(q, axis=-1))) * size + (0.09 * size * noise(flat, 0.45 * size, 5) + 6 * noise(flat, 24, 6)).reshape(x.shape)

    def high(x, y):
        flat = np.stack((np.ravel(x), np.ravel(y), 0 * np.ravel(x)), -1) + dice
        return (0.035 * size * noise(flat, 0.7 * size, 5) + 2.5 * noise(flat, 26, 6)).reshape(np.shape(x))

    step = 50.0 if size > 130 else 25.0
    many = 2 * int(np.ceil(size * 1.15 / step)) * step
    u, v, cells = torn(field, many, many, step)
    z = high(u, v)
    n, m = u.shape
    i, j = np.nonzero(cells)
    faces = np.stack((i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1), 1)
    # THE PICTURE OF THE EARTH goes up and down again along y, so that it never begins with a step.
    across, up = int(WIDE / step), int(made_of.EARTH_HIGH / step)
    laid = []
    for a, b in zip(i, j, strict=True):
        x0, y0 = (a - (n - 1) / 2) * step, (b - (m - 1) / 2) * step
        turn, row = divmod(b, up)
        x, y = (np.array([w[p, q] for p, q in ((a, b), (a + 1, b), (a + 1, b + 1), (a, b + 1))]) for w in (u, v))
        du, dv = x - x0, y - y0
        vv = row * step + dv
        vv = made_of.EARTH_HIGH - vv if turn % 2 else vv
        laid.append(PANELS["earth"].at(np.clip(a % across * step + du, -RIM_IN, WIDE + RIM_IN), np.clip(vv, -RIM_IN, made_of.EARTH_HIGH + RIM_IN)))
    body.add("earth", np.stack((u, v, z), -1).reshape(-1, 3), faces, np.array(laid), 0.5)
    for ring in rim_of(cells):
        sides(body, np.array([(u[a, b], v[a, b], z[a, b]) for a, b in ring]), size, dice)
    if setts:
        angle = rng.uniform(0, 3.14)
        back = yaw(angle)
        reach = int(np.ceil(size * 1.3 / SETTS_HIGH))
        rows = np.vstack([SETTS[SETTS[:, 1] < WIDE - 1] + (-WIDE / 2 + WIDE * p, -WIDE / 2 + WIDE * p, SETTS_HIGH * k, SETTS_HIGH * k) for k in range(-reach, reach) for p in ((0,) if size < 190 else (-1, 0, 1))])
        own = np.tile(SETTS[SETTS[:, 1] < WIDE - 1], (len(rows) // int((SETTS[:, 1] < WIDE - 1).sum()), 1))
        middle = np.c_[(rows[:, 0] + rows[:, 1]) / 2, (rows[:, 2] + rows[:, 3]) / 2]
        at = middle @ back[:2, :2].T
        flat = np.c_[at, 0 * at[:, 0]]
        grown = 0.5 + 0.5 * noise(flat + dice, 95, 3) + 0.10 * rng.random(len(at))
        there = (field(at[:, 0], at[:, 1]) > 9) & (grown < paved)
        # WHERE A STONE HAS NO NEIGHBOUR one sees its side.
        half = np.c_[(rows[:, 1] - rows[:, 0]) / 2, (rows[:, 3] - rows[:, 2]) / 2]
        kept = np.nonzero(there)[0]
        for k in kept:
            open_ = []
            for s, way in enumerate(((0, -1), (1, 0), (0, 1), (-1, 0))):
                beside = middle[k] + np.array(way) * (half[k] + 4)
                near = (np.abs(middle[kept] - beside) < half[kept]).all(1).any()
                if not near:
                    open_.append(s)
            height = float(high(at[k, 0], at[k, 1]))
            sett_at(body, rng, own[k], (*at[k], height - 2), back @ tilt(*rng.normal(0, 0.03 + 0.05 * bool(open_), 2)), rng.uniform(4.0, 6.5), open_)
    for _ in range(int(size / 22)):
        p = rng.normal(0, 0.45 * size, 2)
        if field(np.array([p[0]]), np.array([p[1]]))[0] > 12:
            s = np.clip(4 * (rng.random() + 0.03) ** -0.5, 4, 17)
            stone(body, rng, (*p, float(high(p[0], p[1])) + 0.5 * s), s * np.array((1.1, 0.9, 0.72)), tilt(*rng.normal(0, 0.3, 2), rng.uniform(0, 6)), None, 6 if s > 8 else 4)
    return body


def sides(body, rim, size, dice):
    """Torn rock below a rim: rings that draw in toward a blunt end."""
    n = len(rim)
    middle = np.array((*rim[:, :2].mean(0), 0))
    share = np.array((0, 0.07, 0.22, 0.45, 0.72, 1.0))
    draws = np.array((1.0, 1.03, 0.96, 0.80, 0.52, 0.16))
    rows = []
    for t, s in zip(share, draws, strict=True):
        p = (rim - middle) * (s, s, 1) + middle
        p[:, 2] = rim[:, 2] * (1 - t) - t * 0.95 * size
        if t:
            way = np.c_[(rim - middle)[:, :2] / np.maximum(np.linalg.norm((rim - middle)[:, :2], axis=1, keepdims=True), 1), 0 * rim[:, 0]]
            p += way * (0.16 * size * shards(p + dice, 0.42 * size, 3)[0] + 0.05 * size * noise(p + dice, 0.2 * size, 4))[:, None] * min(1, 5 * t)
        rows.append(p)
    faces, laid = [], []
    for k in range(len(rows) - 1):
        for j in range(n):
            i = (j + 1) % n
            faces.append(((k + 1) * n + j, (k + 1) * n + i, k * n + i, k * n + j))
            left = 50.0 * (j % 8)
            laid.append(rect("rock", left, left + 50, made_of.ROCK_HIGH * (1 - share[k + 1]), made_of.ROCK_HIGH * (1 - share[k])))
    body.add("rock", np.vstack(rows), faces, laid, np.repeat((0.5, 0.48, 0.44, 0.40, 0.36, 0.30), n))


PLATES = {"drift_1": (132, 115, 0.44), "drift_2": (133, 150, 0.58), "drift_3": (136, 250, 0.46)}



def sunken(seed, size, half, roof, walls):
    """A house that has gone down with its ground, tilted, seen far below in the haze: few, large faces. `roof`: 0 none, 1 one slope, 2 both; `walls`: how high each of the four stands."""
    body, rng = plate(seed, size, 0, False), np.random.default_rng(seed + 50)
    hx, hy = half
    for k, tall in enumerate(walls):
        at, h = ((0, -hy), (hx, 0), (0, hy), (-hx, 0))[k], ((hx, 20), (20, hy), (hx, 20), (20, hy))[k]
        long = 2 * max(h)
        cuts = np.linspace(-long / 2, long / 2, int(np.ceil(long / 70)) + 1)
        for a, b in zip(cuts[:-1], cuts[1:], strict=True):
            top = tall * (1 if tall > 200 else rng.uniform(0.7, 1.25))
            m, own = (a + b) / 2, (b - a) / 2
            middle = (m, at[1]) if h[0] > h[1] else (at[0], m)
            box(body, "sunken wall", (*middle, top / 2 - 6), (own, 20, top / 2 + 6) if h[0] > h[1] else (20, own, top / 2 + 6), LEVEL,
                lambda w, hh, r=rng.integers(0, 3): rect("stones", 50 * r, 50 * r + min(w, 200), 0.5, 0.5 + min(hh, 142)), rng.uniform(0.42, 0.55), 2.5, rng, ("-z",))
    eaves, ridge = 262.0, 262.0 + hy * 0.95
    for side in (-1, 1)[: roof]:
        rows, long = 4, 2 * (hx + 24)
        cuts = np.linspace(-long / 2, long / 2, 5)
        for r in range(rows):
            for a, b in zip(cuts[:-1], cuts[1:], strict=True):
                if rng.random() < 0.12:
                    continue
                t0, t1 = r / rows, (r + 1) / rows
                y0, y1, z0, z1 = side * (hy + 30) * (1 - t0), side * (hy + 30) * (1 - t1), eaves + (ridge - eaves) * t0, eaves + (ridge - eaves) * t1
                lift = rng.uniform(0, 4)
                four = [(a, y0, z0 + lift), (b, y0, z0 + lift), (b, y1, z1), (a, y1, z1)]
                left = 100.0 * int(rng.integers(3))
                laid = rect("slates", left, left + 100, 0.5, 91.5)
                body.add("sunken roof", four if side < 0 else four[::-1], [(0, 1, 2, 3)], laid if side < 0 else laid[::-1], rng.uniform(0.38, 0.55))
        if roof:
            for x in (-hx, hx):
                if side == -1 or roof == 2:
                    tri = np.array([(x, side * hy, eaves), (x, 0, eaves), (x, 0, ridge - 14), (x, side * hy * 0.5, (eaves + ridge) / 2)])
                    tri = tri if side * x > 0 else tri[::-1]
                    body.add("sunken gable", tri, [(3, 2, 1, 0)], rect("stones", 0, 140, 0, 140), 0.46)
    return body


SUNKEN = {"sunken_1": (141, 300, (165, 120), 2, (262, 262, 262, 262)), "sunken_2": (142, 330, (180, 130), 1, (262, 262, 110, 262)), "sunken_3": (143, 280, (150, 112), 0, (262, 130, 90, 240)),
          "sunken_4": (144, 360, (185, 135), 2, (262, 262, 262, 262))}


# the ruins' floors ------------------------------------------------------------------------------------------------------------------------------


def lie(body, rng, q, high, stones, small, slates):
    """`House.lie` in this set."""
    order = iter(zip(q, high, strict=True))
    for _, (at, up) in zip(range(stones), order, strict=False):
        half = np.array((rng.uniform(8, 18), rng.uniform(6.5, 11), rng.uniform(5.5, 9)))
        stone(body, rng, (*at, half[2] * 0.6 + up * rng.random()), half, tilt(*rng.normal(0, 0.32, 2), rng.uniform(0, 6.28)))
    for _, (at, up) in zip(range(small), order, strict=False):
        half = rng.uniform(3, 8) * np.array((1.1, 0.9, 0.75))
        stone(body, rng, (*at, half[2] * 0.5 + up * rng.random()), half, tilt(*rng.normal(0, 0.4, 2), rng.uniform(0, 6.28)), None, 4)
    for _, (at, up) in zip(range(slates), order, strict=False):
        slate_at(body, rng, (*at, 2.0 + up * rng.random()), 0.22)


def spread(rng, wide, deep, many=400):
    q = rng.normal(0, 0.42, (many, 2)) * (wide, deep)
    return q, 26 * np.exp(-1.6 * np.hypot(*(q / (wide, deep)).T))


def fill_rafters():
    """Part of a roof that came down inside: rafters over each other with battens still on them, and slates."""
    rng, body = np.random.default_rng(151), Body()
    for a, b in (((-150, -70, 7), (120, -20, 26)), ((-120, 64, 8), (96, 8, 44)), ((-60, -96, 30), (-20, 110, 9)), ((40, -90, 8), (150, 84, 20)), ((-160, 10, 8), (-50, 86, 14))):
        beam(body, rng, a, b, 11, 13)
    for k in range(5):
        board(body, rng, (-60 + 34 * k, -44 + 7 * k, 26 + 1.5 * k), (3, 52, 1.6), tilt(0.05, 0.02, -0.15 + rng.normal(0, 0.06)))
    q, up = spread(rng, 170, 110)
    lie(body, rng, q, up * 0.5, 5, 14, 46)
    return body


def fill_slates():
    """Slates in a sheet, as they slid down."""
    rng, body = np.random.default_rng(152), Body()
    for _ in range(74):
        q = rng.normal(0, 0.45, 2) * (130, 85)
        slate_at(body, rng, (*q, 1.5 + 9 * np.exp(-np.hypot(q[0] / 110, q[1] / 70)) * rng.random() * 2), 0.12)
    for _ in range(3):
        board(body, rng, (*rng.normal(0, 55, 2), 7), (rng.uniform(45, 80), 2.4, 1.6), tilt(0, rng.normal(0, 0.06), rng.normal(0.2, 0.3)))
    return body


def fill_heap():
    """Stones of the wall on the floor inside."""
    rng, body = np.random.default_rng(153), Body()
    q, up = spread(rng, 140, 115)
    lie(body, rng, q, up, 30, 34, 26)
    beam(body, rng, (-96, 30, 10), (70, -52, 34), 11, 13)
    return body


def bed():
    """A bed with a broken leg, its straw sack half off it."""
    rng, body = np.random.default_rng(154), Body()
    turn, base = tilt(0.0, 0.16, 0.0), np.array((0, 0, 30.0))
    for y in (-42, 42):
        board(body, rng, base + turn @ (0, y, 0), (100, 3, 8), turn)
    for k, x in enumerate(np.linspace(-84, 84, 8)):
        if k not in (2, 5):
            board(body, rng, base + turn @ (x, 0, 3), (7.5, 41, 1.5), turn)
    for x, tall in ((-102, 36), (102, 22)):
        boards(body, rng, base + turn @ (x, 0, tall / 2), (2.6, 46, tall / 2 + 10), turn, 3 if tall > 30 else 2, 2)
        for y in (-46, 46):
            board(body, rng, base + turn @ (x, y, (tall - 26) / 2), (4, 4, (tall + 30) / 2 if x < 0 else tall / 2 + 2), turn)
    # THE STRAW SACK.
    n, m = 12, 7
    u, v = np.meshgrid(np.linspace(-78, 62, n), np.linspace(-46, 34, m), indexing="ij")
    flat = np.stack((u, v, 0 * u), -1).reshape(-1, 3)
    p = flat.copy()
    edge = np.minimum(np.minimum(u + 78, 62 - u), np.minimum(v + 46, 34 - v)).ravel()
    p[:, 2] = 6 + 9 * np.clip(edge / 12, 0, 1) ** 0.5 + 3.5 * noise(flat + 300, 30, 4)
    p = p @ turn.T + base
    over = np.clip((-26 - v.ravel()) / 20, 0, 1)
    p[:, 2] -= 26 * over**1.5
    p[:, 1] += 6 * over
    i, j = (a.ravel() for a in np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing="ij"))
    faces = np.stack((i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1), 1)
    places = PANELS["cloth"].at(CLOTH + 16 + (v.ravel() + 46) * 1.2, 20 + (u.ravel() + 78) * 1.15)
    body.add("straw sack", p, faces, places[faces], 0.5)
    ring = [*range(0, n * m, m), *range((n - 1) * m + 1, n * m), *range((n - 2) * m + m - 1, 0, -m), *range(m - 2, 0, -1)]
    foot = p[ring] - (0, 0, 8)
    k = len(ring)
    body.add("straw sack", np.vstack((p[ring], foot)), [(a + k, (a + 1) % k + k, (a + 1) % k, a) for a in range(k)], [rect("cloth", CLOTH + 14, CLOTH + 26, 4, 12)] * k, 0.42)
    return body


def hearth():
    """A hearth whose chimney has fallen: two cheeks, a back, a beam across, ash and a pot. It stands with its back (+y) against a wall."""
    rng, body = np.random.default_rng(155), Body()

    def course(x0, x1, y, z, deep, high, along=True):
        at = x0
        while at < x1 - 8:
            w = min(rng.uniform(20, 36), x1 - at)
            w = x1 - at if x1 - at - w < 12 else w
            m, half = at + w / 2, (w / 2 - 0.6, deep, high / 2 - 0.4)
            block(body, rng, (m, y, z + high / 2) if along else (y, m, z + high / 2), half if along else (deep, w / 2 - 0.6, high / 2 - 0.4), tilt(*rng.normal(0, 0.012, 3)), None, 1.8, 0.8)
            at += w
    z = -4.0
    for row in range(8):
        high = rng.uniform(15, 20)
        torn_ = (0, 0, 0, 0, 0, 16, 40, 64)[row]
        course(-78 + torn_, 78 - 0.4 * torn_, 38, z, 14, high)
        if row < 4:
            for x in (-64, 64):
                course(-38, 24, x, z, 14, high, False)
        z += high
        if row == 3:
            lintel = z
    beam(body, rng, (-84, -28, lintel + 8), (84, -26, lintel + 6), 20, 17)
    stone(body, rng, (-52, -20, lintel + 24), (16, 11, 8), tilt(0.05, 0.05, 0.2))
    corners = [(-50, -44, 2), (50, -44, 2), (50, 24, 3), (-50, 24, 3)]
    body.add("ash", corners, [(0, 1, 2, 3)], rect("ash", 30, 130, 0.5, 59.5), 0.5)
    for _ in range(6):
        a = rng.uniform(0, 6.28)
        box(body, "burnt wood", (*(rng.normal(0, 11, 2) + (0, -8)), 7), (rng.uniform(10, 22), 2.8, 2.6), tilt(0, rng.normal(0, 0.25), a), grain(rng), 0.10, 0.5, rng)
    spun(body, [(9, 3), (17, 12), (18, 22), (14, 30), (16, 32), (13.5, 31), (15, 22), (12, 10), (1, 7)], 14, (26, -62, 0), tilt(0.22, 0.05), "iron", 0, 120, 0, 20, 0.5)
    for _ in range(9):
        s = rng.uniform(4, 11)
        stone(body, rng, (*(rng.normal(0, 1, 2) * (55, 14) + (10, -76)), 0.5 * s), s * np.array((1.1, 0.9, 0.7)), tilt(*rng.normal(0, 0.3, 2), rng.uniform(0, 6)), None, 6 if s > 7 else 4)
    return body


CATALOGUE = {
    "fountain": fountain, "fountain_eye": fountain_eye, "well": well, "stall": stall, "stall_fallen": stall_fallen, "cart": cart, "cart_broken": cart_broken, "bench": bench, "bench_over": bench_over,
    "barrel": barrel, "barrel_lying": barrel_lying, "crate": crate, "crates": crates, "sack": sack, "sacks": sacks, "jar": jar, "jar_broken": jar_broken, "wheel": wheel, "planks": planks,
    "stone_big": stone_big, "fallen_wall": fallen_wall, "fill_rafters": fill_rafters, "fill_slates": fill_slates, "fill_heap": fill_heap, "bed": bed, "hearth": hearth,
    **{name: (lambda row=row: plate(*row)) for name, row in PLATES.items()},
    **{name: (lambda row=row: sunken(*row)) for name, row in SUNKEN.items()},
}
OF_LIVING = ("fountain_eye",)


def piece(name):
    """Corners, faces, tones, places in cm on the set; the fountain's eye also what moves (`void_piece_living.Living.all`)."""
    made = CATALOGUE[name]().all()
    if name in OF_LIVING:
        return made
    # A torn net leaves corners behind that no face wears.
    corners, faces, tone, laid = made
    used, place = np.unique(faces, return_inverse=True)
    return corners[used], place.reshape(faces.shape), tone[used], laid


if __name__ == "__main__":
    for name in CATALOGUE:
        corners, faces, _, laid, *_ = piece(name)
        sets = PANELS
        if name in OF_LIVING:
            import void_piece_living

            sets = void_piece_living.PANELS
        lo, hi, ok = laid.min(1), laid.max(1), False
        for p in sets.values():
            ok = ok | ((lo >= (p.left - 4.01, p.low - 4.01)).all(1) & (hi <= (p.left + p.wide + 4.01, p.low + p.high + 4.01)).all(1))
        print(f"{name}: {2 * len(faces):,} triangles, {corners.min(0).round()} to {corners.max(0).round()}, outside their panel {int((ok == False).sum())}")  # noqa: E712
