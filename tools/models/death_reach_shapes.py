"""Four things for Death's Staff and Sword, with one set of pictures: two dried arms of the dead, the torn burial cloth a wraith is, a row of icicles for a blade.

    blender --background --factory-startup --python death_reach_shapes.py -- <folder>

writes `death_reach_colour.png`, `death_reach_normal.png` (Unreal's way round) and `death_reach_orm.png`. Lengths are centimetres, z is up, the front is +x.
What a corner knows is the same as in `death_arms_shapes.py`: red and the second picture place say how far it lies from the thing's fixed end.
NOTHING HERE IS METAL: the third picture's blue is its cover, 1 where there is cloth, 0 where it has a hole, and between .55 and 1 where ice lets the light through.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import burial_cloth  # noqa: E402
import dead_arms  # noqa: E402
from death_arms_shapes import Arms  # noqa: E402
from field import noise, ridges, spline  # noqa: E402
from grave_parts import NOWHERE  # noqa: E402
from war_parts import unit  # noqa: E402

SIZE = 2048
#: No iron here, so `object_models.py` rounds no edge.
STRIPS: dict = {}
#: Where each thing has its place on the pictures: left, low, right, high.
ON = {"arms": (0.0, 0.0, 0.5, 0.5), "ice": (0.5, 0.0, 0.75, 0.25), "sleeves": (0.5, 0.25, 1.0, 0.5), "cloth": (0.0, 0.5, 1.0, 1.0)}
#: So many triangles at most.
MOST = {"dead_arm": 900, "dead_arm_shut": 900, "wraith": 3000, "icicles": 600}
#: So thick is the cloth, and so long are its pictures: round it and down it, in centimetres.
THICK, ROUND, DOWN = 0.7, 150.0, 170.0


class Reach(Arms):
    strips = STRIPS

    def __init__(self, seed):
        super().__init__(seed)
        self.looks = []

    def put(self, corners, looks, faces, places, shade, wear=None):
        self.add(corners, [tuple(int(k) for k in f) for f in faces], places, shade=np.clip(shade, 0, 1), wear=wear)
        self.looks.append(np.asarray(looks, float))


def on(name, places):
    left, low, right, high = ON[name]
    return np.asarray(places, float) * (right - left, high - low) + (left, low)


# the arms ---------------------------------------------------------------------------------------------------------------------


def arm(name, pose):
    def made():
        corners, faces, uv, away = dead_arms.light()[pose]
        p = Reach(1100)
        # ITS FOOT IS DARK where it comes out of the earth.
        floor = dead_arms.EARTH[pose] * dead_arms.LARGER
        p.put(corners, away, faces, on("arms", uv), np.interp(corners[:, 2] - floor, (-2, 9), (0.25, 0.95)))
        joints = dead_arms.POSES[pose]()[1]
        line = np.array([joints["shoulder"], joints["elbow"], joints["wrist"], *joints["middle"]]) * dead_arms.LARGER
        # THE OPEN ARM is shown in the floor, the closed one where its leg would be.
        return {name: (p.fixed(lambda c: along(line, c, dead_arms.END[pose] * dead_arms.LARGER)), (0, 0, 0 if pose == "spread" else -floor), NOWHERE)}

    return made


def along(line, points, low):
    """How far along a line from its lower end (at the height `low`) to its last point the nearest place of it lies, 0 to 1."""
    many = np.vstack([a + (b - a) * np.linspace(0, 1, 40)[:, None] for a, b in zip(line, line[1:], strict=False)])
    many = np.vstack((many[0] + (many[0] - many[39]), many))
    many = many[many[:, 2] > low]
    gone = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(many, axis=0), axis=1))))
    near = np.array([np.linalg.norm(many - q, axis=1).argmin() for q in points])
    return np.where(points[:, 2] < low + 0.3, 0, gone[near] / gone[-1])


# the cloth --------------------------------------------------------------------------------------------------------------------

#: How far down (0 at the collar's edge, 1 at the hem), how high that is, how far to the front, how deep and how wide it hangs there. Its wearer would be bent forward.
BODY = np.array(((0.00, 170, 5, 14.5, 18), (0.05, 163, 4.5, 11.5, 14), (0.10, 155, 3.5, 11.5, 17.5), (0.15, 147.5, 0, 14.5, 27.5), (0.21, 136, -3, 17, 30.5), (0.35, 117, -5, 17, 24.5), (0.50, 94, -7, 16.5, 23),
                 (0.70, 62, -11, 21, 31), (1.00, 17, -21, 27, 43), (1.25, -9, -31, 29, 49)))
#: An empty sleeve: where its middle runs, and how wide it is there. The left one; the right one is held further forward.
SLEEVES = ((((0, 11, 137), (2, 26, 129), (9, 34.5, 112), (21, 35, 94), (33, 32, 77)), (8.0, 9.6, 8.2, 8.4, 11.0)),
           (((0, -11, 137), (4, -26, 130), (15, -34, 116), (32, -32, 105), (50, -27, 93)), (8.0, 9.6, 8.2, 8.4, 10.5)))
#: Two pieces that were torn from its shoulders and hang loose: at which angle (0 is the front), how far down they start, how long and how wide they are.
STRIPS_AT = ((2.45, 0.17, 66, 15), (4.35, 0.18, 44, 9))
#: Above this height the garment hangs from its shoulders and does not move.
SHOULDERS = 145.0


def shell(p, grid, places, far, kept, looks=None):
    """A sheet given as rows of places round a body, closed to a ring: an outer skin, an inner one, and a rim wherever it ends or is torn."""
    rows, around = grid.shape[:2]
    before, after = np.roll(grid, 1, 1), np.roll(grid, -1, 1)
    middle = grid.mean(1, keepdims=True)
    if looks is None:
        looks = np.cross(after - before, np.gradient(grid, axis=0))
        looks = unit_rows(looks * np.sign(np.sum(looks * (grid - middle))))
    inner = grid - looks * THICK
    index = np.arange(rows * around).reshape(rows, around)
    quads, spots, edges = [], [], {}
    # ROUND TO THE LEFT or to the right: the outer skin has to look outward.
    a = np.cross(after[0, 0] - grid[0, 0], grid[1, 0] - grid[0, 0]) @ looks[0, 0]
    for i in range(rows - 1):
        for j in range(around):
            if not kept[i, j]:
                continue
            k = (j + 1) % around
            quad = [index[i, j], index[i, k], index[i + 1, k], index[i + 1, j]]
            spot = [places[i, j], places[i, j + 1], places[i + 1, j + 1], places[i + 1, j]]
            if a < 0:
                quad, spot = quad[::-1], spot[::-1]
            quads.append(quad)
            spots.append(np.array(spot))
            for n in range(4):
                edges[quad[n], quad[(n + 1) % 4]] = (spot[n], spot[(n + 1) % 4])
    flat, normal, under = grid.reshape(-1, 3), looks.reshape(-1, 3), inner.reshape(-1, 3)
    used = np.unique(quads)
    new = np.full(len(flat), -1)
    new[used] = np.arange(len(used))
    fold = (np.sum((flat - np.repeat(middle, around, 1).reshape(-1, 3)) * normal, 1))
    fold = (fold - fold.reshape(rows, around).mean(1).repeat(around)) / 4
    # BOTH SIDES are split along the same diagonal, the shorter one: otherwise the inner skin comes through the outer one in every fold.
    faces, places = [], []
    for quad, spot in zip(quads, spots, strict=True):
        q = flat[quad]
        for tri in ((0, 1, 2), (0, 2, 3)) if np.linalg.norm(q[0] - q[2]) <= np.linalg.norm(q[1] - q[3]) else ((0, 1, 3), (1, 2, 3)):
            faces.append(new[[quad[n] for n in tri]])
            places.append(spot[list(tri)])
    faces = np.array(faces)
    p.put(flat[used], normal[used], faces, places, 0.62 + 0.22 * np.clip(fold[used], -1.5, 1.2))
    p.put(under[used], -normal[used], faces[:, ::-1], [s[::-1] for s in places], np.full(len(used), 0.16))
    rim = [(e, spot) for e, spot in edges.items() if e[::-1] not in edges]
    corners, light, faces, spots = [], [], [], []
    for n, ((i, j), (s, t)) in enumerate(rim):
        corners += [flat[j], flat[i], under[i], under[j]]
        light += [unit(np.cross(flat[i] - flat[j], under[i] - flat[i]))] * 4
        faces.append((4 * n, 4 * n + 1, 4 * n + 2, 4 * n + 3))
        # INTO THE CLOTH: beyond the picture's upper edge lies another thing's picture.
        inward = np.array((0, -0.004 if s[1] > 0.95 else 0.004))
        spots.append(np.array((t, s, s + inward, t + inward)))
    p.put(np.array(corners), np.array(light), faces, spots, np.full(len(corners), 0.30), wear=[0.1] * len(faces))
    p.far += [far.ravel()[used]] * 2 + [np.array([far.ravel()[k] for (i, j), _ in rim for k in (j, i, i, j)])]


def unit_rows(a):
    return a / np.maximum(np.linalg.norm(a, axis=-1, keepdims=True), 1e-9)


def ragged(a, seed, deep, points):
    """How far down each column of a cloth reaches: long tongues, short rags and here and there a deep tear."""
    ring = np.column_stack((np.cos(a), np.sin(a), 0 * a))
    out = 1 + deep * noise(ring * 3.1, 1.0, seed) + 0.55 * deep * noise(ring * 9.0, 1.0, seed + 1)
    # EVERY SECOND OR THIRD column ends in a point.
    luck = np.random.default_rng(seed).uniform(0, 1, len(a))
    return np.clip(out + points * np.where(luck > 0.55, 0.16, -0.10), 0.45, 1.25)


#: Which columns of the hanging cloth's net the game's model takes, both sides of each tear among them, and which of its rows.
COLUMNS = np.unique(np.concatenate([np.round(np.linspace(cut + 1, end, many)).astype(int) % burial_cloth.AROUND for cut, end, many in ((11, 43, 13), (43, 70, 11), (70, 111, 16))]))
ROWS = (6, 12, 18, 23, 28, 34, 40, 47)
#: Where the hanging cloth begins: so far down the garment, and so high on its picture.
HANGS = 0.21
BEGINS = 1 - HANGS / 1.25


def ribbon(p, line, side, looks, wide, box, far):
    """A loose strip along a line: two sides and its edges, narrower toward a torn end. `box` is its place on the cloth's picture."""
    count = len(line)
    half = np.interp(np.linspace(0, 1, count), (0, 0.15, 0.6, 1), (0.6, 1, 0.85, 0.30))[:, None] * wide / 2 * side
    left, right, back = line - half, line + half, -looks * THICK
    down = np.linspace(box[3], box[1], count)
    ends = ((left, right, looks, box[0], box[2], 0.70), (right + back, left + back, -looks, box[2], box[0], 0.25), (right, right + back, side, box[2] - 0.004, box[2], 0.55), (left + back, left, -side, box[0], box[0] + 0.004, 0.55))
    for a, b, look, u, w, shade in ends:
        corners = np.vstack((a, b))
        faces = [(k, k + count, k + count + 1, k + 1) for k in range(count - 1)]
        q = corners[list(faces[0])]
        turned = np.cross(q[1] - q[0], q[2] - q[0]) @ look[0] < 0
        places = [np.array(((u, down[k]), (w, down[k]), (w, down[k + 1]), (u, down[k + 1]))) for k in range(count - 1)]
        if turned:
            faces, places = [f[::-1] for f in faces], [q[::-1] for q in places]
        p.put(corners, np.vstack((look, look)), faces, places, np.full(2 * count, shade))
        p.far.append(np.tile(far, 2))


