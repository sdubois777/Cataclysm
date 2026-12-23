"""What Death's Greataxe skills need: a string of bones, dead grass, coffins, a bell and an arm, as numbers only: no Blender in here.

Everything `death_shapes.py` says about directions, sizes and what a corner knows holds here too, but for these:

    the string of bones    `along` is where its piece hangs on the ring, 0 to 1 once round from +X toward +Y. All corners of one bone have the
                           same number, so that a material can move the bones outward and leave their size alone
    grass                  `along` is the height
    coffins                `along` is the height above the floor, so that they can rise. Their foot lies under the floor
    the arm                the shoulder is at nought and the arm runs along +X. `phase` counts its bones, so that it can fall apart
"""

from __future__ import annotations

import numpy as np
from death_shapes import TAU, _open_grid, hose, long_bone, numbered, placed, sheet, splinter, vertebra
from field import noise, ridges
from skill_shapes import Body, join, step


def facing(corners, u, v, box, way, **known) -> Body:
    """A sheet whose front looks the way that is given. Boards are made of such sheets, so that their edges stay sharp."""
    one = sheet(corners, u, v, box, **known)
    p = one.open
    looks = sum(np.cross(p[f[1]] - p[f[0]], p[f[2]] - p[f[0]]) for f in one.faces)
    return one if looks @ np.asarray(way, float) >= 0 else sheet(corners, u, v, box, flip=True, **known)


# a string of bones ----------------------------------------------------------------------------------------------------------------------

RING = 22.5


def ring_place(turn):
    """The rope's middle line: it sags between the heavy bones and is nowhere quite round."""
    turn = np.asarray(turn, float)
    r = RING + 0.9 * np.sin(2 * turn + 0.8) + 0.5 * np.sin(5 * turn)
    return np.stack((r * np.cos(turn), r * np.sin(turn), 1.3 * np.sin(3 * turn + 1) + 0.6 * np.sin(7 * turn)), -1)


def necklace(seed=1) -> Body:
    """Large old bones on a rope, a ring of 45 cm about nought, lying in the floor's directions. They hang down and lean outward."""
    rng = np.random.default_rng(seed + 3000)
    t = np.linspace(0, 1, 29)
    a = TAU * t
    line = ring_place(a)
    line[-1] = line[0]
    # THE ROPE'S PICTURE runs once there and once back, so that its two ends meet.
    rope = hose(line, np.full(len(t), 1.0), 5, "rope", 0.05 + 0.85 * (1 - np.abs(2 * t - 1)), tips=False)
    rope.along[:] = np.arctan2(rope.open[:, 1], rope.open[:, 0]) / TAU % 1.0
    parts = [numbered(rope, 0, rng)]
    kinds = "bvsbvbsbvsbvb"
    for k, kind in enumerate(kinds):
        share = (k + 0.5 + rng.uniform(-0.2, 0.2)) / len(kinds)
        a = TAU * share
        out, side = np.array((np.cos(a), np.sin(a), 0)), np.array((-np.sin(a), np.cos(a), 0))
        big = 1.22 + 0.20 * np.cos(a) + rng.uniform(-0.14, 0.14)
        if kind == "b":
            one, long = placed(long_bone(1, 6, (-4.0, 1.5, 9, 26, 54, 80, 90, 97, 102.5)), np.diag((0.18, 0.37, 0.37))), 19.0
        elif kind == "s":
            one = splinter(4 + k % 3)
            one, long = placed(one, np.diag((0.8, 1.1, 1.1)), (-one.open[:, 0].min() * 0.8, 0, 0)), 0.0
        else:
            one, long = placed(vertebra(k), np.array(((0, 0, -1.0), (0, 1.0, 0), (1.0, 0, 0))), (2.4, 0, 0)), 0.0
        lean, roll, swing = np.radians((rng.uniform(4, 16), rng.uniform(0, 360) if kind == "b" else rng.uniform(-25, 25), rng.uniform(-13, 13)))
        down = -np.array((0, 0, 1.0)) * np.cos(lean) + out * np.sin(lean)
        down = down * np.cos(swing) + side * np.sin(swing)
        across = np.cross(out, down)
        across /= np.linalg.norm(across)
        face = np.cross(down, across)
        across, face = across * np.cos(roll) + face * np.sin(roll), face * np.cos(roll) - across * np.sin(roll)
        # A LONG BONE hangs by a hole near its joint, the others by their thick end.
        at = ring_place(a) - down * (1.6 if long else 0.4)
        one = placed(one, np.stack((down, across, face), 1) * big, at)
        one.along[:] = share
        parts.append(numbered(one, k + 1, rng))
    return join(parts)


