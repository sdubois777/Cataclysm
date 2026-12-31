# TAKEN OVER from `tools/models/death_village.py` of the branch feat/world-sample, 1b9f7bb55: the look sample the owner was shown on 2026-12-24. Only what the village uses.
"""Death's silent village, a look sample: crooked plank houses, a road, and before the chapel the graves in ranks like a regiment.

EVERY GRAVESTONE FACES THE CITY, and the player comes from there: every stone looks at whoever walks in. The ranks nearest to the city are open
and empty, and bare feet have walked out of them, down the road, towards the city. `death_village_things.py` holds what lies and stands about.
Pictures: `shot=whole`, `shot=road` (between the lit house and the shed), `shot=graves` (the open ranks) and `shot=door` (the chapel's).

    blender --background --factory-startup --python death_village.py -- <folder> <seed> <picture's width> [name=value ...]

Lengths are centimetres, places on the plan metres; x to the right, y away from the camera, towards the chapel. The city lies at -y.
"""

from __future__ import annotations

import pathlib
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import village_scene_things as things
import numpy as np
import village_parts as parts
from field import noise, spline
from village_parts import Heap, beam, blocks, grass, planks, tube, turns, wheel

try:
    import blender_kit as kit
    import village_looks as looks
    from mathutils import Matrix, Vector

    bpy = kit.bpy
except ImportError:
    # OUTSIDE BLENDER the shapes can still be made (`village_pieces.py`, the tests); only a drawing needs it.
    kit = looks = bpy = Matrix = Vector = None
START = time.time()

#: The moon stands behind the chapel, to the left: what stands gets a bright rim, and the spire's shadow falls over the ranks.
MOON = np.array((0.308, -0.594, -0.743))
#: A roof of the game's pieces (`roof_side`): the share of its shakes that is gone, by how many cm each has slid, how long each is
ROOF_OLD = (0.11, 13.0, (0.70, 1.10))
#: Where the city lies, seen from the village: all stones look there.
CITY = np.radians(-90 - 9)

ROAD = spline(np.array([(-19, -56), (-17, -38), (-14, -19), (-12.5, -10), (-10, -2), (-6, 9), (0, 19), (2.5, 28), (0.5, 38), (3, 48), (6, 57)], float), 120)
CHAPEL = np.array((8.0, 72.0))
WELL = np.array((9.0, 25.0))
#: middle x and y, turn in degrees, width, length, height of the walls and of the roof, and what is special about it
HOUSES = [
    (-26, 3, 66, 7.4, 11.0, 3.1, 4.6, "prop"), (-13.2, 17.9, 9, 6.8, 9.5, 2.9, 4.6, "chimney"), (-37, 19, -24, 8.4, 16.5, 3.5, 4.4, "barn"), (26, 2, -16, 6.6, 9.5, 2.8, 4.7, "fallen"),
    (26, 20, 74, 7.8, 12.5, 3.4, 4.7, "chimney"), (40, 27, 12, 7.0, 10.0, 3.0, 5.0, "prop"), (-37, 38, 80, 7.2, 10.5, 3.0, 4.5, "fallen"), (-32, 57, 30, 7.0, 9.5, 3.0, 5.1, "chimney"), (40, 48, -18, 7.8, 15.0, 3.3, 4.6, "barn"),
]
SHED = (6.8, 13.2, -10.0)
#: Beds dug up in search of the dead: middle x and y, turn in degrees, half length and half width in metres, depth in centimetres
DUG = [(-9.6, 10.9, 14, 0.95, 0.40, 95), (-11.7, 10.2, 20, 0.70, 0.45, 60), (-13.6, 11.1, 8, 0.95, 0.38, 80), (24.6, -5.2, -16, 0.9, 0.4, 80), (27.0, -5.6, -20, 0.8, 0.42, 70), (-23.5, 29.6, 10, 0.95, 0.4, 85), (-21.0, 29.2, 14, 0.8, 0.4, 70)]
#: Where the road leaves the land
GATES = [(-18.4, -50, 6.0)]
#: A second row below the edge, half in the mist: the same columns as above
FAR = [(-61, 6, 70, 7.4, 11.0, 3.1, 4.8, "plain"), (-63, 33, 95, 8.0, 14.0, 3.4, 5.0, "barn"), (-56, 62, 40, 7.0, 10.0, 3.0, 5.0, "plain"), (65, 12, 80, 7.6, 12.0, 3.2, 5.0, "plain"), (63, 39, 104, 7.0, 10.0, 3.0, 5.0, "fallen"), (56, 65, 60, 8.0, 14.0, 3.4, 4.8, "barn"), (-60, -22, 80, 7.4, 11.0, 3.1, 4.8, "plain"), (62, -18, 100, 7.4, 11.0, 3.1, 4.8, "plain"), (-25, 88, 20, 8.0, 13.0, 4.2, 6.4, "plain"), (31, 90, -14, 8.0, 13.0, 4.2, 6.4, "barn")]
#: The one lit window in the whole dungeon: which house, which wall.
LIT = 1
#: How strong: the lamp in the room behind it, and what falls out on the ground; and the light in the chapel
WINDOW, NAVE = (16, 95), 150


def say(*words):
    print("WS1", f"{time.time() - START:6.1f}s", *words, flush=True)