def cloth():
    """A burial cloth on a bent wearer who is not there: an empty collar in place of a head, two empty sleeves held forward, the hem in rags, strips that hang loose."""
    p = Reach(1110)
    p.far = []
    around = burial_cloth.AROUND
    a = burial_cloth.angles()
    share = np.linspace(0, HANGS, 5)
    high, front, thick, wide = (np.interp(share, BODY[:, 0], BODY[:, k])[:, None] for k in range(1, 5))
    ring = np.stack(np.broadcast_arrays(np.cos(a)[None] * 22, np.sin(a)[None] * 22, high * 0.35), -1)
    # OVER THE SHOULDERS it lies in shallow folds.
    folds = 0.09 * (0.75 * np.sin(5 * a[None] + 2.4 * share[:, None] + 0.6) + 0.45 * np.sin(8 * a[None] + 2.0) + 0.6 * noise(ring, 14, 42)) * np.clip(share * 9, 0.3, 1)[:, None]
    top = np.stack((front + np.cos(a) * thick * (1 + folds), np.sin(a) * wide * (1 + folds / 2), high + 0 * folds), -1)
    # THE COLLAR stands up behind, where a bent neck would be, and lies open in front down to the breast: there it falls apart to both sides and one sees into it.
    opens = np.exp(-(np.angle(np.exp(1j * a)) / 0.62) ** 2)
    collar = np.clip(1 - share / HANGS, 0, 1)[:, None]
    top[..., 2] -= 31.0 * opens * collar ** 0.8 + 3.0 * collar * (0.5 + 0.5 * np.cos(a))
    top[..., 0] += 5.0 * opens * collar * (1 - collar) * 4 - 7.0 * (0.5 - 0.5 * np.cos(a)) * collar * (1 - collar) * 2
    # BELOW THEM it hangs by its own weight.
    grid = np.concatenate((top, burial_cloth.hung(tuple(map(tuple, top[-1].round(4))))[1:]))
    rows = np.concatenate((np.arange(5), 4 + np.array(ROWS)))
    low, highest = grid[rows][:, COLUMNS][..., 2].min(), grid[..., 2].max()
    # FROM NOUGHT to 170; above the shoulders nothing is stretched.
    grid[..., 2] = np.where(grid[..., 2] < SHOULDERS, (grid[..., 2] - low) / (SHOULDERS - low) * SHOULDERS, SHOULDERS + (grid[..., 2] - SHOULDERS) / (highest - SHOULDERS) * (170 - SHOULDERS))
    # ITS HEM is a metre wide.
    grid[..., 1] *= np.interp(grid[..., 2], (0, 130), (0.86, 1))
    # THE LIGHT is the whole net's, so that the folds stay round on the lighter model; at a tear a corner knows only its own side.
    left, right = np.roll(grid, 1, 1), np.roll(grid, -1, 1)
    for column, begins in burial_cloth.TEARS:
        torn = 4 + int(np.ceil(begins * (burial_cloth.ROWS - 1)))
        right[torn:, column], left[torn:, column + 1] = grid[torn:, column], grid[torn:, column + 1]
    looks = unit_rows(np.cross(right - left, np.gradient(grid, axis=0)))
    looks *= np.sign(np.sum(looks * (grid - grid.mean(1, keepdims=True))))
    down = np.concatenate((np.repeat((1 - share / 1.25)[:, None], around, 1), BEGINS - np.linspace(0, 1, burial_cloth.ROWS)[1:, None] * burial_cloth.hem(a)[None] * burial_cloth.LONG / DOWN))
    down = np.minimum(down, 0.997)
    kept = np.array([[i < 4 or not burial_cloth.cut(rows[i + 1] - 4, left) for left in COLUMNS] for i in range(len(rows) - 1)])
    few, spot = grid[rows][:, COLUMNS], np.append(COLUMNS, COLUMNS[0] + around) / around
    places = np.stack((np.broadcast_to(spot, (len(rows), len(spot))), down[rows][:, np.append(COLUMNS, COLUMNS[0])]), -1)
    far = np.clip((SHOULDERS - few[..., 2]) / SHOULDERS, 0, 1)
    shell(p, few, on("cloth", places), far, kept, looks[rows][:, COLUMNS])
    for side, (middle, wide_) in enumerate(SLEEVES):
        count, long = 12, 8
        b = np.arange(count) / count * 2 * np.pi
        ends = ragged(b, 51 + side, 0.07, 0.0)
        way = spline(middle, 40)
        s = np.linspace(0, 1, long)[:, None] * np.clip(ends, 0.55, 1.12)[None] / 1.12
        spot = np.stack([np.interp(s, np.linspace(0, 1, 40), way[:, k]) for k in range(3)], -1)
        ahead = unit_rows(np.stack([np.interp(s, np.linspace(0, 1, 40), np.gradient(way[:, k])) for k in range(3)], -1))
        r = np.interp(s, np.linspace(0, 1, 5), wide_)
        one = unit_rows(np.cross(ahead, (1.0, 0.0, 0.45)))
        two = np.cross(ahead, one)
        fold = 1 + (0.10 + 0.20 * s) * (np.sin(3 * b[None] + 3 * s + side) + 0.7 * np.sin(5 * b[None] - 4 * s))
        # AN EMPTY SLEEVE is flat, and its open end hangs down.
        tube = spot + one * (np.cos(b)[None] * r * 0.66 * fold)[..., None] + two * (np.sin(b)[None] * r * fold)[..., None]
        tube[..., 2] -= 9 * s**2 * (0.5 + 0.5 * np.sin(b + 0.8))[None]
        edge = np.arange(count + 1) / count
        places = np.stack(((np.broadcast_to(edge, (long, count + 1)) + side) / 2, 1 - np.column_stack((s, s[:, :1]))), -1)
        shell(p, tube, on("sleeves", places), np.clip(s * 1.12 - 0.12, 0, 1), np.ones((long - 1, count), bool))
    rng = np.random.default_rng(61)
    for k, (angle, start, long, wide_) in enumerate(STRIPS_AT):
        # IT HANGS from the garment, a hand's breadth before it, and swings out a little below.
        share_ = np.linspace(0, 1, 6)
        height = np.interp(start, BODY[:, 0], BODY[:, 1]) - long * share_
        body = [np.interp(-height, -grid[:, round(angle / 2 / np.pi * around) % around, 2], grid[:, round(angle / 2 / np.pi * around) % around, n]) for n in (0, 1)]
        out = np.array((np.cos(angle), np.sin(angle), 0))
        side = np.cross((0, 0, 1.0), out)
        line = np.column_stack((*body, height)) + out * (0.6 + 4.5 * np.sin(share_ * 2.2))[:, None] + side * (rng.uniform(1, 4) * np.sin(share_ * rng.uniform(3, 6)))[:, None]
        ahead = unit_rows(np.gradient(line, axis=0))
        looks = unit_rows(np.cross(ahead, np.broadcast_to(side, line.shape)))
        looks = looks * np.sign(looks @ out)[:, None]
        p.number = k + 1
        left, low_, right, high_ = ON["cloth"]
        u = (0.06 + 0.115 * k) * (right - left) + left
        box = (u, low_ + LOOSE * (high_ - low_), u + wide_ / ROUND, low_ + LOOSE * (high_ - low_) + long / DOWN * (high_ - low_))
        begin = np.clip((SHOULDERS - height[0]) / SHOULDERS, 0, 1)
        ribbon(p, line, np.broadcast_to(side, line.shape), looks, wide_, box, begin + (1 - begin) * share_)
    p.number = 0
    far = np.concatenate(p.far)
    return {"wraith": (p.fixed(lambda c: far), NOWHERE, NOWHERE)}