# dead grass -----------------------------------------------------------------------------------------------------------------------------


def grass_stalks(card):
    """The stalks of one of the three pictures, 30 cm wide and 45 high: root, height, lean, bow, how wide, whether it has a head, where it broke."""
    rng = np.random.default_rng(card + 3100)
    many = (13, 11, 14)[card]
    root = (np.arange(many) + 0.5 + rng.uniform(-0.4, 0.4, many)) / many
    return [(9 + 12 * root[k], rng.uniform(17, 43.5), rng.uniform(-2.0, 2.0) + 9 * (root[k] - 0.5), rng.uniform(-3.5, 3.5), rng.uniform(0.26, 0.52), rng.random() < 0.35,
             rng.uniform(0.45, 0.8) if rng.random() < 0.3 else 2.0, rng.choice((-1, 1))) for k in range(many)]


def grass_cover(u, v):
    """Where there is grass: above nought on a stalk. And how near the middle of the stalk, 0 to 1."""
    u, v = np.asarray(u, float), np.asarray(v, float)
    cover, middle = np.full(u.shape, -9.0), np.zeros(u.shape)
    for card in range(3):
        x, z = (u * 3 - card) * 30, v * 45
        here = (x >= 0.4) & (x <= 29.6)
        for root, high, lean, bow, wide, head, broken, way in grass_stalks(card):
            t = np.clip(z / high, 0, 1)
            line = root + lean * t + bow * t * t + way * 9.0 * np.clip(t - broken, 0, 1)
            slope = (lean + 2 * bow * t + way * 9.0 * (t > broken)) / high
            half = wide * (1.15 - 0.9 * t)
            if head:
                half = half + 0.55 * np.exp(-(((t - 0.86) / 0.085) ** 2)) * (0.75 + 0.25 * np.sin(z * 5.0))
            far = np.abs(x - line) / np.sqrt(1 + slope**2)
            one = np.where(here & (z <= high), half - far, -9.0)
            middle = np.where(one > cover, np.clip(1 - far / half, 0, 1), middle)
            cover = np.maximum(cover, one)
    return cover, middle


def grass(seed: int) -> Body:
    """A tuft of dead grass to the knee: six bent sheets, two of each picture, 24 triangles."""
    rng = np.random.default_rng(seed + 3200)
    parts = []
    for k in range(6):
        turn = TAU * (k + rng.uniform(-0.3, 0.3)) / 6
        out, side = np.array((np.cos(turn), np.sin(turn), 0)), np.array((-np.sin(turn), np.cos(turn), 0))
        high, wide = rng.uniform(30, 47), rng.uniform(22, 31)
        t = np.array((0.0, 0.5, 1.0))
        middle = (rng.uniform(0.5, 4.5) + rng.uniform(5, 15) * t**1.8)[:, None] * out + (high * t * (1 - 0.06 * t))[:, None] * (0, 0, 1.0) + (rng.uniform(-3, 3) * t)[:, None] * side
        corners = middle[:, None] + (np.array((-0.5, 0.5))[None] * (wide * (0.9 + 0.2 * t))[:, None])[..., None] * side
        across = np.array((0.02, 0.98)) if rng.random() < 0.5 else np.array((0.98, 0.02))
        # THE PICTURE LIES ON ITS SIDE in none of them: its lower edge is the root.
        parts.append(numbered(facing(corners, (k % 3 + across[None]) / 3, t[:, None], "grass", out, along=t), k, rng))
    return join(parts)