def smooth(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def to_line(p, line):
    """How far each place is from a line of points."""
    best = np.full(p.shape[:-1], np.inf)
    for a, b in zip(line, line[1:], strict=False):
        way = b - a
        t = np.clip(((p - a) @ way) / (way @ way), 0, 1)
        best = np.minimum(best, np.linalg.norm(p - a - t[..., None] * way, axis=-1))
    return best


def flat(angle):
    return turns(np.zeros(1), np.zeros(1), np.array([angle]))[0]


def pour(big: Heap, small: Heap, move):
    """All of one heap into another, its points sent through `move`."""
    for corners, faces, tone in zip(small.corners, small.faces, small.tone, strict=True):
        big.corners.append(move(corners).astype(np.float32))
        big.faces.append(faces + big.count)
        big.tone.append(tone)
    if big.grain is not None:
        big.grain += small.grain
    big.own += small.own
    big.long += small.long
    if isinstance(big, things.Stones):
        big.crack += small.crack if isinstance(small, things.Stones) else [np.tile(np.float32((1e3, -1, 1e3)), (small.count, 1))]
        big.cracked += getattr(small, "cracked", 0)
    big.count += small.count
    big.pieces += small.pieces
    big.triangles += small.triangles


class Village:
    CITY = CITY

    def __init__(self, seed, step, sub, bones, near=None):
        self.rng, self.seed, self.step, self.sub, self.bones = np.random.default_rng(seed), seed, step, sub, things.Bones(bones)
        self.near = near
        self.heaps = {}
        self.graves = self.make_graves()

    def heap(self, name) -> Heap:
        if name not in self.heaps and name in ("stone", "grave"):
            self.heaps[name] = things.Stones(self.seed)
        return self.heaps.setdefault(name, Heap(grain=name in ("wood", "roof", "coffin", "bark", "thorn", "ware")))

    # the plan ------------------------------------------------------------------------------------------------------------------------

    def rim(self, p):
        """Metres to the edge of the land: above 0 one stands on it. It is torn, never straight."""
        q = p - (1.0, 33.0)
        a = np.arctan2(q[..., 1], q[..., 0])
        flat = np.stack((26 * np.cos(a), 26 * np.sin(a), 0 * a), -1).reshape(-1, 3)
        reach = 1 / ((np.abs(np.cos(a)) / 50) ** 3 + (np.abs(np.sin(a)) / np.where(np.sin(a) < 0, 84, 52)) ** 3) ** (1 / 3)
        return reach + 5.5 * noise(flat, 15, self.seed).reshape(a.shape) + 2.0 * noise(flat, 4.5, self.seed + 1).reshape(a.shape) - np.linalg.norm(q, axis=-1)

    def make_graves(self):
        """In files and ranks on both sides of the road; (x, y, 0 closed, 1 open or 2 just being opened, kind, size, lean)."""
        rng, out = self.rng, []
        for rank in range(5):
            for file in range(-11, 14):
                x, y = 4.0 + 2.75 * file + 0.45 * rank, 44.3 + 3.1 * rank
                p = np.array((x, y)) + rng.normal(0, 0.10, 2)
                if to_line(p[None], ROAD)[0] < 3.7 or self.near_house(p) < 1.6 or np.linalg.norm((p - CHAPEL) / (1, 1.15)) < 11.8 or rng.random() < 0.04:
                    continue
                opened = 1 if rank < 2 or (rank == 2 and rng.random() < 0.62) else 0
                lean = rng.normal(0, 0.06) if rng.random() < 0.8 else rng.choice((-1, 1)) * rng.uniform(0.16, 0.34)
                out.append([*p, opened, rng.choice(5, p=(0.40, 0.17, 0.17, 0.13, 0.13)), rng.uniform(0.82, 1.25), lean])
        # ONE IS JUST BEING BROKEN OPEN, in the fourth rank beside the road.
        closed = [g for g in out if not g[2] and 52 < g[1] < 56]
        min(closed, key=lambda g: abs(g[0] - 13))[2] = 2
        # A few old ones before the houses: they look the same way.
        for x, y in ((-28.5, 28.3), (-26.7, 28.0), (-17.4, 28.0), (31.0, 10.2), (32.8, 9.9), (34.6, 9.6), (-9.5, 27.0), (-7.8, 26.6)):
            out.append([x, y, 0, rng.choice(5), rng.uniform(0.8, 1.05), rng.normal(0, 0.12)])
        return out

    def near_house(self, p):
        """Metres from a place to the nearest house."""
        best = np.inf
        for x, y, turn, wide, long, *_ in [*HOUSES, *FAR, (*SHED, 6.4, 13.6)]:
            a = np.radians(turn)
            q = np.asarray(p, float) - (x, y)
            u, v = np.abs(q[..., 0] * np.cos(a) + q[..., 1] * np.sin(a)) - long / 2, np.abs(-q[..., 0] * np.sin(a) + q[..., 1] * np.cos(a)) - wide / 2
            best = np.minimum(best, np.hypot(np.maximum(u, 0), np.maximum(v, 0)) + np.minimum(np.maximum(u, v), 0))
        return best

    # the ground ----------------------------------------------------------------------------------------------------------------------

    def ground(self):
        s = self.step
        self.low = np.array((-88.0, -54.0))
        self.shape = (int(178 * 100 / s), int(166 * 100 / s))
        i, j = np.meshgrid(*(np.arange(k) for k in self.shape), indexing="ij")
        p = self.low + np.stack((i, j), -1) * s / 100
        flat = np.concatenate((p * 100, np.zeros((*self.shape, 1))), -1)
        many = lambda size, seed: np.concatenate([noise(flat[a : a + 100].reshape(-1, 3), size, seed).reshape(-1, self.shape[1]) for a in range(0, len(flat), 100)])  # noqa: E731
        rough, middle, wide = many(38, 3), many(160, 4), many(900, 5)
        rim, road = self.rim(p), to_line(p, ROAD)
        # TRODDEN EARTH, 3 to 4 m wide, its sides torn.
        way = smooth((1.75 + 0.45 * middle + 0.30 * rough + 0.25 * wide - road) / 0.55 + 0.5)
        h = 22 * wide + 7 * middle + 4.5 * rough
        h += 230 * smooth((p[..., 1] - 46) / 16) * smooth(1.5 - np.abs(p[..., 0] - CHAPEL[0]) / 26)
        h -= 12 * way
        fresh = np.zeros(self.shape)
        # LIGHT: the road needs no fine ground, its ruts and clods are a picture; only what is dug is fine.
        fine = np.zeros(self.shape, bool) if parts.LIGHT[0] else (road < 2.7) & (rim > 0.5)
        c, k = np.cos(CITY), np.sin(CITY)
        for x, y, opened, _, size, _ in self.graves:
            if opened == 1:
                fine |= (np.abs(p[..., 0] - x) < 1.9) & (np.abs(p[..., 1] - y + 1.5) < 2.3)
                continue
            a, b = ((np.array((x, y)) - 3.2 - self.low) * 100 / s).astype(int), ((np.array((x, y)) + 3.2 - self.low) * 100 / s).astype(int)
            part = (slice(a[0], b[0]), slice(a[1], b[1]))
            q = p[part] - (x, y)
            # Along the grave, from its stone towards the city, and across it.
            u, v = q[..., 0] * c + q[..., 1] * k, -q[..., 0] * k + q[..., 1] * c
            hill = np.exp(-(((u - 1.15) / 1.0) ** 4) - (v / 0.42) ** 4)
            h[part] += 27 * size * hill * (1 + 0.5 * rough[part])
            fresh[part] = np.maximum(fresh[part], np.clip(hill * 1.3, 0, 1) * (1.0 if opened else 0.8))
            if opened:
                fine |= (np.abs(p[..., 0] - x) < 1.7) & (np.abs(p[..., 1] - y + 1.4) < 1.9)
        for x, y, _, long, wide_, _ in DUG:
            fine |= np.linalg.norm(p - (x, y), axis=-1) < long + wide_ + 0.9
        # THE LAND FALLS AWAY into the mist: a brink of half a metre, then a slope on which a second row of houses stands.
        h -= 900 * smooth((0.6 - rim) / 30.0) + (48 + 30 * wide) * smooth((0.5 - rim) / 1.3)
        self.h, self.road, self.rims = h, road, rim
        frost = smooth(0.30 + 0.55 * middle + 0.7 * wide + 0.55 * rough + 0.35 * smooth((p[..., 1] - 30) / 20) - 0.9 * way - fresh)
        if self.near is not None and not parts.LIGHT[0]:
            fine &= np.linalg.norm(p - self.near - (0, 2.5), axis=-1) < 15
        fine = fine[:-1, :-1]
        fine[-1], fine[:, -1] = False, False
        there = (rim > -38)[:-1, :-1]
        n = self.shape[1]
        f = (np.arange((self.shape[0] - 1) * n).reshape(self.shape[0] - 1, n)[:, :-1])[there & ~fine]
        faces = np.stack((f, f + n, f + n + 1, f + 1), 1)
        used = np.zeros(self.shape[0] * n, bool)
        used[faces] = True
        number = np.cumsum(used) - 1
        corners = np.c_[p.reshape(-1, 2) * 100, h.ravel()][used]
        none = np.zeros(used.sum())
        on = smooth((2.35 - road.ravel()[used]) / 0.5) if parts.LIGHT[0] else none
        thing = looks.fast_mesh("ground", corners, number[faces], self.materials["ground"], 0, way=way.ravel()[used], fresh=fresh.ravel()[used], frost=frost.ravel()[used], pit=none, press=none, water=none, on=on)
        if parts.LIGHT[0]:
            _, along, across = lane(p.reshape(-1, 2)[used])
            laid(thing, "lane", np.c_[across * 100 / things.ROAD_PICTURE[0] + 0.5, along * 100 / things.ROAD_PICTURE[1]])
        self.fine_ground(np.argwhere(fine), h, way, fresh, frost)
        say("ground", 2 * len(faces), "triangles, and", int(fine.sum()) * self.sub**2 * 2, "fine ones")

    def fine_ground(self, cells, h, way, fresh, frost):
        """The road, the open graves and the dug up beds, `sub` times as fine: prints, wheel grooves, holes and the earth beside them."""
        m, s = self.sub, self.step / self.sub
        prints = things.footprints(self, ROAD)
        say(len(prints), "bare footprints")
        first, light = cells.min(0), parts.LIGHT[0]
        # LIGHT: the fine ground is 5.3 cm wide and holds the holes and the heaps only. Ruts, clods and water are the road's picture, prints are marks.
        press = np.zeros((cells.max(0) + 1 - first) * m + 2, np.float32) if light else things.pressed(self, m, prints, first, cells.max(0) + 1)
        cells, high = cells - first, press.shape[1]
        a, b = np.meshgrid(np.arange(m), np.arange(m), indexing="ij")
        i, j = (cells[:, 0, None] * m + a.ravel()).ravel(), (cells[:, 1, None] * m + b.ravel()).ravel()
        f = i.astype(np.int64) * high + j
        used = np.zeros(press.size, bool)
        for off in (0, 1, high, high + 1):
            used[f + off] = True
        at = np.flatnonzero(used)
        number = np.cumsum(used, dtype=np.int32) - 1
        gi, gj = at // high, at % high
        gi, gj = gi + first[0] * m, gj + first[1] * m
        p = self.low + np.stack((gi, gj), -1) * s / 100
        fi, fj = gi / m, gj / m
        i0, j0 = np.minimum(gi // m, self.shape[0] - 2), np.minimum(gj // m, self.shape[1] - 2)
        fi, fj = fi - i0, fj - j0

        def of(grid):
            return grid[i0, j0] * (1 - fi) * (1 - fj) + grid[i0 + 1, j0] * fi * (1 - fj) + grid[i0, j0 + 1] * (1 - fi) * fj + grid[i0 + 1, j0 + 1] * fi * fj

        flat = np.c_[p * 100, np.zeros(len(p))]
        lumps, clods, crumbs = noise(flat, 21, 11), noise(flat, 8.5, 12), noise(flat, 3.6, 13)
        z, way, fresh, frost, pit = of(h), of(way), of(fresh), of(frost), np.zeros(len(p))
        near, along, across = lane(p)
        on = smooth((2.35 - near) / 0.5)
        level = z - 4.7
        if not light:
            z += on * (0.6 + way) * (1.5 * lumps + 0.75 * clods + 0.35 * crumbs) * (1 - 0.6 * np.clip(press.ravel()[at], 0, 1))
        # THE COFFIN CARTS' WHEELS: three pairs that cross one another, each rut a hand wide, its edges crumbled, dark water in the deepest.
        water, line = np.zeros(len(p)), lambda size, seed: noise(np.c_[along, 0 * along, 0 * along], size, seed)  # noqa: E731
        cut = np.zeros(len(p))
        for k in range(0 if light else 3):
            path = 0.95 * line(17.0, 60 + 5 * k) + 0.12 * line(2.3, 70 + k)
            for side in (-0.60, 0.60):
                deep = np.clip(1.5 * line(5.5, 81 + 7 * k + (side > 0)) + 0.62, 0, 1) * np.clip(1.6 * line(1.1, 95 + k) + 1.3, 0.45, 1)
                off = np.abs(across - path - side) * 100 + 2.6 * lumps + 1.7 * clods
                cut = np.maximum(cut, on * deep * smooth((6.2 - off) / 2.6))
                z += on * deep * 1.9 * np.exp(-(((off - 8.0) / 2.6) ** 2)) * (1 + clods)
        z -= 5.6 * cut
        water = smooth((cut - 0.80) / 0.10) * smooth((noise(flat, 120, 17) + 0.02) / 0.10)
        pit = np.maximum(pit, 0.32 * cut)
        mark = press.ravel()[at]
        z -= 4.2 * mark * (1 + 0.12 * clods)
        # WATER LIES FLAT, or every clod under it throws back the moon and it reads as crumpled foil.
        z = z * (1 - water) + level * water
        c, k = np.cos(CITY), np.sin(CITY)
        holes = [(x, y, c, k, 1.2, 1.02, 0.44, 165.0) for x, y, opened, *_ in self.graves if opened == 1] + [(x, y, c, k, 1.2, 0.34, 0.24, 60.0) for x, y, opened, *_ in self.graves if opened == 2]
        holes += [(x, y, np.cos(np.radians(t)), np.sin(np.radians(t)), 0.0, long, wide, deep) for x, y, t, long, wide, deep in DUG]
        torn = 0.045 * lumps + 0.03 * clods + 0.012 * crumbs
        for x, y, c, k, start, long, wide, deep in holes:
            w = np.flatnonzero((np.abs(p[:, 0] - x) < 3.4) & (np.abs(p[:, 1] - y) < 3.4))
            q = p[w] - (x, y)
            u, v = q[:, 0] * c + q[:, 1] * k - start, -q[:, 0] * k + q[:, 1] * c
            # RIMS OF CRUMBLED EARTH, and one side of every hole has fallen in: it goes down as a slope of half a metre.
            t = torn[w]
            fallen = int(abs(x * 7.3 + y * 3.1)) % 3
            sides = [long - u + t, long + u + t, wide + v + t, wide - v + t]
            bite = np.ones(len(w))
            for side, d in enumerate(sides):
                bite = np.minimum(bite, smooth(d / 0.58 + 0.25 + 0.5 * t) if side == (0, 2, 1)[fallen] and deep > 70 else smooth(d / 0.17 + 0.35))
            off = np.minimum.reduce(sides)
            lip = np.exp(-(((off + 0.07) / 0.075) ** 2)) * (off < 0.05)
            heap = np.exp(-((u / (0.88 * long)) ** 2) - ((v - wide - 0.52) / 0.33) ** 2) * min(deep / 110, 1.15)
            down = deep * bite * (1 + 0.10 * lumps[w]) - bite * (1 - bite) * 4 * (5 * clods[w] + 3 * crumbs[w])
            # ITS FLOOR IS DUG EARTH with clods, or it reads as water from above.
            down -= bite * bite * (4.5 * lumps[w] + 5.0 * clods[w] + 2.0 * crumbs[w])
            z[w] += -down + lip * (3.0 + 2.6 * clods[w] + 1.2 * crumbs[w]) + (1 - bite) * heap * (30 + 9 * lumps[w] + 7 * clods[w] + 4 * crumbs[w])
            fresh[w] = np.maximum(fresh[w], np.clip(1.9 * heap + 1.5 * bite + lip + 0.55 * np.exp(-((u / long) ** 2) * 0.8 - (v / wide) ** 2 * 0.35) * (1 + clods[w]), 0, 1))
            pit[w] = np.maximum(pit[w], smooth((down - 25) / 105))
        frost = frost * (1 - np.clip(fresh * 1.5, 0, 1)) * (1 - on * np.clip(mark, 0, 1))
        faces = number[np.stack((f, f + high, f + high + 1, f + 1), 1)]
        thing = looks.fast_mesh("fine ground", np.c_[p * 100, z], faces, self.materials["ground"], 0, way=way, fresh=fresh, frost=frost, pit=pit, press=np.clip(mark, 0, 1), water=water, on=on if light else 0 * on)
        if light:
            laid(thing, "lane", np.c_[across * 100 / things.ROAD_PICTURE[0] + 0.5, along * 100 / things.ROAD_PICTURE[1]])
            self.marks(prints)

    def marks(self, prints):
        """LIGHT: every print is a mark of two triangles laid on the ground, with the picture of a foot, a dragged foot or a hand."""
        corners, places = things.mark_quads(prints)
        corners = np.c_[corners.reshape(-1, 2), self.z(corners.reshape(-1, 2) / 100) + 1.5]
        thing = looks.fast_mesh("prints", corners, np.arange(4 * len(prints)).reshape(-1, 4), self.materials["prints"], 0)
        laid(thing, "UVMap", places.reshape(-1, 2))
        thing.visible_shadow = False

    def z(self, p):
        q = ((np.asarray(p, float) - self.low) * 100 / self.step).astype(int)
        return self.h[np.clip(q[..., 0], 0, self.shape[0] - 1), np.clip(q[..., 1], 0, self.shape[1] - 1)]

    def at(self, x, y, up=0.0):
        return np.array((100 * x, 100 * y, float(self.z((x, y))) + up))

    # houses --------------------------------------------------------------------------------------------------------------------------

    def boards(self, heap, a, b, low, high, wide, thick, skip=(), name="wall board"):
        """Upright boards from `a` to `b`; `high` is a height, or a function of the way along. `skip`: openings (from, to, low, high)."""
        rng = self.rng
        a, b = np.asarray(a, float), np.asarray(b, float)
        long = np.linalg.norm(b - a)
        way = (b - a) / long
        cuts = np.r_[0, np.cumsum(rng.uniform(0.75, 1.3, int(long / wide * 1.3)) * wide)]
        cuts = np.r_[cuts[cuts < long - wide * 0.4], long]
        s = (cuts[:-1] + cuts[1:]) / 2
        up = high(s) if callable(high) else np.full(len(s), float(high))
        up = up - rng.exponential(5, len(s))
        pieces = []
        for m, w, top in zip(s, np.diff(cuts), up, strict=True):
            if rng.random() < 0.035:
                continue
            spans = [(low - rng.uniform(0, 10), top)]
            for u0, u1, z0, z1 in skip:
                if u0 < m < u1:
                    spans = [(low, z0), (z1, top)]
            pieces += [(m, w, z0, z1) for z0, z1 in spans if z1 - z0 > 12]
        m, w, z0, z1 = np.array(pieces).T
        n = len(m)
        out = np.array((way[1], -way[0]))
        q = a + m[:, None] * way + out * rng.normal(0, 1.0, n)[:, None]
        lean = turns(rng.normal(0, 0.012, n), rng.normal(0, 0.012, n), np.full(n, np.arctan2(way[1], way[0])) + rng.normal(0, 0.03, n))
        blocks(heap, name, rng, np.c_[q, (z0 + z1) / 2], np.c_[w / 2 - 0.5, np.full(n, thick), (z1 - z0) / 2], lean, 0.8, 0.6, 4)

    def roof_side(self, heap, long, half, low, high, side, holes, courses=4, gone=None):
        """One slope: long shakes in courses, each lying on the one below, with gaps where they have slid off."""
        rng = self.rng
        over, eave = 55.0, 48.0
        # THE GAME'S ROOFS ARE OLD AND UNEVEN (2026-12-30): a whole slope of even shakes under frost read as corrugated iron in the
        # picture of the whole village. So many of them are gone, each lies so many cm up or down its course, and is so long.
        lost, shifted, lengths = ROOF_OLD if parts.LIGHT[0] else (0.025, 5.0, (0.9, 1.08))
        slope = np.hypot(half + eave, high * (half + eave) / half)
        tilt = np.arctan2(high, half)
        each = slope / courses
        rows = []
        for k in range(courses):
            x = np.r_[-long / 2 - over, -long / 2 - over + np.cumsum(rng.uniform(15, 31, int((long + 2 * over) / 14)))]
            x = x[x < long / 2 + over]
            m, w = (x[:-1] + x[1:]) / 2, np.diff(x)
            hole = noise(np.c_[m, np.full(len(m), k * each), np.full(len(m), 700.0 * side + holes[1])], 130, 9)
            keep = (hole < holes[0]) & (rng.random(len(m)) > lost)
            if gone is not None:
                keep &= ~gone(m, k / courses)
            m, w = m[keep], w[keep]
            down = (k + 0.5) * each + rng.normal(0, shifted, len(m))
            rows.append(np.c_[m, w, down, np.full(len(m), each * 0.60) * rng.uniform(*lengths, len(m)), np.full(len(m), 2.0 * k)])
        m, w, down, reach, lift = np.vstack(rows).T
        n = len(m)
        y, z = down * np.cos(tilt), low + high - down * np.sin(tilt)
        # The upper course lies on top: every shake is tipped a little.
        turn = turns(np.full(n, -(tilt - 0.045)) * side + rng.normal(0, 0.012, n), np.zeros(n), rng.normal(0, 0.022, n))
        flip = side * y + side * np.sin(tilt) * (9 - lift)
        blocks(heap, "shake", rng, np.c_[m, flip, z + np.cos(tilt) * (9 - lift)], np.c_[w / 2 - 0.4, reach, np.full(n, 1.5)], turn, 0.7, 0.6, 4)

    def house(self, k, spec):
        rng = self.rng
        x, y, turn, wide, long, walls, roof, kind = spec
        wide, long, walls, roof = 100 * wide, 100 * long, 100 * walls, 100 * roof
        wood, top, stone = Heap(grain=True), Heap(grain=True), Heap()
        hx, hy = long / 2, wide / 2
        gable = lambda s: walls + roof * (1 - np.abs(s / wide - 0.5) * 2) - 6  # noqa: E731
        door = (hx * rng.uniform(0.75, 1.05), 0)
        windows = [(door[0] + 210, door[0] + 300, 105, 215), (door[0] - 330, door[0] - 235, 100, 210)]
        front = [(door[0], door[0] + 118, 0, 212), *[w for w in windows if w[0] > 40 and w[1] < long - 40]]
        if k == LIT:
            # LOWER than the others, so that the eaves do not cover it from the game's camera.
            front = [(u0, u1, z0 - 28 if z0 else 0, z1 - 42 if z0 else z1) for u0, u1, z0, z1 in front]
        if kind == "barn":
            front = [(hx - 170, hx + 170, 0, 290)]
        self.boards(wood, (-hx, -hy), (hx, -hy), 18, walls, 23, 2.0, front)
        self.boards(wood, (hx, hy), (-hx, hy), 18, walls, 23, 2.0, [(long * 0.3, long * 0.3 + 90, 100, 205)])
        self.boards(wood, (hx, -hy), (hx, hy), 18, gable, 23, 2.0, [(wide * 0.42, wide * 0.42 + 85, 110, 215)])
        self.boards(wood, (-hx, hy), (-hx, -hy), 18, gable, 23, 2.0, [(wide * 0.45, wide * 0.45 + 70, 330, 420)])
        for sx in (-1, 1):
            for sy in (-1, 1):
                beam(wood, rng, (sx * (hx + 2), sy * (hy + 2), 0), (sx * (hx + 2), sy * (hy + 2), walls + 14), 21, name="corner post")
            beam(wood, rng, (sx * (hx + 50), 0, walls + roof), (sx * (hx - (130 if kind == "fallen" else hx)), 0, walls + roof - (24 if kind == "fallen" else 0)), 18, name="ridge")
            for sy in (-1, 1):
                beam(wood, rng, (sx * (hx + 54), sy * (hy + 46), walls - 46 * roof / hy), (sx * (hx + 54), -sy * 14, walls + roof + 24), 15, 7, name="barge board")
        for sy in (-1, 1):
            beam(wood, rng, (-hx - 10, sy * hy, walls), (hx + 10, sy * hy, walls), 17, name="plate")
            for u in np.linspace(-hx + 40, hx - 40, 9):
                short = rng.uniform(0.30, 0.95) if kind == "fallen" and abs(u) < hx * 0.62 else 1.0
                top_ = np.array((u, sy * (hy + 30) * (1 - short), walls - 30 * roof / hy + (30 * roof / hy + roof - 4) * short))
                beam(wood, rng, (u, sy * (hy + 30), walls - 30 * roof / hy), top_ + (rng.normal(0, 16) * (short < 1), 0, -30 * (short < 1)), 10, name="rafter")
        for u0, u1, z0, z1 in front:
            for u in (u0 - 6, u1 + 6):
                beam(wood, rng, (-hx + u, -hy - 5, z0 + (4 if z0 else 0)), (-hx + u, -hy - 5, z1 + 10), 11, 6, name="frame")
            beam(wood, rng, (-hx + u0 - 18, -hy - 6, z1 + 8), (-hx + u1 + 18, -hy - 6, z1 + 8), 13, 7, name="frame")
            if z0:
                # A SHUTTER hangs open beside it, by one hinge.
                a = turns(np.zeros(1), np.array([rng.normal(0, 0.10)]), np.array([rng.uniform(-0.5, -0.15)]))[0]
                planks(wood, "shutter", rng, (-hx + u0 - 40, -hy - 16, (z0 + z1) / 2), (32, 1.6, (z1 - z0) / 2), a, 3, 0)
            else:
                # THE DOOR STANDS OPEN: whoever lived here has gone out.
                a = turns(np.zeros(1), np.zeros(1), np.array([-1.9 + rng.normal(0, 0.3)]))[0]
                planks(wood, "door", rng, np.array((-hx + u0, -hy - 4, 108)) + a @ (56, 0, 0), (56, 2.6, 102), a, 5, 0)
        holes = (rng.uniform(0.36, 0.62), rng.uniform(0, 9e3))
        gone = None
        if kind == "fallen":
            # THE ROOF HAS COME DOWN in its middle: the shakes lie inside, the rafters stand out, broken.
            ragged = rng.uniform(0, 9e3)
            gone = lambda m, k: np.abs(m) < hx * (0.86 - 0.40 * k) + 70 * noise(np.c_[m, np.full(len(m), 300 * k), np.full(len(m), ragged)], 90, 14)  # noqa: E731
            n = 210
            q = np.c_[rng.uniform(-hx * 0.8, hx * 0.8, n), rng.normal(0, hy * 0.42, n).clip(-hy * 0.85, hy * 0.85), np.zeros(n)]
            q[:, 2] = 20 + 95 * np.exp(-((q[:, 1] / hy) ** 2) * 3) * rng.uniform(0.3, 1, n)
            blocks(top, "fallen shake", rng, q, np.c_[rng.uniform(9, 14, n), rng.uniform(40, 80, n), np.full(n, 1.5)], turns(rng.normal(0, 0.5, n), rng.normal(0, 0.4, n), rng.uniform(0, 6, n)), 0.7, 0.6, 4)
            for _ in range(7):
                u, v, t = rng.uniform(-hx * 0.6, hx * 0.6), rng.uniform(-hy * 0.6, hy * 0.6), rng.uniform(0, 6)
                beam(wood, rng, (u, v, 60), (u + 210 * np.cos(t), np.clip(v + 210 * np.sin(t), -hy * 0.9, hy * 0.9), rng.uniform(70, 260)), 11, name="fallen rafter")
        if kind == "half":
            # HALF THE ROOF IS GONE, from one gable to a torn line near the middle: the rafters stand bare over the room.
            ragged = rng.uniform(0, 9e3)
            gone = lambda m, k: m > hx * (0.04 + 0.10 * k) + 70 * noise(np.c_[m, np.full(len(m), 300 * k), np.full(len(m), ragged)], 90, 14)  # noqa: E731
        for side in (-1, 1):
            self.roof_side(top, long, hy, walls, roof, side, holes, 4, gone)
        if kind == "chimney":
            things.chimney(self, stone, rng, hx + 62, walls + roof + 95)
        n = int(2 * (long + wide) / 46)
        t = np.linspace(0, 1, n, endpoint=False) * 2 * (long + wide)
        ring = np.array([(-hx, -hy), (hx, -hy), (hx, hy), (-hx, hy), (-hx, -hy)])
        far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(ring, axis=0), axis=1))]
        q = np.stack([np.interp(t, far, ring[:, i]) for i in (0, 1)], 1)
        blocks(stone, "foot stone", rng, np.c_[q, rng.uniform(-6, 12, n)], np.c_[rng.uniform(17, 27, n), rng.uniform(15, 22, n), rng.uniform(14, 24, n)], turns(rng.normal(0, 0.1, n), rng.normal(0, 0.1, n), rng.uniform(0, 3, n)), 6, 4, 4)
        # CROOKED: the house leans, its ridge sags, one end has sunk.
        lean, sag, sunk = rng.normal(0, 0.05, 2), rng.uniform(30, 58), rng.normal(0, 0.022)
        if kind == "prop":
            # IT WOULD HAVE FALLEN: three long props hold it on the side it leans to.
            lean[1] = -0.17
            for u in (-0.62, 0.02, 0.66):
                beam(wood, rng, (u * hx, -hy - 235, -30), (u * hx + rng.normal(0, 14), -hy - 8, walls * 0.86), 17, name="prop")
                beam(wood, rng, (u * hx - 40, -hy - 218, 4), (u * hx + 40, -hy - 218, 4), 14, name="prop's foot")
        a = np.radians(turn)
        c, s = np.cos(a), np.sin(a)
        base = min(float(self.z((x + u * c - v * s, y + u * s + v * c))) for u in (-long / 210, long / 210) for v in (-wide / 210, wide / 210)) + 8

        def move(p):
            up = np.clip(p[:, 2] / (walls + roof), 0, 1.2)
            q = np.c_[p[:, 0] + lean[0] * p[:, 2], p[:, 1] + lean[1] * p[:, 2] + 10 * np.sin(p[:, 0] / 260 + k) * up, p[:, 2] - sag * up**2 * (1 - (p[:, 0] / hx) ** 2) + sunk * p[:, 0]]
            return np.c_[100 * x + c * q[:, 0] - s * q[:, 1], 100 * y + s * q[:, 0] + c * q[:, 1], base + q[:, 2]]

        for name, small in (("wood", wood), ("roof", top), ("stone", stone)):
            pour(self.heap(name), small, move)
        if k == LIT:
            self.lit_room(front[1], hx, hy, move)

    def lit_room(self, window, hx, hy, move):
        """Behind the one lit window: its deep sill, a table's edge with a bowl, a cloth that hangs, a wall; and little light."""
        rng, room = self.rng, Village.__new__(Village)
        room.rng, room.heaps = rng, {}
        wood, (u0, u1, z0, z1) = room.heap("wood"), window
        middle, half = (u0 + u1) / 2 - hx, (u1 - u0) / 2
        blocks(wood, "sill", rng, [(middle, -hy + 7, z0 - 1), (middle, -hy + 7, z1 + 1)], (half + 4, 15, 2.6), None, 0.8, 0.8, 4)
        blocks(wood, "jamb", rng, [(middle - half - 1, -hy + 7, (z0 + z1) / 2), (middle + half + 1, -hy + 7, (z0 + z1) / 2)], (2.6, 15, (z1 - z0) / 2), None, 0.8, 0.8, 4)
        # ONE UPRIGHT BAR, off the middle; the other half of the frame is broken out.
        beam(wood, rng, (middle + 12, -hy + 2, z0), (middle + 13, -hy + 2, z1), 4.5, 4, name="window bar")
        flat_ = np.eye(3)
        planks(wood, "table top", rng, (middle + 18, -hy + 78, z0 - 6), (84, 36, 2.6), flat_, 4, 1)
        for u in (-50, 86):
            beam(wood, rng, (middle + u, -hy + 48, 10), (middle + u, -hy + 48, z0 - 8), 8, name="table leg")
        things.bowl(room, np.array((middle + 34, -hy + 64, z0 - 3.4)), None, 1.2)
        things.hung(room, (middle - half - 6, -hy + 24, z1 + 6), (middle - 4, -hy + 28, z1 + 1), 78, 60)
        planks(wood, "room's wall", rng, (middle, -hy + 235, 150), (190, 2.4, 150), flat_, 15, 0)
        for name, small in room.heaps.items():
            pour(self.heap(name), small, move)
        spot = move(np.array([(middle + 62, -hy + 150, 196.0), (middle + 16, -hy + 40, 60.0), (middle, -hy - 26, 150.0), (middle, -hy - 300, 0.0)]))
        #: where the room's lamp and the window's stand and shine to: a piece carries them, and a floor sets the lamps
        self.lit = spot
        if kit and not parts.LIGHT[0]:
            inside = kit.lamp(Vector(spot[0]), Vector(spot[1]), 26, WINDOW[0], (0.66, 0.82, 1.0))
            outside = kit.lamp(Vector(spot[2]), Vector(spot[3]), 60, WINDOW[1], (0.62, 0.80, 1.0))
            inside.name, outside.name = "room's light", "window light"

    def chapel(self):
        """Stone below, shakes above; its door looks at the city, and a tall crooked spire stands over it."""
        rng = self.rng
        stone, top, wood, mortar = things.Stones(self.seed + 1), Heap(grain=True), Heap(grain=True), Heap()
        # THE WALLS HAVE DICE OF THEIR OWN, so that a change to them moves no grave and no house; `spent` takes what they once drew from the common ones.
        spent, dice = Heap(), np.random.default_rng(self.seed + 4100)
        hx, hy, walls, roof = 820.0, 430.0, 520.0, 640.0
        x, y = CHAPEL

        def wall(a, b, high, skip=(), fine=False):
            a, b = np.asarray(a, float), np.asarray(b, float)
            long = np.linalg.norm(b - a)
            way, z, out = (b - a) / long, 0.0, []
            while z < (high if not callable(high) else walls + roof):
                h = rng.uniform(24, 40)
                s = -rng.uniform(0, 40)
                while s < long:
                    w = rng.uniform(38, 82)
                    m, top_ = min(max(s + w / 2, 0), long), high(s + w / 2) if callable(high) else high
                    if z + h * 0.6 < top_ and not any(u0 < m < u1 and z + h / 2 < z1 - 0.9 * abs(m - (u0 + u1) / 2) for u0, u1, z1 in skip):
                        out.append((m, z + h / 2, w / 2 - 1.2, h / 2 - 1.2))
                    s += w
                z += h
            m, z, w, h = np.array(out).T
            n = len(m)
            q = a + m[:, None] * way
            blocks(spent, "wall stone", rng, np.c_[q, z], np.c_[w, rng.uniform(33, 41, n), h], turns(rng.normal(0, 0.012, n), rng.normal(0, 0.012, n), np.full(n, np.arctan2(way[1], way[0]))), 3.5, 2.6, 4)
            things.masonry(stone, mortar, dice, a, b, high, walls + roof, skip, fine)

        gable = lambda s: walls + roof * (1 - np.abs(s / (2 * hy) - 0.5) * 2)  # noqa: E731
        side = [(k - 45, k + 45, 400) for k in (330, 700, 1070, 1400)]
        wall((hx, -hy), (hx, hy), gable)
        wall((-hx, -hy), (hx, -hy), walls, side)
        wall((hx, hy), (-hx, hy), walls, side)
        wall((-hx, hy), (-hx, -hy), gable, [(hy - 95, hy + 95, 330)])
        for k in (-1, 1):
            # THE NAVE'S ROOF HAS FALLEN IN: a ring of shakes along the eaves and at both ends, the rafters bare.
            self.roof_side(top, 2 * hx, hy, walls, roof, k, (0.55, 40.0), 6, lambda m, part, k=k: np.abs(m - 90 * k) < 640 * (0.94 - 0.55 * part) + 90 * noise(np.c_[m, np.full(len(m), 330 * part), np.full(len(m), 77.0 * k)], 110, 15))
            for u in np.linspace(-hx + 60, hx - 60, 13):
                short = rng.uniform(0.35, 1.0) if abs(u) < 600 else 1.0
                beam(wood, rng, (u, k * (hy + 20), walls - 20), (u + rng.normal(0, 10), k * (hy + 20) * (1 - short), walls - 20 + (roof + 15) * short), 14, name="rafter")
            for u in (-620, -250, 120, 470, 800):
                blocks(stone, "buttress", rng, [(u, k * (hy + 62), 150), (u, k * (hy + 48), 370)], [(42, 66, 160), (36, 44, 95)], None, 6, 5, 6)
        # THE TOWER over the door.
        t = 270.0
        for a, b, hole in (((-hx - 2 * t, t), (-hx - 2 * t, -t), [(t - 100, t + 100, 350)]), ((-hx - 2 * t, -t), (-hx, -t), ()), ((-hx, t), (-hx - 2 * t, t), ())):
            wall(a, b, 1330.0, hole, bool(hole))
        wall((-hx, -t), (-hx, t), 1330.0, [(0, 2 * t, 700)])
        n = 8
        a = 2 * np.pi * (np.arange(n + 1) + 0.5) / n
        for i in range(n):
            for row in range(9):
                f0, f1 = row / 9, (row + 1.16) / 9
                r0, r1 = 350 * (1 - f0) ** 1.12 + 6, 350 * max(1 - f1, 0) ** 1.12 + 6
                p0, p1 = np.array((np.cos(a[i]), np.sin(a[i]))), np.array((np.cos(a[i + 1]), np.sin(a[i + 1])))
                z0, z1 = 1320 + 1150 * f0, 1320 + 1150 * f1
                for j in range(3):
                    u0, u1 = j / 3 + 0.01, (j + 1) / 3 - 0.01
                    if rng.random() < 0.05:
                        continue
                    ring = [(r0 + 5) * (p0 + (p1 - p0) * u) for u in (u0, u1)] + [r1 * (p0 + (p1 - p0) * u) for u in (u1, u0)]
                    outer = np.array([(*ring[0], z0), (*ring[1], z0), (*ring[2], z1), (*ring[3], z1)])
                    inner = outer * (0.97, 0.97, 1) - (0, 0, 3)
                    top.add("spire shake", np.vstack((outer, inner)) + (-hx - t, 0, 0), np.array([(0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)]), rng.random())
        # Broad steps down to the road, the lowest one 5 cm and more above the mud along its whole length.
        for k in range(5):
            if k == 3:
                own = np.random.default_rng(self.seed + 4200)
                wide = np.linspace(-1, 1, 5)[:4]
                blocks(stone, "step", own, np.c_[np.full(4, -hx - 2 * t - 190), wide * 260, (-47.0, -48.0, -47.0, -42.0)], (27, 71, 14), turns(own.normal(0, 0.02, 4), own.normal(0, 0.02, 4), np.zeros(4)), 3, 3, 6)
            blocks(stone if k < 3 else spent, "step", rng, np.c_[np.full(5, -hx - 2 * t - 52 - 46 * k), np.linspace(-1, 1, 5) * (170 + 30 * k), 8.0 - 19 * k - 6.0 * (1 - np.abs(np.linspace(-1, 1, 5)))], (27, 47 + 8 * k, 14), turns(rng.normal(0, 0.02, 5), rng.normal(0, 0.02, 5), np.zeros(5)), 3, 3, 6)
        # ONE LEAF OF THE DOOR hangs by its lower hinge, the other lies on the steps in two pieces.
        out_ = -hx - 2 * t - 30
        planks(wood, "door leaf", rng, (out_ - 34, -112, 128), (46, 3.4, 122), turns(np.array([0.10]), np.array([0.13]), np.array([-2.5]))[0], 5, 0, 0.8, 0.16)
        planks(wood, "door leaf", rng, (out_ - 92, 66, 14), (47, 74, 3.4), turns(np.array([0.06]), np.array([-0.30]), np.array([0.5]))[0], 5, 1, 0.8, 0.12)
        planks(wood, "door leaf", rng, (out_ - 246, 130, -54.5), (40, 44, 3.4), (turns(np.array([0.038]), np.array([-0.146]), np.zeros(1)) @ turns(np.zeros(1), np.zeros(1), np.array([1.2])))[0], 4, 1, 0.8, 0.12)
        # THE SILL closes the way between the steps and the flags, worn in two halves.
        own = np.random.default_rng(self.seed + 4400)
        blocks(stone, "sill", own, [(-hx - 2 * t - 12, -61, 4.5), (-hx - 2 * t - 12, 44, 3.5)], [(14.5, 43, 9), (14.5, 61, 9)], turns(own.normal(0, 0.012, 2), own.normal(0, 0.012, 2), np.zeros(2)), 3, 2.4, 6)
        # INSIDE THE DOOR: flags, and the ends of the pews on both sides of the way.
        blocks(stone, "flag", rng, [(-hx - 2 * t + 45 + 92 * i + rng.normal(0, 2), -138 + 92 * j, 3 + rng.normal(0, 0.8)) for i in range(5) for j in range(4)], (44.5, 44.5, 6), None, 2.5, 2.0, 6)
        for i in range(4):
            for s in (-1, 1):
                u, wag = -hx - 2 * t + 92 + 88 * i, turns(np.zeros(1), np.zeros(1), rng.normal(0, 0.07 if i else 0.16, 1))[0]
                blocks(wood, "pew's end", rng, (u, s * 66, 56), (25, 3.6, 48), wag[None], 3.0, 1.0, 6)
                planks(wood, "pew's seat", rng, (u - 3, s * 142, 50), (19, 76, 2.4), wag, 2, 0)
                planks(wood, "pew's back", rng, (u + 21, s * 142, 78), (2.2, 76, 24), wag, 3, 2)
        turn = np.radians(90 - 6)
        c, s = np.cos(turn), np.sin(turn)
        base = float(self.z(CHAPEL)) - 30

        def move(p):
            # THE SPIRE BENDS to one side, more and more towards its tip.
            bend = (np.clip(p[:, 2] - 1300, 0, None) / 1170) ** 1.7
            q = np.c_[p[:, 0] - 40 * bend, p[:, 1] - 165 * bend, p[:, 2] - 15 * bend]
            return np.c_[100 * x + c * q[:, 0] - s * q[:, 1], 100 * y + s * q[:, 0] + c * q[:, 1], base + q[:, 2]]

        for name, small in (("stone", stone), ("mortar", mortar), ("roof", top), ("wood", wood)):
            if small.count:
                pour(self.heap(name), small, move)
        door = move(np.array([(-hx - 1.2 * t, 0, 190.0), (-hx - 5 * t, 0, 0.0)]))
        if kit and not parts.LIGHT[0]:
            kit.lamp(Vector(door[0]), Vector(door[1]), 130, NAVE, (0.60, 0.79, 1.0))
        self.door = door

    # graves --------------------------------------------------------------------------------------------------------------------------

    def stones(self):
        rng = self.rng
        for x, y, _, kind, size, lean in self.graves:
            wide, high, thick = 34 * size, 118 * size, 8.5
            t = np.linspace(0, 1, 13)
            if kind == 0:
                top = np.c_[wide * np.cos(np.pi * t), high - wide * 0.8 + wide * 0.8 * np.sin(np.pi * t)]
            elif kind == 1:
                top = np.c_[wide * (1 - 2 * t), high * (0.80 + 0.22 * (1 - np.abs(1 - 2 * t)))]
            elif kind == 2:
                top = np.c_[wide * (1 - 2 * t), high * (0.62 + 0.16 * np.interp(t, np.linspace(0, 1, 7), rng.uniform(-1, 1, 7)) + 0.16 * t)]
            turn = turns(np.array([lean]), np.array([rng.normal(0, 0.07)]), np.array([CITY + np.pi / 2 + rng.normal(0, 0.035)]))[0]
            foot = self.at(x, y, -14)
            if kind == 3:
                things.grave_board(self, foot, turn, size, high * 0.92)
                continue
            if kind == 4:
                things.grave_post(self, foot, turn, high * 1.05)
                continue
            line = np.vstack(((wide, 0), top, (-wide, 0)))
            line[1:-1] += rng.normal(0, 0.9, (13, 2))
            line[:, 0] = np.maximum(np.minimum.accumulate(line[:, 0]), -wide)
            n = len(line)
            inner = line * (0.93, 0.985)
            p = np.vstack((np.c_[inner[:, 0], np.full(n, -thick), inner[:, 1]], np.c_[line[:, 0], np.full(n, -thick + 2.5), line[:, 1]], np.c_[line[:, 0], np.full(n, thick), line[:, 1]]))
            f = [(k * n + i, k * n + i + 1, (k + 1) * n + i + 1, (k + 1) * n + i) for k in (0, 1) for i in range(n - 1)]
            f = [(b, a, d, e) for a, b, e, d in f]
            # BOTH FACES go straight down from each point of the top, so that a broken top leaves no hole.
            p = np.vstack((p, p[1:n - 1] * (1, 1, 0), p[2 * n + 1:3 * n - 1] * (1, 1, 0)))
            f += [(i, i + 1, 3 * n + i, 3 * n + i - 1) for i in range(1, n - 2)] + [(2 * n + i + 1, 2 * n + i, 4 * n - 3 + i, 4 * n - 2 + i) for i in range(1, n - 2)]
            self.heap("grave").frame = turn
            self.heap("grave").add("gravestone", p @ turn.T + foot, np.array(f), rng.random())
            # WORDS ONCE: shallow, worn, half of them gone, and on many stones none.
            if rng.random() < 0.45:
                continue
            words = []
            for row in range(rng.integers(3, 7)):
                u, end = -wide * rng.uniform(0.35, 0.66), wide * rng.uniform(0.35, 0.66)
                while u < end:
                    w = rng.uniform(1.6, 5.0)
                    if rng.random() < 0.48:
                        words.append((u + w / 2, high * 0.72 - 6.4 * row + rng.normal(0, 0.3), w / 2))
                    u += w + 1.5
            if words:
                u, z, w = np.array(words).T
                # WHAT STOOD ON THE BROKEN PART went with it: such a word lies inside the stone, where nobody sees it.
                edge = np.min([np.interp(u + k * w, inner[-2:0:-1, 0], inner[-2:0:-1, 1]) for k in (-1, 0, 1)], 0)
                there = z + 2.0 < edge
                z = np.where(there, z, 0.3 * high)
                blocks(self.heap("carved"), "letters", rng, foot + np.c_[u, np.where(there, -thick + 0.05, 0.0), z] @ turn.T, np.c_[w, np.full(len(u), 0.2), rng.uniform(0.35, 0.7, len(u))], np.repeat(turn[None], len(u), 0), 0, 0, 1)

    def coffin(self, place, turn, lid=0.0, size=None, missing=0.0):
        """Of planks: two boards high all round, a bottom, and a lid of three that may have slid aside by `lid` cm (None: there is none)."""
        things.coffin(self, np.asarray(place, float), turn, lid, size, missing)

    def shed(self, half=680.0, where=None):
        """An open shed: a roof of a few last boards on posts, and coffins in rows under it and before it. `half` is half its length in cm."""
        rng, wood = self.rng, self.heap("wood")
        x, y, turn = where or SHED
        a = np.radians(turn)
        own = turns(np.zeros(1), np.zeros(1), np.array([a]))[0]

        def at(u, v, up=0.0):
            q = own @ (u, v, 0.0)
            return np.array((100 * x + q[0], 100 * y + q[1], float(self.z((x + q[0] / 100, y + q[1] / 100))) + up))

        for u in np.linspace(-half + 60, half - 60, max(2, round(half / 205) + 1)):
            for v, high in ((-240, 250), (240, 330)):
                beam(wood, rng, at(u, v, -20), at(u + rng.normal(0, 14), v + rng.normal(0, 10), high), 19, name="post")
            beam(wood, rng, at(u, -300, 238), at(u, 300, 345), 15, name="rafter")
        for v, high in ((-240, 256), (0, 300), (240, 340)):
            beam(wood, rng, at(-half, v, high), at(half + 10, v, high + rng.normal(0, 8)), 12, name="purlin")
        there = [u for u in np.arange(-half, half + 10, 27) if rng.random() < 0.40 and not -0.49 * half < u < 0.09 * half]
        for u in there:
            beam(self.heap("roof"), rng, at(u, -330, 252), at(u + rng.normal(0, 6), 330, 368), 25, 3, name="roof board")
        # NO TWO ALIKE and none in line with the next: whoever needed the space pushed the others aside.
        for row, v in enumerate((-590, -140, 135)):
            u = 50.0 - half
            while u < half - 40:
                size = things.a_size(rng)
                turned = own @ turns(np.zeros(1), np.zeros(1), np.array([np.pi / 2 + rng.normal(0, 0.24) + (np.pi if rng.random() < 0.3 else 0)]))[0]
                if rng.random() > (0.24 if row == 0 else 0.10):
                    lid = rng.choice((0.0, 26.0, -30.0, None), p=(0.46, 0.16, 0.10, 0.28))
                    where = at(u + rng.normal(0, 9), v + rng.normal(0, 34), 2)
                    self.coffin(where, turned, lid, size)
                    if lid is None and rng.random() < 0.6:
                        # GRAVE LINEN hangs over the edge.
                        s = rng.choice((-1, 1))
                        ends = [where + turned @ np.array((q * size[0], s * 32.5 * size[1], 39.0 * size[2])) for q in ((-46, -4) if s > 0 else (-4, -46))]
                        things.hung(self, *ends, 34 * size[2] + rng.uniform(0, 14), 46)
                    elif lid == 0.0 and row == 2 and rng.random() < 0.7:
                        self.coffin(at(u + rng.normal(0, 12), v, 2 + 47 * size[2]), own @ turns(np.zeros(1), np.zeros(1), np.array([np.pi / 2 + rng.normal(0, 0.3)]))[0], rng.choice((0.0, 30.0)), things.a_size(rng))
                u += 88 + 44 * size[1] + rng.uniform(-6, 26)
        for u, tip in ((-half - 10, 0.24), (half + 20, -0.30)):
            # ONE STANDS leaning at each end of the shed.
            stands = own @ turns(np.array([0.0]), np.array([np.pi / 2 - 0.24]), np.array([0.0]))[0]
            self.coffin(at(u, 150 + 400 * tip, 96), stands if u > 0 else flat(np.pi) @ stands, 0.0, things.a_size(rng))

    def carts(self, places=((-19.6, -5.0, 100), (-20.4, -10.3, 97), (3.6, 2.6, 104), (4.4, -3.0, 98)), first=0):
        """Four carts in a line beside the road, each with coffins across it, their shafts towards the city."""
        rng = self.rng
        for k, (x, y, turn) in enumerate(places, first):
            a = np.radians(turn)
            own = turns(np.array([rng.normal(0, 0.02)]), np.array([0.05]), np.array([a]))[0]
            foot = self.at(x, y, 72)
            wood = self.heap("wood")
            planks(wood, "cart floor", rng, foot, (165, 78, 3.5), own, 7, 1)
            for v in (-80, 80):
                beam(wood, rng, foot + own @ (-170, v, 14), foot + own @ (172, v, 14), 8, 22, name="cart side")
                beam(wood, rng, foot + own @ (-150, v * 0.5, -5), foot + own @ (-395, v * 0.5, -62), 9, name="shaft")
                wheel(wood, self.heap("iron"), rng, foot + own @ (20, v * 1.22, -14), own @ turns(np.array([np.pi / 2]), np.zeros(1), np.zeros(1))[0], 52)
            across = own @ turns(np.zeros(1), np.zeros(1), np.array([np.pi / 2]))[0]
            for i, u in enumerate((-118, -40, 38, 116)):
                self.coffin(foot + own @ (u, 0, 6), across, 0.0)
                if i in (1, 2) and k % 2 == 0:
                    self.coffin(foot + own @ (u + 8, 4, 54), across, 0.0)

    # things --------------------------------------------------------------------------------------------------------------------------

    def well(self, where=None):
        rng = self.rng
        x, y = WELL if where is None else where
        foot = self.at(x, y)
        for row in range(5):
            n = 15
            a = 2 * np.pi * (np.arange(n) + 0.5 * (row % 2)) / n + rng.normal(0, 0.02, n)
            r = 92 + rng.normal(0, 2, n)
            blocks(self.heap("stone"), "well stone", rng, foot + np.c_[r * np.cos(a), r * np.sin(a), np.full(n, -4.0 + 19 * row)], (21, 17, 9.4), turns(0 * a, 0 * a, a + np.pi / 2), 4, 3, 4)
        tube(self.heap("dark"), "well water", rng, foot + np.array([(0, 0, 10), (0, 0, 22)]), np.array((80.0, 80.0)), 20)
        for u in (-1, 1):
            beam(self.heap("wood"), rng, foot + (u * 104, 0, -10), foot + (u * 100, 4, 232), 15, name="well post")
        beam(self.heap("wood"), rng, foot + (-120, 2, 190), foot + (122, 4, 194), 13, name="well roller")
        for k in (-1, 1):
            turn = turns(np.array([-k * 0.72]), np.zeros(1), np.zeros(1))[0]
            planks(self.heap("roof"), "well roof", rng, foot + (0, k * 46, 262), (140, 62, 2.2), turn, 11, 0, 0.8, 0.14)

    def fence(self, line):
        """Two rails on crooked posts, broken here and there."""
        rng, wood = self.rng, self.heap("wood")
        far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
        q = np.stack([np.interp(np.arange(0, far[-1], 2.1), far, np.asarray(line)[:, i]) for i in (0, 1)], 1)
        q += rng.normal(0, 0.10, q.shape)
        feet = np.array([self.at(*p) for p in q])
        lean = rng.normal(0, 9, (len(q), 2))
        for p, d in zip(feet, lean, strict=True):
            beam(wood, rng, p - (0, 0, 25), p + (*d, rng.uniform(98, 124)), 10, name="fence post")
        for a, b, d, e in zip(feet, feet[1:], lean, lean[1:], strict=False):
            for high in (48, 88):
                if rng.random() < 0.86:
                    drop = -high * 0.9 if rng.random() < 0.09 else 0
                    beam(wood, rng, a + (*(d * high / 110), high), b + (*(e * high / 110), high + drop), 9, 5, name="fence rail")

    def light_tree(self, place, size, spread=1.0, far=False, thick=44.0, roots=0, grown=False):
        """The same tree for the game, about 900 triangles: trunk and boughs round, twigs as flat strips that look up; `far` leaves the thinnest
        out. `thick` is the trunk's radius in cm before it widens at the foot; `roots` lie round the foot, so many. `grown`: an old
        tree with MANY BRANCHES, as December's: its boughs are round one split further, and its twigs split once more, in threes, and
        are half as wide again; ITS TRUNK FORKS LOW, at two thirds of the height the thin tree's does, and its boughs are as long as
        if it had not."""
        round_to, deep = (2 if far else 3) + bool(grown), 4 + bool(grown and not far)
        rng, bark = self.rng, self.heap("bark")

        def grow(at, way, long, r, depth):
            n = 4 if depth else 6
            points, d = [at], way / np.linalg.norm(way)
            own = long * (0.66 if grown and not depth else 1.0)
            for _ in range(n - 1):
                d = d + rng.normal(0, 0.20 + 0.04 * depth, 3) + (0, 0, 0.06 if depth < 3 else 0.0)
                d /= np.linalg.norm(d)
                if grown and d[2] < -0.12:
                    # NO BOUGH OF A GROWN TREE HANGS DOWN to where one walks: it runs level at the lowest.
                    d = np.array((d[0], d[1], -0.12)) / np.linalg.norm((d[0], d[1], -0.12))
                points.append(points[-1] + d * own / (n - 1))
            points = np.array(points)
            t = np.linspace(0, 1, n)
            radii = r * (1 - 0.42 * t if depth < 4 else 1 - 0.85 * t)
            if not depth:
                radii = radii * (1 + (0.35 if roots else 0.95) * np.exp(-t * 9))
            if depth < round_to:
                tube(bark, "tree", rng, points[:: 1 if depth < 3 else 3], radii[:: 1 if depth < 3 else 3], (12, 8, 8, 4)[depth])
            elif depth < 4 or not far:
                # A TWIG is a strip of four triangles, its flat side up, where the game's camera is.
                ridge = points[[0, 2, 3]]
                side = np.cross(ridge[-1] - ridge[0], (0, 0, 1.0))
                side = side / max(np.linalg.norm(side), 1e-6) * np.array((1.6, 1.0, 0.4))[:, None] * max(radii[0], 1.2) * (1.5 if grown else 1.0)
                bark.add("twig", np.vstack((ridge - side, ridge + side)), np.array([(0, 1, 4, 3), (1, 2, 5, 4)]), rng.random())
            if depth == deep:
                return
            for k in range((3, 3, 3, 3, 3 if grown else 2)[depth]):
                # A GROWN TREE'S BOUGHS leave its trunk in its upper third: lower, they would hang where one walks.
                j = n - 1 if k == 0 else rng.integers(n - 2 if grown and not depth else n // 2, n)
                turn = rng.normal(0, 1, 3)
                turn -= d * (turn @ d)
                turn /= np.linalg.norm(turn)
                open_ = rng.uniform(0.35, 0.62) if k == 0 else rng.uniform(0.65, 1.15)
                grow(points[j], d * np.cos(open_) + turn * np.sin(open_) * spread, long * rng.uniform(0.60, 0.80) * (0.75 if not depth else 1), radii[j] * (0.86 if k == 0 else rng.uniform(0.5, 0.72)), depth + 1)

        grow(np.asarray(place, float) - (0, 0, 30), np.array((rng.normal(0, 0.12), rng.normal(0, 0.12), 1.0)), 640 * size, thick * size, 0)
        for a in np.linspace(0, 2 * np.pi, roots, endpoint=False) + rng.uniform(0, 6):
            # A ROOT leaves the foot, runs over the ground and goes under.
            a, long = a + rng.normal(0, 0.3), rng.uniform(55, 110) * size
            out = np.array((np.cos(a), np.sin(a), 0.0))
            line = np.asarray(place, float) + np.array([out * 0.5 * thick + (0, 0, 34), out * (thick + 0.45 * long) + (0, 0, 7), out * (thick + long) - (0, 0, 7)])
            tube(bark, "tree", rng, line, thick * size * np.array((0.55, 0.30, 0.10)), 4)

    def tree(self, place, size, spread=1.0):
        """A bare old beech: the trunk splits, and every branch splits again."""
        rng, bark = self.rng, self.heap("bark")

        def grow(at, way, long, r, depth):
            n = 6 if depth else 9
            points, d = [at], way / np.linalg.norm(way)
            for _ in range(n - 1):
                d = d + rng.normal(0, 0.16 + 0.03 * depth, 3) + (0, 0, 0.05 if depth < 3 else 0.0)
                d /= np.linalg.norm(d)
                points.append(points[-1] + d * long / (n - 1))
            points = np.array(points)
            t = np.linspace(0, 1, n)
            radii = r * (1 - 0.42 * t if depth < 4 else 1 - 0.85 * t)
            if not depth:
                radii = radii * (1 + 0.95 * np.exp(-t * 9))
            tube(bark, "tree", rng, points, radii, (12, 9, 7, 5, 4, 4)[depth] // 2 * 2)
            if depth == 5:
                return
            for k in range((3, 3, 3, 3, 2)[depth]):
                j = n - 1 if k == 0 else rng.integers(n // 2, n)
                turn = rng.normal(0, 1, 3)
                turn -= d * (turn @ d)
                turn /= np.linalg.norm(turn)
                open_ = rng.uniform(0.35, 0.62) if k == 0 else rng.uniform(0.65, 1.15)
                grow(points[j], d * np.cos(open_) + turn * np.sin(open_) * spread, long * rng.uniform(0.60, 0.80) * (0.75 if not depth else 1), radii[j] * (0.86 if k == 0 else rng.uniform(0.5, 0.72)), depth + 1)

        grow(np.asarray(place, float) - (0, 0, 30), np.array((rng.normal(0, 0.12), rng.normal(0, 0.12), 1.0)), 640 * size, 44 * size, 0)

    def trees(self):
        rng, count = self.rng, 0
        for x, y, size in ((-27, 11.5, 1.1), (15.5, 27.5, 1.25), (-10.5, 30.5, 0.9), (31, 35, 1.0), (-24, 66, 1.2), (30, 66, 1.15)):
            self.tree(self.at(x, y), size)
        for a in np.linspace(0, 2 * np.pi, 58, endpoint=False):
            a += rng.normal(0, 0.04)
            # The near side stays open: one looks in over fences and low things.
            if -2.62 < np.arctan2(np.sin(a), np.cos(a)) < -0.52:
                continue
            way = np.array((np.cos(a), np.sin(a)))
            r = np.arange(25, 110, 0.5)
            edge = r[np.argmin(np.abs(self.rim(np.array((1.0, 33.0)) + r[:, None] * way)))]
            for back in (rng.uniform(-3, 1.0), rng.uniform(4, 10), rng.uniform(13, 27)):
                p = np.array((1.0, 33.0)) + (edge + back) * way
                if self.near_house(p) > 2.5 and np.linalg.norm(p - CHAPEL) > 15 and rng.random() < 0.86:
                    self.tree(self.at(*p), rng.uniform(0.75, 1.35))
                    count += 1
        say(count + 6, "trees")

    def whole_ground(self, p):
        """Whether nobody has dug at these places."""
        out = np.ones(len(p), bool)
        for x, y, opened, *_ in self.graves:
            if opened:
                q = p - (x, y) - 1.2 * np.array((np.cos(CITY), np.sin(CITY)))
                out &= np.linalg.norm(q / (1.35, 1.6), axis=1) > 1
        for x, y, *_ in DUG:
            out &= np.linalg.norm(p - (x, y), axis=1) > 1.5
        return out

    def growth(self):
        """Dead grass: along fences, walls and stones, and in tufts on the open ground."""
        rng = self.rng
        p = rng.uniform((-50, -20), (52, 86), (26000, 2))
        rim, road, home = self.rim(p), to_line(p, ROAD), self.near_house(p)
        keep = (rim > 0.3) & (road > 3.6) & (home > 0.2) & (np.linalg.norm(p - CHAPEL, axis=1) > 5)
        thick = noise(np.c_[p, 0 * road], 6.0, 21)
        keep &= rng.random(len(p)) < np.clip(0.16 + 0.55 * thick + 0.5 * np.exp(-home / 0.9) + 0.35 * np.exp(-np.abs(rim) / 2.5), 0.02, 0.9)
        p = p[keep & self.whole_ground(p)]
        grass(self.heap("grass"), rng, np.c_[p * 100, self.z(p) - 2], rng.uniform(16, 46, len(p)), 14, 11)
        say(len(p), "tufts of grass")

    def rubble(self):
        rng = self.rng
        p = rng.uniform((-50, -20), (52, 86), (9000, 2))
        p = p[(self.rim(p) > -1) & (self.near_house(p) > 0.2) & (to_line(p, ROAD) > 1.2) & self.whole_ground(p)]
        size = rng.lognormal(1.05, 0.62, len(p)).clip(1.2, 17)
        # HALF IN THE EARTH, not laid on it.
        things.rocks(self.heap("pebble"), "stone", rng, np.c_[p * 100, self.z(p) + size * 0.05], size, 4, 0.62, 13)

    def mist(self):
        """It lies where the land ends, and in thin sheets between the graves."""
        n = 150
        s, t = np.meshgrid(np.linspace(-1, 1, n), np.linspace(-1, 1, n), indexing="ij")
        i = np.arange((n - 1) * n).reshape(n - 1, n)[:, :-1].ravel()
        faces = np.stack((i, i + n, i + n + 1, i + 1), 1)

        def sheet(name, material, p, edge):
            thing = looks.fast_mesh(name, p, faces, material, 0, edge=edge, lit=np.zeros(len(p)))
            thing.visible_shadow = False

        # ROUND AND FADING for half its width, so that no picture shows where it ends.
        q = np.stack((230 * s, 60 + 230 * t), -1)
        out, ends = -self.rim(q), smooth((1 - np.hypot(s, t)) / 0.55)
        for k, up in enumerate((-620, -520, -430, -345, -265, -190, -120, -55, 10, 80)):
            # THE HIGHER A SHEET, the farther out it begins, so that it never lies on the land.
            p = np.concatenate((q * 100, np.full((n, n, 1), float(up))), -1)
            p[..., 2] += 60 * noise((p * (1, 1, 0)).reshape(-1, 3), 1400, k).reshape(n, n)
            material = looks.smoke(f"deep_mist_{k}", 0.36, tuple(np.array((0.052, 0.059, 0.067)) * (1 + 0.05 * k)), 1500, 5.0 * k, 1.0, (0.26, 0.62))
            sheet("mist", material, p.reshape(-1, 3), (np.clip((out - 1 - 0.008 * (up + 620)) / 9, 0, 1) * ends).ravel())
        for k, (x, y, wide, deep) in enumerate(((-12, 40, 17, 8), (20, 42, 18, 8), (20, 52, 15, 7), (-14, 52, 15, 7), (30, 12, 13, 7), (-36, 26, 12, 9))):
            for layer, up in enumerate((26, 62)):
                p = np.stack((x + wide * s + 2 * layer, y + deep * t), -1)
                material = looks.smoke(f"low_mist_{k}_{layer}", 0.12, (0.080, 0.090, 0.102), 420, 3.0 * k + layer, 1.0, (0.40, 0.72))
                sheet("mist", material, np.concatenate((p * 100, self.z(p)[..., None] * 0 + np.median(self.z(p)) + up), -1).reshape(-1, 3), (np.clip(1 - np.hypot(s, t), 0, 1) ** 0.8).ravel())

    def finish(self):
        for name, heap in self.heaps.items():
            if not heap.count:
                continue
            corners, faces, tone = heap.all()
            thing = looks.fast_mesh(name, corners, faces, self.materials.get(name) or self.materials["wood"], 0 if name == "grass" else 45, tone=tone)
            if heap.grain is not None and sum(map(len, heap.grain)) == len(corners):
                thing.data.attributes.new("grain", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", np.vstack(heap.grain).astype(np.float32).ravel())
            if isinstance(heap, things.Stones):
                thing.data.attributes.new("crack", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", np.vstack(heap.crack).ravel())
                say(heap.cracked, "cracked stones of", name)
        say("made", sum(h.count for h in self.heaps.values()), "corner points")


# what the light ground has in place of fine shapes -------------------------------------------------------------------------------------

def lane(p):
    """For places in metres: how far from the road's middle line, how far along it and how far to its side."""
    near = np.full(len(p), np.inf)
    along, across = np.zeros(len(p)), np.zeros(len(p))
    far = 0.0
    for q0, q1 in zip(ROAD, ROAD[1:], strict=False):
        long = np.linalg.norm(q1 - q0)
        d = (q1 - q0) / long
        t = np.clip((p - q0) @ d, 0, long)
        off = p - q0 - t[:, None] * d
        r = np.linalg.norm(off, axis=1)
        new = r < near
        near[new], along[new], across[new] = r[new], far + t[new], (off[:, 1] * d[0] - off[:, 0] * d[1])[new]
        far += long
    return near, along, across


def laid(thing, name, at):
    """Gives a mesh a layer of places on a picture, one for each of its points."""
    loops = np.empty(len(thing.data.loops), np.int32)
    thing.data.loops.foreach_get("vertex_index", loops)
    thing.data.uv_layers.new(name=name).uv.foreach_set("vector", np.asarray(at, np.float32)[loops].ravel())


def as_image(name, *layers):
    """Up to three grids (first index along the picture's width) as one picture of numbers for a surface."""
    wide, high = layers[0].shape
    image = bpy.data.images.new(name, wide, high, alpha=False, float_buffer=True, is_data=True)
    full = np.zeros((high, wide, 4), np.float32)
    for k, layer in enumerate(layers):
        full[..., k] = layer.T
    full[..., 3] = 1
    image.pixels.foreach_set(full.ravel())
    image.pack()
    return image


def shown(n, image, layer):
    """The three numbers of a picture at a mesh's layer of places."""
    place, node, apart = (n.tree.nodes.new(f"ShaderNode{k}") for k in ("UVMap", "TexImage", "SeparateColor"))
    place.uv_map, node.image, node.interpolation = layer, image, "Cubic"
    n.tree.links.new(place.outputs[0], node.inputs["Vector"])
    n.tree.links.new(node.outputs["Color"], apart.inputs[0])
    return apart.outputs[0], apart.outputs[1], apart.outputs[2]


def print_marks():
    """The surface of a mark: dark pressed earth, seen only where the foot or the hand was."""
    n = kit.Nodes("village_prints")
    deep, _, _ = shown(n, as_image("village_prints", things.print_picture()), "UVMap")
    n.set(Base_Color=(0.006, 0.0055, 0.005), Roughness=0.9, Alpha=n.math("MULTIPLY", n.fit(deep, 0.02, 0.20), 0.96), Normal=n.bump(n.math("MULTIPLY", deep, -4.2), 1.0))
    return n.material


# surfaces --------------------------------------------------------------------------------------------------------------------------


def ground(light=False):
    """Black earth, dead turf and dirty frost. `light`: the road's ruts, clods and water come from its picture."""
    n = kit.Nodes("village_ground")
    way, fresh, frost, pit, press, water = (n.layer(k) for k in ("way", "fresh", "frost", "pit", "press", "water"))
    if light:
        on = n.layer("on")
        high, dark, wet = shown(n, as_image("village_road", *things.road_picture()), "lane")
        pit, water = n.math("MAXIMUM", pit, n.math("MULTIPLY", dark, n.math("MULTIPLY", on, 1.3))), n.math("MAXIMUM", water, n.math("MULTIPLY", wet, on))
    wide, middle, fine, grit = n.noise(240, 5, 0.62), n.noise(42, 6, 0.68), n.noise(6.5, 6, 0.72), n.noise(1.6, 4, 0.7)
    turf = n.mix((0.040, 0.037, 0.031), (0.128, 0.117, 0.095), n.math("ADD", n.fit(middle, 0.33, 0.67, 0, 0.6), n.fit(fine, 0.35, 0.65, -0.1, 0.45)))
    road = n.mix((0.046, 0.042, 0.038), (0.112, 0.104, 0.094), n.math("ADD", n.fit(wide, 0.35, 0.65, 0, 0.4), n.fit(fine, 0.35, 0.65, 0, 0.5)))
    colour = n.mix(turf, road, way)
    colour = n.mix(colour, n.mix((0.020, 0.0145, 0.0100), (0.074, 0.054, 0.038), n.fit(fine, 0.34, 0.68)), n.math("MULTIPLY", fresh, 0.95))
    colour = n.mix(colour, (0.020, 0.018, 0.016), n.math("MULTIPLY", press, 0.62))
    # FROST lies in patches, thick on what stands up and torn at its rim.
    share = n.fit(n.math("ADD", frost, n.math("ADD", n.fit(middle, 0.3, 0.7, -0.26, 0.26), n.fit(fine, 0.3, 0.7, -0.30, 0.30))), 0.30, 1.35)
    colour = n.mix(colour, n.mix((0.120, 0.125, 0.128), (0.255, 0.265, 0.273), n.fit(grit, 0.35, 0.65)), n.math("MULTIPLY", share, 0.80))
    colour = n.mix(colour, (0.0045, 0.0040, 0.0036), n.math("MULTIPLY", pit, 0.70))
    colour = n.mix(colour, (0.006, 0.006, 0.007), n.math("MULTIPLY", water, 0.9))
    dry = n.math("SUBTRACT", 1.0, n.math("MULTIPLY", water, 0.62))
    rough = n.math("MULTIPLY", n.fit(share, 0, 1, 0.95, 0.62), dry)
    normal = n.bump(n.math("MULTIPLY", grit, dry), 0.4, n.bump(n.math("MULTIPLY", fine, dry), 1.9, n.bump(n.math("MULTIPLY", middle, dry), 3.2)))
    if light:
        # Thrown up earth has clods, and the road its picture's height in cm.
        normal = n.bump(n.math("MULTIPLY", high, on), 1.5, n.bump(n.math("MULTIPLY", n.math("MULTIPLY", fine, fresh), 3.0), 1.0, normal))
    n.set(Base_Color=colour, Roughness=rough, Normal=normal, Specular_IOR_Level=n.math("SUBTRACT", 0.4, n.math("MULTIPLY", water, 0.30)))
    return n.material


def frosted(material, most=0.65, size=60.0):
    """Dirty frost on everything that looks up."""
    n = kit.Nodes.__new__(kit.Nodes)
    n.material, n.tree = material, material.node_tree
    n.skin = next(x for x in n.tree.nodes if x.type == "BSDF_PRINCIPLED")
    socket = n.skin.inputs["Base Color"]
    before = socket.links[0].from_socket if socket.links else tuple(socket.default_value)[:3]
    split = n.tree.nodes.new("ShaderNodeSeparateXYZ")
    n.tree.links.new(n.tree.nodes.new("ShaderNodeNewGeometry").outputs["Normal"], split.inputs[0])
    share = n.math("MULTIPLY", n.fit(split.outputs[2], 0.25, 0.80), n.fit(n.math("ADD", looks.by_place(n, size, 6, 0.70), n.math("MULTIPLY", looks.by_place(n, 7, 5, 0.7), 0.35)), 0.56, 0.86))
    n.put(socket, n.mix(before, (0.300, 0.322, 0.345), n.math("MULTIPLY", share, most)))
    return material


def lichen(material, share=0.55):
    """Dry pale crusts on old stone, more towards the top."""
    n = kit.Nodes.__new__(kit.Nodes)
    n.material, n.tree = material, material.node_tree
    n.skin = next(x for x in n.tree.nodes if x.type == "BSDF_PRINCIPLED")
    socket = n.skin.inputs["Base Color"]
    before = socket.links[0].from_socket if socket.links else tuple(socket.default_value)[:3]
    spots = n.math("MULTIPLY", n.fit(looks.by_place(n, 9, 6, 0.72), 0.53, 0.60), n.fit(looks.by_place(n, 60, 3, 0.6), 0.42, 0.60))
    n.put(socket, n.mix(before, n.mix((0.150, 0.148, 0.098), (0.235, 0.232, 0.185), n.fit(looks.by_place(n, 2.2, 4, 0.7), 0.35, 0.65)), n.math("MULTIPLY", spots, share)))
    return material


def surfaces(light=False):
    grey = looks.wood("old_boards", (0.034, 0.031, 0.029), (0.118, 0.110, 0.102))
    roof = looks.wood("old_shakes", (0.026, 0.024, 0.023), (0.098, 0.093, 0.088))
    coffin = looks.wood("coffin_boards", (0.040, 0.034, 0.028), (0.135, 0.116, 0.094))
    stone = looks.stone("village_stone", (0.115, 0.114, 0.108), (0.285, 0.283, 0.270), lines=True)
    out = {"wood": frosted(grey, 0.40), "roof": frosted(roof, 0.62, 110), "coffin": frosted(coffin, 0.45), "stone": frosted(stone, 0.45), "mortar": looks.stone("old_lime", (0.088, 0.082, 0.070), (0.205, 0.194, 0.168), dirty=0.40, spots=0.35, reach=5.0, lines=True), "grave": frosted(lichen(looks.stone("grave_stone", (0.132, 0.127, 0.112), (0.300, 0.288, 0.257), lines=True)), 0.30), "carved": kit.plain("carved", (0.050, 0.048, 0.043), 0.95),
           "bark": frosted(looks.bark(), 0.45), "thorn": frosted(looks.bark(), 0.30), "pebble": looks.stone("pebble", (0.050, 0.047, 0.042), (0.150, 0.143, 0.130)), "rope": looks.rope(), "linen": looks.war_cloth("linen", dye=((0.155, 0.150, 0.139), (0.350, 0.341, 0.316))),
           "bone": looks.stone("old_bone", (0.205, 0.177, 0.124), (0.350, 0.315, 0.238), dirty=0.95, spots=0.2, reach=6.0), "grass": looks.dead_grass(), "clod": looks.stone("clod", (0.018, 0.013, 0.009), (0.070, 0.051, 0.036)), "root": kit.plain("root", (0.060, 0.043, 0.030), 0.9), "leather": kit.plain("leather", (0.075, 0.046, 0.028), 0.65), "ware": looks.stone("ware", (0.090, 0.074, 0.058), (0.210, 0.178, 0.142)),
           "iron": looks.steel("rusted", (0.030, 0.024, 0.019), (0.085, 0.062, 0.045), 0.8), "dark": kit.plain("dark", (0.003, 0.003, 0.004), 0.2), "ground": ground(light)}
    if light:
        out["prints"] = print_marks()
    return out


def light(clay):
    sun = bpy.data.lights.new("moon", "SUN")
    sun.angle, sun.energy, sun.color = np.radians(0.7), 3.0 if clay else 3.1, (1, 1, 1) if clay else (0.86, 0.93, 1.0)
    thing = bpy.data.objects.new("moon", sun)
    thing.rotation_euler = Vector(MOON).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(thing)
    world = bpy.data.worlds.new("world")
    world.use_nodes = True
    tree = world.node_tree
    sky, past, ray, both = (tree.nodes.new(f"ShaderNode{k}") for k in ("Background", "Background", "LightPath", "MixShader"))
    sky.inputs[0].default_value, sky.inputs[1].default_value = ((0.5, 0.5, 0.5, 1), 0.35) if clay else ((0.33, 0.385, 0.46, 1), 1.15)
    past.inputs[0].default_value = (0.047, 0.053, 0.060, 1)
    tree.links.new(ray.outputs["Is Camera Ray"], both.inputs[0])
    tree.links.new(sky.outputs[0], both.inputs[1])
    tree.links.new(past.outputs[0], both.inputs[2])
    tree.links.new(both.outputs[0], tree.nodes["World Output"].inputs[0])
    bpy.context.scene.world = world


def player(village, x, y, turn=170.0, file="C:/sp1_shots/person/person_stands.blend"):
    """The stand-in of the player, 1.8 m, made by another session for still pictures; at 180 degrees they look away from the camera."""
    with bpy.data.libraries.load(file, link=False) as (_, want):
        want.collections = ["person"]
    group = want.collections[0]
    bpy.context.scene.collection.children.link(group)
    bpy.context.view_layer.update()
    move = Matrix.Translation(village.at(x, y, 0)) @ Matrix.Rotation(np.radians(turn), 4, "Z")
    for thing in group.all_objects:
        thing.matrix_world = move @ thing.matrix_world


def prepare(village):
    """What Death makes ready against the city: few places, each with one purpose, 10 to 15 m apart."""
    for line in ([(-7.7, 13.6), (-7.5, 9.0), (-10.5, 8.0), (-15.8, 8.6)], [(-26, 40.0), (-15, 41.0), (-4.2, 41.2)], [(5.2, 41.2), (17, 41.4), (30, 40.5)], [(30.4, -7.5), (21.5, -7.2)], [(44, 14), (46, 22)]):
        village.fence(np.array(line, float))
    things.coffin_makers(village, 16.6, 10.6, np.radians(-14))
    # THIGH BONES stacked by the lit house's gable and by the barn, skulls on a wall beside the road.
    things.femur_stack(village, -6.2, 15.4, np.radians(9))
    things.femur_stack(village, -27.6, 15.6, np.radians(-18), 280)
    top = things.dry_wall(village, [(4.2, 21.5), (8.2, 21.0), (13.5, 21.4)], 72, 0.15)
    top = top[(top[:, 2] - village.z(top[:, :2] / 100)) > 50][::1]
    things.skulls(village, top - (0, 0, 2.5), CITY)
    things.washing_line(village, (-12.0, 25.5), (-5.6, 24.4))
    things.washing_line(village, (29.5, 13.0), (36.0, 14.6))
    a, b = village.at(-7.5, 9.4), village.at(-7.65, 12.6)
    things.hung(village, a + (0, 0, 94), b + (0, 0, 94), 78, 70)
    things.bell(village, -0.9, 9.2, np.radians(200))
    things.bell(village, 5.4, 39.6, np.radians(190))
    # TAKEN OUT OF THEIR EVENING, and nobody to be seen: supper before the lit house, a cradle, the washing, one shoe on the road, a bucket.
    things.evening_table(village, -11.4, 12.95, np.radians(12))
    things.cradle(village, -2.1, 11.0, np.radians(28))
    things.torn_washing(village, (2.0, 18.0), (6.6, 19.0))
    things.shoe(village, -5.35, 11.35, np.radians(200))
    things.bucket(village, 7.2, 23.9, np.radians(215))
    # COFFINS FROM THE SHED, set down before the chapel's steps.
    for x, y, turn, lid in ((9.7, 55.9, 74, 0.0), (10.9, 55.2, 101, 27.0), (3.2, 55.6, 96, None)):
        village.coffin(village.at(x, y, 2), flat(np.radians(turn)), lid)
    rng = village.rng
    for x, y, turn, long, wide, deep in DUG:
        a = np.radians(turn)
        things.dug_edge(village, x, y, a, 0.0, long, wide, deep)
        q = np.array((x, y)) + np.array((-np.sin(a), np.cos(a))) * (wide + 0.55)
        if rng.random() < 0.7:
            things.spade(village, np.r_[q * 100, village.z(q) + 20], rng.uniform(0, 6))
        n = 5
        p = np.array((x, y)) + np.stack((np.cos(a), np.sin(a)), -1) * rng.uniform(-long, long, n)[:, None] - np.array((-np.sin(a), np.cos(a))) * (wide + rng.uniform(0.15, 0.5, n))[:, None]
        village.bones.put(village.heap("bone"), "femur", rng, np.c_[p * 100, village.z(p) + 3], turns(rng.uniform(0, 6, n), rng.normal(0, 0.1, n), rng.uniform(0, 6, n)))


#: name: what the game's camera looks at in metres and how far it is in centimetres, or a place and an aim of its own
SHOTS = {"road": ((-4.6, 11.7), 960), "graves": ((8.4, 48.2), 1120), "door": ((6.7, 57.0), 1000)}
#: where the player stands in each picture, in metres
FIGURES = {"whole": "-8.0,1.5", "graves": "5.2,49.4", "road": "-3.4,9.3", "door": "4.6,54.6"}


#: The things of `village_scene_things` whose triangles a run prints, each with all it holds
PIECES = ("femur_stack", "evening_table", "cradle", "bell", "spade", "bucket", "coffin_makers", "dry_wall", "washing_line", "hung", "coffin", "broken_lid", "loose_lid", "grave_board", "grave_post", "dug_edge", "thorns", "dropped_cloth", "shoe", "skulls")


def counted(village, owner, name, tally):
    """Makes `owner.name` add what it builds to `tally`: triangles and how often it was called."""
    inner, tally[name] = getattr(owner, name), [0, 0]

    def outer(*given, **named):
        before = sum(sum(heap.triangles.values()) for heap in village.heaps.values())
        out = inner(*given, **named)
        tally[name][0] += sum(sum(heap.triangles.values()) for heap in village.heaps.values()) - before
        tally[name][1] += 1
        return out

    setattr(owner, name, outer)


def in_view():
    """Prints the triangles of every thing whose middle lies inside the camera's picture, hidden or not: what the game has to draw there."""
    scene = bpy.context.scene
    bpy.context.view_layer.update()
    frame = scene.camera.data.view_frame(scene=scene)
    wide, high = (max(abs(v[k] / v.z) for v in frame) for k in (0, 1))
    back = np.array(scene.camera.matrix_world.inverted())
    seen, whole = {}, {}
    for thing in scene.objects:
        if thing.type != "MESH" or thing.name.startswith("mist") or thing.users_collection[0].name == "person":
            continue
        n = len(thing.data.polygons)
        middle, corners = np.empty(n * 3), np.empty(n, np.int32)
        thing.data.polygons.foreach_get("center", middle)
        thing.data.polygons.foreach_get("loop_total", corners)
        own = np.array(thing.matrix_world)
        q = (middle.reshape(-1, 3) @ own[:3, :3].T + own[:3, 3]) @ back[:3, :3].T + back[:3, 3]
        inside = (q[:, 2] < 0) & (np.abs(q[:, 0]) <= -q[:, 2] * wide) & (np.abs(q[:, 1]) <= -q[:, 2] * high)
        name = thing.name.split(".")[0]
        seen[name], whole[name] = seen.get(name, 0) + int((corners - 2)[inside].sum()), whole.get(name, 0) + int((corners - 2).sum())
    for name in sorted(seen, key=seen.get, reverse=True):
        print(f"IN VIEW {name:<12} {seen[name]:>9,} of {whole[name]:>10,} triangles")
    print(f"IN VIEW {'all':<12} {sum(seen.values()):>9,} of {sum(whole.values()):>10,} triangles, mist and the player's stand-in not counted")


def main():
    given = sys.argv[sys.argv.index("--") + 1 :]
    folder, seed, wide = pathlib.Path(given[0]), int(given[1]), int(given[2])
    options = dict(x.split("=", 1) for x in given[3:])
    # SEVERAL PICTURES IN ONE RUN, `shot=whole,road`: each is a village of its own, fine where that picture looks.
    for shot in options.pop("shot", "whole").split(","):
        one(folder, seed, wide, {"figure": FIGURES[shot], **options, "shot": shot})


def one(folder, seed, wide, options):
    clay = "clay" in options
    parts.light("light" in options)
    kit.fresh_scene()
    kit.use_graphics_card(int(options.get("samples", 48)))
    village = Village(seed, float(options.get("step", 16)), int(options.get("fine", 3 if parts.LIGHT[0] else 14 if options.get("shot") in SHOTS else 8)), options.get("bones", "C:/ws1_shots/village/human_bones.npz"), SHOTS.get(options.get("shot"), (None,))[0])
    tally = {}
    for owner, names in ((village, ("house", "chapel", "stones", "shed", "carts", "well", "fence", "tree", "growth", "rubble")), (things, PIECES)):
        for name in names:
            counted(village, owner, name, tally)
    village.materials = {"wood": kit.plain("clay", (0.4, 0.4, 0.4), 0.9), "ground": kit.plain("clay_ground", (0.5, 0.5, 0.5), 0.9)} if clay else surfaces(parts.LIGHT[0])
    village.ground()
    for k, spec in enumerate(HOUSES):
        village.house(k, spec)
    for k, spec in enumerate(FAR):
        village.house(len(HOUSES) + k, spec)
    say("houses")
    village.chapel()
    village.stones()
    say(len(village.graves), "graves,", sum(bool(g[2]) for g in village.graves), "open")
    things.at_the_graves(village)
    village.shed()
    village.carts()
    village.well()
    prepare(village)
    say("workplaces")
    things.edge(village, GATES)
    say("edge")
    village.trees()
    village.growth()
    village.rubble()
    village.finish()
    if not clay:
        village.mist()
        if "figure" in options:
            player(village, *[float(v) for v in options["figure"].split(",")])
    light(clay)
    bpy.context.scene.cycles.transparent_max_bounces = 48
    if options.get("shot") in SHOTS:
        at, distance = SHOTS[options["shot"]]
        kit.game_camera(float(options.get("distance", distance)), village.at(*at, 90))
    else:
        eye, to = (np.array([float(v) for v in options.get(k, d).split(",")]) for k, d in (("eye", "-770,-5900,4950"), ("to", "200,2900,420")))
        kit.camera(Vector(eye), Vector(to), float(options.get("lens", 60)))
    bpy.context.scene.camera.data.clip_end = 100000
    in_view()
    for name, (triangles, times) in tally.items():
        if times:
            print(f"PIECE {name:<14} {triangles // times:>9,} triangles each, made {times} times")
    if "count" in options:
        return
    say("picture starts")
    name = options.get("name", options.get("shot", "whole"))
    kit.picture(folder / f"{name}.png", (wide, wide * 9 // 16))
    for heap in ("wood", "roof", "stone", "coffin", "bark", "grass"):
        print(heap, sum(village.heaps[heap].triangles.values()), "triangles", dict(village.heaps[heap].pieces.most_common(6)))
    say("picture", folder / f"{name}.png")


if __name__ == "__main__":
    main()