# the icicles --------------------------------------------------------------------------------------------------------------------


#: Where each hangs along the blade and how long it is. The first six are there at once; the others stand in their gaps and come one at a time.
HANG = ((9.5, 12.4), (26.5, 7.2), (43.0, 14.0), (61.0, 8.6), (78.0, 11.2), (95.5, 6.0), (2.0, 5.2), (18.5, 9.6), (35.5, 5.6), (52.0, 10.4), (70.5, 6.6), (87.0, 8.0))


def icicles():
    """Dirty pale ice that hangs from a blade: twelve icicles along +x from nought to one metre, their roots at z = 0, tips down."""
    p, rng = Reach(1120), np.random.default_rng(77)
    p.far = []
    for k, (at, long) in enumerate(HANG):
        thin, sides = 0.34 + 0.042 * long, 6
        rows = (0.0, 0.10, 0.36, 0.68)
        lean = np.array((rng.uniform(-0.10, 0.10), rng.uniform(-0.06, 0.06), -1.0))
        bow = np.array((rng.uniform(-0.05, 0.05), rng.uniform(-0.05, 0.05), 0.0)) * long
        kink = np.array((rng.uniform(-0.03, 0.03), rng.uniform(-0.03, 0.03), 0.0)) * long
        b = np.arange(sides) / sides * 2 * np.pi + rng.uniform(0, 1)
        out = np.column_stack((np.cos(b), np.sin(b), 0 * b))
        where = lambda s, at=at, lean=lean, bow=bow, kink=kink, long=long: np.array((at, 0, 0)) + lean * long * s + bow * np.sin(np.pi * s) + kink * np.sin(2 * np.pi * s)  # noqa: E731
        corners, looks = [], []
        for s in rows:
            # A WIDE ROOT that crept along the edge, then thin, with one swelling where a drop froze.
            r = thin * np.interp(s, (0, 0.10, 0.36, 0.68, 1), (1.35, 1.0, 0.76, 0.52, 0.0)) * (rng.uniform(0.90, 1.12) if s else 1)
            corners.append(where(s) + out * r * ((1.45, 0.85, 1) if s == 0 else (1.1, 0.95, 1)))
            looks.append(out + (0, 0, -0.35 if s == 0 else -0.06))
        # ITS POINT has a corner for each side, so that the light runs down to it.
        corners.append(np.tile(where(1.0), (sides, 1)))
        looks.append(np.roll(out, -1, 0) * 0.5 + out * 0.5 + (0, 0, -0.08))
        faces, places, n = [tuple(range(sides))], [on("ice", np.column_stack((0.5 + 0.05 * np.cos(b), 0.93 + 0.05 * np.sin(b))))], len(rows)
        # ITS ROOT is closed above; the top has its own light.
        corners.append(corners[0])
        looks.append(np.tile((0, 0, 1.0), (sides, 1)))
        faces = [tuple(range((n + 1) * sides, (n + 2) * sides))]
        for i in range(n):
            for j in range(sides):
                m, u, w = (j + 1) % sides, j / sides, (j + 1) / sides
                top, low = (0.85 * (1 - s) for s in (rows[i], rows[i + 1] if i + 1 < n else 1.0))
                if i + 1 < n:
                    faces.append((i * sides + m, i * sides + j, (i + 1) * sides + j, (i + 1) * sides + m))
                    places.append(on("ice", ((w, top), (u, top), (u, low), (w, low))))
                else:
                    faces.append((i * sides + m, i * sides + j, n * sides + j))
                    places.append(on("ice", ((w, top), (u, top), ((u + w) / 2, 0.01))))
        p.number = k
        whole = np.vstack(corners)
        p.put(whole, unit_rows(np.vstack(looks)), faces, places, np.concatenate((np.full(len(whole) - sides, 0.7), np.full(sides, 0.42))))
        p.far.append(np.clip(-whole[:, 2] / -where(1.0)[2], 0, 1))
    p.number = 0
    far = np.concatenate(p.far)
    # SHOWN at the height of a held blade; the file keeps its own zero.
    return {"icicles": (p.fixed(lambda c: far), (-50, 0, 100), NOWHERE)}