# coffins --------------------------------------------------------------------------------------------------------------------------------


def plank(left, right, away, thick, rng, ends=(None, None), columns=4, number=0, u=None, box="wood", warp=0.35) -> Body:
    """A board between two lines of points, its front looking `away`. An end may be torn: how far each column of it reaches past the line.

    `u` says where in the picture each row lies; a board of more than a metre needs it, for the picture is only a metre long.
    """
    left, right = np.asarray(left, float), np.asarray(right, float)
    away = np.asarray(away, float) / np.linalg.norm(away)
    share = np.linspace(0, 1, columns)
    front = left[:, None] + (right - left)[:, None] * share[None, :, None]
    for row, near, reach in ((0, 1, ends[0]), (-1, -2, ends[1])):
        if reach is not None:
            way = front[row] - front[near]
            front[row] += way / np.linalg.norm(way, axis=1, keepdims=True) * np.asarray(reach, float)[:, None]
    # OLD WOOD WARPS: a little across and a little along.
    front = front + away * warp * (np.sin(share * TAU * 0.5 + rng.uniform(0, 6))[None, :, None] + np.sin(np.linspace(0, 3, len(front)) + rng.uniform(0, 6))[:, None, None])
    back = front - away * thick
    far = np.r_[0, np.cumsum(np.linalg.norm(np.diff((left + right) / 2, axis=0), axis=1))] / 100
    first = rng.uniform(0, max(0.02, 0.96 - far[-1]))
    u = np.clip(first + far, 0, 1) if u is None else np.asarray(u, float)
    wide = np.linalg.norm(right - left, axis=1).max() / 50
    low = rng.uniform(0, max(0.01, 1 - wide))
    v = low + min(wide, 1 - low) * share
    way = front[-1].mean(0) - front[0].mean(0)
    side = (right - left).mean(0)
    parts = [facing(front, u[:, None], v[None], box, away), facing(back, u[:, None], 1 - v[None], box, -away)]
    for k, sign in ((0, -1), (-1, 1)):
        parts.append(facing(np.stack((front[:, k], back[:, k]), 1), u[:, None], np.array((v[k], np.clip(v[k] + 0.05 * (1 if v[k] < 0.5 else -1), 0, 1)))[None], box, sign * side))
        parts.append(facing(np.stack((front[k], back[k]), 1), np.array((u[k], np.clip(u[k] + 0.03 * (1 if u[k] < 0.5 else -1), 0, 1)))[None], v[:, None], box, sign * way))
    return numbered(join(parts), number, rng)


def torn(rng, columns=4, deep=9.0):
    """How far a broken end reaches in each column: no two alike."""
    return rng.permutation(np.linspace(-deep, deep, columns)) + rng.uniform(-1.5, 1.5, columns)


DEEP, UNDER = 17.0, -14.0


def coffin_wide(s, top):
    """Half the width of a coffin, by how far above the floor: widest at the shoulders."""
    shoulder = top * 0.56
    return np.where(s < shoulder, 21 + 11 * (np.asarray(s, float) - UNDER) / (shoulder - UNDER), 32 - 15 * (np.asarray(s, float) - shoulder) / (top - shoulder))