STATES = {"dead_arm": (arm("dead_arm", "spread"), 0.0), "dead_arm_shut": (arm("dead_arm_shut", "closed"), 0.0), "wraith": (cloth, 0.0), "icicles": (icicles, 0.0)}


# the pictures --------------------------------------------------------------------------------------------------------------------


def mix(a, b, share):
    share = np.asarray(share)[..., None]
    return np.asarray(a, float) * (1 - share) + np.asarray(b, float) * share


def slopes(high, across, down):
    n = np.stack((-(np.roll(high, -1, 1) - np.roll(high, 1, 1)) / (2 * across), -np.gradient(high, down, axis=0), np.ones_like(high)), -1)
    return n / np.linalg.norm(n, axis=-1, keepdims=True)


def stirred(spot, wide, seed):
    """Places pushed about, so that no blot shows the square net its noise is made on."""
    return spot + wide * np.stack([noise(spot, wide * 1.7, seed + k) + 0.5 * noise(spot, wide * 0.6, seed + 5 + k) for k in range(3)], -1)


#: The loose strips are cut from the picture above the garment's hem: from this share of its height on.
LOOSE = 0.36


def painted(name):
    """Colour, normal (green up), open, rough and cover of the cloth, of the sleeves or of the ice. The first row lies at the bottom."""
    left, low, right, high = ON[name]
    wide, tall = round((right - left) * SIZE), round((high - low) * SIZE)
    u, v = np.meshgrid((np.arange(wide) + 0.5) / wide, (np.arange(tall) + 0.5) / tall)
    if name == "ice":
        ring = np.stack((np.cos(u * 2 * np.pi) * 1.6, np.sin(u * 2 * np.pi) * 1.6, v * 12), -1)
        ring = stirred(ring, 0.9, 60)
        bumps = 0.030 * noise(ring, 1.1, 5) + 0.008 * noise(ring, 0.45, 6)
        frost = np.clip((v - 0.42) * 2.4 + 0.9 * noise(ring, 0.8, 7), 0, 1)
        # DIRTY PALE ICE: grey-white with frost at its root, clearer and a little darker toward the point, with threads of dirt frozen into it.
        colour = mix((0.150, 0.182, 0.202), (0.215, 0.242, 0.252), np.clip(0.5 + 0.7 * noise(ring, 2.0, 8), 0, 1))
        colour = mix(colour, (0.275, 0.292, 0.296), 0.7 * frost)
        dirt = np.clip(1.6 * noise(ring * (1, 1, 0.16), 0.7, 11) + 0.6 * noise(ring, 2.4, 12) - 0.35, 0, 1)
        colour = mix(colour, (0.086, 0.076, 0.061), 0.65 * dirt)
        # A LITTLE SEE-THROUGH at the point: that is what the third picture's blue says for ice.
        clear = np.interp(v + 0.05 * noise(ring, 0.9, 13), (0, 0.10, 0.45), (0.55, 0.68, 1.0))
        return colour, slopes(bumps + 0.02 * frost * noise(ring, 0.2, 9), 10 / wide, 12 / tall), 1 + 0 * u, 0.20 + 0.34 * frost, clear
    round_, down, turns = (ROUND, DOWN, 1) if name == "cloth" else (52.0, 78.0, 2)
    a = u * turns * 2 * np.pi
    side = np.floor(u * turns)
    spot = np.stack((np.cos(a) * round_ / 6.28, np.sin(a) * round_ / 6.28, v * down + 300 * side), -1)
    far = (1 - v) * (1.25 if name == "cloth" else 1.0)
    # COARSE LINEN, dyed black long ago: worn to its threads on the folds, grey with grave dust toward the rags.
    pitch = 0.42
    warp, weft = np.sin(u * turns * round_ / pitch * 2 * np.pi / 1.0), np.sin(v * down / pitch * 2 * np.pi)
    weave = 0.5 + 0.5 * np.maximum(np.abs(warp) * (weft > 0), np.abs(weft) * (weft <= 0))
    slub = noise(spot * (1, 1, 0.12), 0.9, 21) + 0.7 * noise(spot * (0.12, 0.12, 1), 0.9, 22)
    # STAINS AND DUST run down the cloth.
    blot = stirred(spot * (1, 1, 0.45), 5.0, 40)
    broad, middle, small = noise(blot, 24, 23), noise(blot, 7, 24), noise(blot, 2.2, 25)
    worn = np.clip(0.9 * noise(blot, 13, 26) + 0.5 * middle + 0.3 * small - 0.25, 0, 1)
    dust = np.clip(far * 1.1 - 0.72 + 0.55 * middle + 0.30 * small + 0.35 * broad, 0, 1)
    colour = mix((0.0085, 0.0082, 0.0095), (0.0190, 0.0180, 0.0195), np.clip(0.5 + 0.5 * middle + 0.3 * slub, 0, 1))
    colour = mix(colour, (0.050, 0.047, 0.046), 0.55 * worn)
    colour = mix(colour, (0.052, 0.046, 0.040), 0.42 * dust)
    stain = np.clip(noise(blot, 11, 27) * 3 - 1.4, 0, 1)
    colour = mix(colour, (0.0060, 0.0050, 0.0048), 0.7 * stain) * (0.72 + 0.34 * weave + 0.10 * slub)[..., None]
    crease = ridges(spot * (1, 1, 0.30), 6, 28, 3)
    # HOLES: few and small above, large and long below; threads still cross their edges.
    gone = 1.15 * noise(stirred(spot * (1, 1, 0.26), 2.2, 80), 6.0, 81) + 0.30 * small + 0.26 * noise(spot * (1, 1, 0.05), 0.55, 83)
    cover = np.clip((np.interp(far, (0, 0.25, 0.6, 1.0, 1.25), (2.2, 1.45, 1.20, 1.00, 0.85)) - gone) * 9 + 0.5, 0, 1)
    # ITS RIM is frayed: threads of uneven length.
    thread, coarse = noise(spot * (1, 1, 0.02), 0.8, 82), noise(spot * (1, 1, 0.05), 3.5, 84)
    hem = (v * down) / (4.5 + 4 * thread)
    if name == "cloth":
        end = BEGINS - burial_cloth.hem(a[0]) * burial_cloth.LONG / DOWN
        hem = (v - end) * down / np.clip(3.0 + 4.0 * thread + 3.5 * coarse, 0.5, 11)
        for column, begins in burial_cloth.TEARS:
            # AT A TEAR threads hang out of both edges; the cloth is about twice as wide there as its picture.
            beside = np.abs(u - (column + 0.5) / burial_cloth.AROUND) * 2 * round_ - round_ / burial_cloth.AROUND
            edge = beside / np.clip(1.2 + 1.3 * noise(spot * (0.05, 0.05, 1), 0.8, 85) + 1.6 * noise(spot, 5, 86), 0.3, 5)
            hem = np.where(v < BEGINS - begins * burial_cloth.hem(a[0]) * burial_cloth.LONG / DOWN, np.minimum(hem, edge), hem)
    cover = np.minimum(cover, np.clip(hem * 1.6 - 0.2, 0, 1))
    return colour, slopes(0.035 * weave + 0.05 * slub + 0.14 * crease + 0.16 * small, round_ * turns / wide, down / tall), np.clip(0.75 + 0.25 * crease, 0, 1), np.clip(0.88 + 0.06 * small - 0.12 * stain, 0, 1), cover


def skin():
    """Dried hide: ash-grey, brown in its folds, thin and dark where it lies on the bone; old bone where it is torn; earth."""
    import blender_kit as kit

    n = kit.Nodes("dried_skin")
    open_, bare, nail, earth, fold = (n.layer(k) for k in ("open", "bare", "nail", "earth", "fold"))
    grain, spots, wide = n.noise(0.30, 6), n.noise(1.6, 5), n.noise(6.0, 4)
    colour = n.mix((0.112, 0.105, 0.095), (0.265, 0.256, 0.236), n.fit(spots, 0.28, 0.70))
    colour = n.mix(colour, (0.150, 0.114, 0.083), n.math("MULTIPLY", n.fit(wide, 0.48, 0.66), 0.55))
    colour = n.mix(colour, (0.310, 0.300, 0.276), n.math("MULTIPLY", n.fit(fold, 0.55, 0.95), 0.45))
    colour = n.mix((0.026, 0.021, 0.017), colour, n.fit(open_, 0.12, 0.70))
    colour = n.mix(colour, n.mix((0.200, 0.165, 0.112), (0.390, 0.350, 0.270), n.fit(grain, 0.30, 0.65)), bare)
    colour = n.mix(colour, (0.044, 0.034, 0.026), nail)
    colour = n.mix(colour, n.mix((0.016, 0.012, 0.009), (0.046, 0.034, 0.024), n.fit(grain, 0.35, 0.65)), n.math("MULTIPLY", earth, 0.88))
    n.set(Base_Color=colour, Roughness=n.math("SUBTRACT", n.fit(grain, 0.3, 0.7, 0.66, 0.88), n.math("MULTIPLY", nail, 0.28)))
    n.set(Normal=n.bump(grain, 0.03, n.bump(n.noise(0.7, 4), 0.05)))
    return n.material