def coffin(kind: int) -> Body:
    """A coffin that sticks half out of the floor: 1 whole, 2 with its lid broken away, 3 only its end. It leans back, and its lid looks to +X."""
    rng = np.random.default_rng(kind + 3300)
    top = (99.0, 88.0, 38.0)[kind - 1]
    lean, tilt = ((-17, 5), (-26, -9), (-38, 13))[kind - 1]
    s = np.array((UNDER, top * 0.2, top * 0.56, top))
    if kind == 3:
        s = np.array((UNDER, 12.0, top))
    wide = coffin_wide(s, top if kind < 3 else 80.0)
    at = lambda depth, side, height: np.stack(np.broadcast_arrays(depth, side, height), -1).astype(float)  # noqa: E731
    parts = []

    def add(*args, **more):
        parts.append(plank(*args, rng=rng, number=len(parts), **more))

    # THE BACK of two boards, the sides, and the board that closes the end.
    split = rng.uniform(-4, 4)
    add(at(-DEEP, -wide, s), at(-DEEP, split - 0.4, s), (-1, 0, 0), 2.2)
    add(at(-DEEP, split + 0.4, s), at(-DEEP, wide, s), (-1, 0, 0), 2.2)
    for sign in (-1, 1):
        add(at(-DEEP, sign * wide, s), at(DEEP, sign * wide, s + (0 if kind == 1 else rng.uniform(-1, 1))), (0, sign, 0), 2.2, columns=3)
    end = wide[-1] + 1.4
    add(at(-DEEP - 0.6, np.array((-end, end)), top + 1.2), at(DEEP + 0.6, np.array((-end, end)), top + 1.2), (0, 0, 1), 2.4, columns=3)
    # THE LID of three boards: whole and slipped to one side, or what is left of it.
    slip, open_ = ((2.6, 0.0), (0.0, 0.0), (-1.2, 0.0))[kind - 1]
    edge = np.array((-1.0, -0.36, 0.30, 1.0))
    for k in range(3):
        left, right = edge[k] * (wide + 1.6) + 0.35 + slip, edge[k + 1] * (wide + 1.6) - 0.35 + slip
        high, ends = s.copy(), (None, None)
        depth = DEEP + 2.4 + np.linspace(0, 1.5, len(s)) * (kind == 1)
        if kind == 2:
            high = np.array((UNDER, 6.0, (44.0, 27.0, 61.0)[k]))
            ends = (None, torn(rng))
            left, right, depth = left[:3], right[:3], depth[:3]
        elif k == 1:
            high[-1] -= 2.5
        add(at(depth, left, high), at(depth, right, high), (1, 0, 0), 2.2, ends=ends)
    if kind == 1:
        for height in (26.0, 74.0):
            w = float(coffin_wide(height, top)) - 1.0
            ends = np.array((-w, 0.0, w)) + slip
            up = height + rng.uniform(-1.2, 1.2, 3)
            add(at(DEEP + 5.0, ends, up - 3.6), at(DEEP + 5.0, ends, up + 3.6), (1, 0, 0), 1.8, columns=3)
    made = join(parts)
    a, b = np.radians((lean, tilt))
    back = np.array(((np.cos(a), 0, np.sin(a)), (0, 1, 0), (-np.sin(a), 0, np.cos(a)))) @ np.array(((1, 0, 0), (0, np.cos(b), -np.sin(b)), (0, np.sin(b), np.cos(b))))
    made = placed(made, back)
    made.along[:] = np.clip(made.open[:, 2] / made.open[:, 2].max(), 0, 1)
    return made


def lid(kind: int) -> Body:
    """A broken piece of a lid lying on the floor, its middle at nought: 1 the head's end with a cross bar, 2 a smaller piece of two boards."""
    rng = np.random.default_rng(kind + 3400)
    x = (np.array((-46.0, -8.0, 26.0)), np.array((-30.0, 0.0, 22.0)))[kind - 1]
    wide = (np.array((17.0, 33.0, 28.0)), np.array((20.0, 21.0, 21.0)))[kind - 1]
    edge = (np.array((-1.0, -0.34, 0.38, 1.0)), np.array((-1.0, 0.05, 1.0)))[kind - 1]
    at = lambda along, side, height: np.stack(np.broadcast_arrays(along, side, height), -1).astype(float)  # noqa: E731
    parts = []
    for k in range(len(edge) - 1):
        # EACH BOARD lies a little otherwise than its neighbour, for the bar no longer holds them well.
        rise = 3.2 + 0.9 * k * (kind == 1) + rng.uniform(0, 1.6) * np.array((0, 0.5, 1.0))
        far = np.array((0.0, 0.0, rng.uniform(-9, 14)))
        ends = (None if kind == 1 else torn(rng, deep=6), torn(rng))
        parts.append(plank(at(x + far, edge[k] * wide + 0.4, rise), at(x + far, edge[k + 1] * wide - 0.4, rise + rng.uniform(-0.6, 0.8)), (0, 0, 1), 2.2, rng, ends, number=k))
    if kind == 1:
        w = np.array((-29.0, 0.0, 27.0))
        parts.append(plank(at(-11.5, w, 7.0), at(-4.0, w + 1.5, 7.2), (0, 0, 1), 1.9, rng, (None, torn(rng, 3, 3)), columns=3, number=3))
    made = join(parts)
    made.along[:] = np.clip((made.open[:, 0] - made.open[:, 0].min()) / np.ptp(made.open[:, 0]), 0, 1)
    return made