def photograph():
    """The arms' share of the pictures, from the fine arms onto the light ones."""
    import blender_kit as kit

    bpy = kit.bpy
    fine, light = {k: dead_arms.fine(k) for k in dead_arms.POSES}, dead_arms.light()
    kit.use_graphics_card(4)
    scene, size = bpy.context.scene, SIZE // 2
    hide, target = skin(), kit.plain("target", (1, 1, 1))
    node = target.node_tree.nodes.new("ShaderNodeTexImage")
    target.node_tree.nodes.active = node
    pairs = []
    for k, pose in enumerate(dead_arms.POSES):
        corners, faces, layers = fine[pose]
        few, light_faces, uv, away = light[pose]
        high = kit.new_mesh(f"fine_{pose}", corners, faces)
        for name, values in layers.items():
            kit.paint(high, name, values)
        high.data.materials.append(hide)
        low = kit.new_mesh(f"light_{pose}", few, light_faces)
        low.data.uv_layers.new(name="UVMap").uv.foreach_set("vector", uv.astype(np.float32).ravel())
        low.data.normals_split_custom_set_from_vertices(away.tolist())
        low.data.materials.append(target)
        low.visible_shadow = low.visible_diffuse = False
        high.location = low.location = (300.0 * k, 0, 0)
        pairs.append((high, low))
        print("OM2 arm", pose, "fine", len(faces), "light", len(light_faces))
    bpy.context.view_layer.update()
    data = {}
    for what in ("DIFFUSE", "NORMAL", "ROUGHNESS", "AO"):
        image = bpy.data.images.new(what, size, size, float_buffer=True, is_data=True)
        node.image = image
        scene.cycles.samples = 64 if what in ("AO", "NORMAL") else 16
        for high, low in pairs:
            bpy.ops.object.select_all(action="DESELECT")
            high.select_set(True)
            low.select_set(True)
            bpy.context.view_layer.objects.active = low
            # FINGERS LIE CLOSE to each other: no ray may reach the next one.
            bpy.ops.object.bake(type=what, pass_filter={"COLOR"} if what == "DIFFUSE" else set(), use_selected_to_active=True, cage_extrusion=0.45,
                                max_ray_distance=1.3, use_clear=False, margin=10, normal_g="NEG_Y", normal_space="TANGENT")
        flat = np.empty(size * size * 4, np.float32)
        image.pixels.foreach_get(flat)
        data[what] = flat.reshape(size, size, 4)[..., :3].copy()
    data["NORMAL"][np.abs(data["NORMAL"]).sum(-1) < 0.05] = (0.5, 0.5, 1)
    return data