# a bell ---------------------------------------------------------------------------------------------------------------------------------


def bell(seed=1, sides=14) -> Body:
    """A rusted bell for a neck, 20 cm, hanging from nought. Its rim is bent and a piece has broken out of it."""
    rng = np.random.default_rng(seed + 3500)
    a = TAU * np.arange(sides) / sides
    outer = np.array(((-4.0, 0.6), (-4.4, 3.4), (-6.0, 4.9), (-9.0, 5.35), (-12.5, 6.0), (-16.0, 7.0), (-18.6, 8.7), (-19.6, 9.0)))
    inner = np.array(((-19.4, 8.0), (-16.0, 6.1), (-12.0, 5.2), (-8.5, 4.4), (-6.4, 3.4), (-6.0, 0.5)))
    bent = 1 + 0.07 * np.cos(2 * a + 0.6) + 0.03 * np.cos(3 * a + 2)
    broken = np.exp(-((((a - 1.9 + np.pi) % TAU - np.pi) / 0.42) ** 2))
    round_ = np.abs(2 * np.linspace(0, 1, sides + 1) - 1) * 0.9 + 0.05
    rows = np.concatenate((outer, inner))
    low = step(-rows[:, 0], 9, 19)[:, None]
    r = rows[:, 1:] * (1 + (bent - 1)[None] * low) * (1 - 0.05 * broken[None] * low)
    z = rows[:, :1] + 3.9 * broken[None] * low**2
    corners = np.stack((r * np.cos(a)[None], r * np.sin(a)[None], z), -1)
    # The iron's picture is 8 cm high: it runs down the bell there and back, and is not stretched.
    far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(rows, axis=0), axis=1))]
    down = np.clip(np.abs((far / 8.2 + 1) % 2 - 1), 0.02, 0.98)[:, None]
    skin = sheet(corners, round_[None], down, "iron", True, ((0, 0, -4.0), (0, 0, -6.0)))
    p = skin.open
    if sum(np.dot(p[f[0]], np.cross(p[f[k]], p[f[k + 1]])) for f in skin.faces for k in range(1, len(f) - 1)) < 0:
        skin = sheet(corners, round_[None], down, "iron", True, ((0, 0, -4.0), (0, 0, -6.0)), flip=True)
    t = np.radians((-35, 0, 40, 90, 140, 180, 215))
    handle = hose(np.stack((3.0 * np.cos(t), 0 * t, 2.7 * np.sin(t) - 2.9), 1), np.full(7, 0.75), 5, "iron", np.linspace(0.1, 0.32, 7))
    tongue = hose(np.array(((0.4, 0, -5.8), (0.9, 0.3, -12.0), (1.4, 0.4, -15.5), (1.6, 0.5, -17.8), (1.8, 0.5, -19.6))), np.array((0.5, 0.5, 1.2, 1.9, 0.9)), 5, "iron", np.linspace(0.4, 0.75, 5))
    made = join([numbered(one, k, rng) for k, one in enumerate((skin, handle, tongue))])
    made.along[:] = np.clip(-made.open[:, 2] / 20, 0, 1)
    return made


# an arm ---------------------------------------------------------------------------------------------------------------------------------

ELBOW, WRIST = np.array((52.0, 1.5, 9.0)), np.array((99.0, 0.0, 0.0))
#: The grip of the weapon in the fist: a point on its middle line, the way it runs, and how thick it may be.
GRIP, GRIP_WAY, GRIP_THICK = np.array((109.5, 0.0, -4.4)), np.array((0.0, 1.0, 0.0)), 2.0


def between(one: Body, start, end, thick, up=(0, 0, 1.0)) -> Body:
    """A thing that lies from 0 to 100 along X, set between two points."""
    way = np.asarray(end, float) - start
    long = np.linalg.norm(way)
    way = way / long
    up = np.asarray(up, float) - np.dot(up, way) * way
    up /= np.linalg.norm(up)
    return placed(one, np.stack((way * long / 100, np.cross(up, way) * thick, up * thick), 1), start)


def arm(seed=1) -> Body:
    """The bones of an arm, 1.2 m from the shoulder to the fist, a grip held in it. It bends a little at the elbow."""
    rng = np.random.default_rng(seed + 3600)
    few = (-4.0, 1.5, 9, 26, 54, 80, 90, 97, 102.5)
    # THE BALL of the upper bone is its shoulder; the two lower ones lie beside each other and cross.
    parts = [between(long_bone(0, 8, (-4.2, -1, 4, 10, 24, 46, 70, 86, 93, 99, 103)), ELBOW + (1.5, 0, -0.5), (2.5, 0, 0), 0.66, (0, 0.3, 1))]
    parts.append(between(long_bone(1, 7, few), ELBOW + (-1.0, 2.0, 0.8), WRIST + (-0.5, 2.6, -0.6), 0.44))
    parts.append(between(long_bone(2, 7, few), ELBOW + (2.0, -2.4, -1.6), WRIST + (0, -2.3, 0.3), 0.42, (0, -1, 0.4)))
    palm = np.array(((-2.2, 0, 0), (-0.6, 0, 0), (2.2, 0, 0.2), (4.2, 0, 0.3))) + WRIST
    parts.append(hose(palm, np.array((1.8, 3.9, 4.1, 2.6)), 8, "shaft", np.array((0.0, 0.03, 0.07, 0.10)), 0.55))
    for k, side in enumerate((-4.5, -1.6, 1.4, 4.2)):
        reach = GRIP_THICK + 1.35 - 0.12 * (k == 3)
        turn = np.radians(np.array((88, 52, 14, -24, -62, -100, -140, -178)) + rng.uniform(-6, 6))
        curl = np.stack((np.cos(turn), 0 * turn, np.sin(turn)), 1) * reach * np.array((1.35, 1.25, 1.12, 1.18, 1.05, 1.08, 1.0, 0.95))[:, None] + GRIP + (0, side, 0)
        line = np.vstack((WRIST + (2.2, 0.45 * side, 0.3), WRIST + (5.0, 0.72 * side, 0.9), curl))
        line[2:, 1] += np.linspace(0, -0.10 * side, 8)
        thick = np.array((1.15, 0.72, 1.35, 0.82, 0.76, 1.12, 0.66, 0.92, 0.72, 0.42)) * (0.88 if k in (0, 3) else 1.0)
        parts.append(hose(line, thick, 5, "shaft", 0.30 + 0.17 * np.linspace(0, 1, 10) + 0.05 * k))
    thumb = np.array(((1.6, 3.4, -0.6), (4.6, 5.6, -2.0), (7.4, 6.0, -5.4), (9.6, 4.6, -8.0), (11.6, 2.4, -9.0), (13.6, 0.6, -8.4))) + WRIST
    parts.append(hose(thumb, np.array((1.25, 0.85, 1.35, 0.85, 1.05, 0.5)), 5, "shaft", 0.55 + 0.12 * np.linspace(0, 1, 6)))
    made = join([numbered(one, k, rng) for k, one in enumerate(parts)])
    made.along[:] = np.clip(made.open[:, 0] / 116, 0, 1)
    return made


# what is photographed -------------------------------------------------------------------------------------------------------------------