def stored(linear):
    linear = np.clip(linear, 0, 1)
    return np.where(linear <= 0.0031308, linear * 12.92, 1.055 * linear ** (1 / 2.4) - 0.055)


def main(folder):
    import blender_kit as kit

    kit.fresh_scene()
    bpy = kit.bpy
    colour, normal, orm = np.full((SIZE, SIZE, 3), 0.05), np.full((SIZE, SIZE, 3), (0.5, 0.5, 1.0)), np.full((SIZE, SIZE, 3), (1.0, 0.9, 1.0))
    for name in ("cloth", "sleeves", "ice"):
        left, low, right, high = (round(k * SIZE) for k in ON[name])
        paint, slope, open_, rough, cover = painted(name)
        colour[low:high, left:right] = stored(paint)
        normal[low:high, left:right] = slope * (0.5, -0.5, 0.5) + 0.5
        orm[low:high, left:right] = np.stack((open_, rough, cover), -1)
    arms = photograph()
    left, low, right, high = (round(k * SIZE) for k in ON["arms"])
    colour[low:high, left:right] = stored(arms["DIFFUSE"])
    normal[low:high, left:right] = arms["NORMAL"]
    orm[low:high, left:right] = np.stack((arms["AO"][..., 0], arms["ROUGHNESS"][..., 0], 1 + 0 * arms["AO"][..., 0]), -1)
    for name, pixels in (("colour", colour), ("normal", normal), ("orm", orm)):
        # THE NUMBERS ARE WRITTEN AS THEY ARE: the colours have been turned into the file's own way above.
        image = bpy.data.images.new(name, SIZE, SIZE, is_data=True)
        image.pixels.foreach_set(np.concatenate((np.clip(pixels, 0, 1), np.ones((SIZE, SIZE, 1))), -1).astype(np.float32).ravel())
        image.filepath_raw, image.file_format = str(folder / f"death_reach_{name}.png"), "PNG"
        image.save()
        print("OM2 wrote", folder / f"death_reach_{name}.png")


if __name__ == "__main__":
    main(pathlib.Path(sys.argv[sys.argv.index("--") + 1]))