def fine_planks(across=900, down=1800):
    """Coffin wood, a metre long and half as wide: grey grain, long cracks, holes of worms, earth in all of it."""
    u, v = (k.ravel() for k in np.meshgrid(np.linspace(0, 1, down), np.linspace(0, 1, across), indexing="ij"))
    at = np.stack((u * 100, v * 50, 0 * u), -1)
    wavy = at + np.stack((0 * u, 1.6 * noise(at * (0.35, 1, 1), 12, 301) + 0.5 * noise(at * (0.3, 1, 1), 4, 302), 0 * u), -1)
    grain = ridges(wavy * (0.045, 1, 1), 1.1, 303, 3)
    rings = 0.5 + 0.5 * np.sin(wavy[:, 1] * 2.6 + 3 * noise(at * (0.08, 1, 1), 9, 304))
    crack = step(ridges(wavy * (0.04, 1, 1), 4.5, 305, 2), 0.90, 0.985) * step(noise(at * (0.5, 1, 1), 14, 306), -0.10, 0.25)
    worm = step(noise(at, 0.55, 307), 0.62, 0.78) * step(noise(at, 13, 308), 0.05, 0.4)
    earth = step(noise(at, 17, 309) + 0.45 * noise(at, 4, 310) + 0.2 * noise(at, 1.2, 311), 0.0, 0.55)
    corners = at + np.stack((0 * u - 50, 0 * u - 25, 0.34 * (grain - 0.6) + 0.12 * rings - 0.75 * crack - 0.4 * worm + 0.10 * earth), -1)
    return corners, _open_grid(down, across), {"open": np.clip(1 - 1.5 * np.clip(0.5 - grain, 0, 1) - crack - worm, 0, 1), "rim": np.clip(step(grain, 0.64, 0.9) * (0.5 + 0.5 * rings), 0, 1), "wet": earth}


def planks_skin() -> Body:
    x, y = np.linspace(-50, 50, 9), np.linspace(-25, 25, 5)
    corners = np.stack(np.broadcast_arrays(x[:, None], y[None], 0.0), -1)
    return facing(corners, (x[:, None] + 50) / 100, (y[None] + 25) / 50, "wood", (0, 0, 1))


def fine_grass(across=2000, down=1000):
    """The three pictures of dead grass side by side, lying on their backs: 90 cm along X, 45 high along Y."""
    u, v = (k.ravel() for k in np.meshgrid(np.linspace(0, 1, across), np.linspace(0, 1, down), indexing="ij"))
    cover, middle = grass_cover(u, v)
    at = np.stack((u * 90, v * 45, 0 * u), -1)
    fibre = noise(at * (1, 0.06, 1), 0.16, 321)
    corners = at + np.stack((0 * u - 45, 0 * u - 22.5, 0.22 * np.sqrt(middle) + 0.03 * fibre), -1)
    earth = np.clip(1 - v / 0.16, 0, 1) + 0.6 * step(noise(at, 7, 322), 0.1, 0.5)
    return corners, _open_grid(across, down), {"open": np.clip(0.45 + 0.75 * middle, 0, 1), "rim": step(fibre, 0.0, 0.6), "wet": np.clip(earth, 0, 1), "edge": np.clip(0.5 + 6.0 * cover, 0, 1)}


def grass_skin() -> Body:
    x, y = np.linspace(-45, 45, 10), np.linspace(-22.5, 22.5, 5)
    corners = np.stack(np.broadcast_arrays(x[:, None], y[None], 0.0), -1)
    return facing(corners, (x[:, None] + 45) / 90, (y[None] + 22.5) / 45, "grass", (0, 0, 1))


#: Every model for the Greataxe, and how many triangles it may have.
MODELS = {
    "bone_necklace": (necklace, 1600),
    **{f"grass_{k}": (lambda k=k: grass(k), 24) for k in (1, 2, 3)},
    "coffin_whole": (lambda: coffin(1), 4000),
    "coffin_open": (lambda: coffin(2), 4000),
    "coffin_end": (lambda: coffin(3), 4000),
    "coffin_lid_1": (lambda: lid(1), 600),
    "coffin_lid_2": (lambda: lid(2), 600),
    "husk_bell": (bell, 600),
    "bony_arm": (arm, 4000),
}
