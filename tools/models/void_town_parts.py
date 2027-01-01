"""The parts a town is built from, as plain numbers: paving stones, wall stones, slates, beams, broken rock, barrels, grass.

Every part is made MANY AT A TIME in numpy and thrown on a `Heap`; a heap becomes one mesh with one material. No two stones are the same: each
has its own size, lean, chips and tone. Lengths are centimetres. Nothing here needs Blender.
"""

from __future__ import annotations

from collections import Counter

import numpy as np
from field import noise


class Heap:
    """Corner points, four-sided faces and one number for each point: which stone's tone it has."""

    def __init__(self, grain=False):
        self.corners, self.faces, self.tone, self.count = [], [], [], 0
        #: For timber: each point's place in its own piece, pressed together along the piece, so that the grain runs with it.
        self.grain = [] if grain else None
        self.pieces, self.triangles = Counter(), Counter()

    def add(self, name, corners, faces, tone, grain=None):
        """`corners` is (pieces, points, 3), `faces` the same for all of them, `tone` one number for each piece."""
        corners = np.asarray(corners, np.float32)
        if corners.ndim == 2:
            corners = corners[None]
        many, points = corners.shape[:2]
        if not many:
            return
        faces = np.asarray(faces, np.int64)
        self.corners.append(corners.reshape(-1, 3))
        if self.grain is not None:
            own = corners if grain is None else np.asarray(grain, np.float32)
            shift = 71.0 * np.broadcast_to(np.asarray(tone, np.float32), (many,))[:, None, None] + 13.0 * np.arange(many)[:, None, None]
            self.grain.append((own + shift).reshape(-1, 3))
        self.faces.append((faces[None] + (self.count + np.arange(many) * points)[:, None, None]).reshape(-1, 4))
        self.tone.append(np.repeat(np.broadcast_to(np.asarray(tone, np.float32), (many,)), points))
        self.count += many * points
        self.pieces[name] += many
        self.triangles[name] += many * 2 * len(faces)

    def all(self):
        return np.vstack(self.corners), np.vstack(self.faces), np.concatenate(self.tone)


def turns(x, y, z):
    """Turning tables from three lists of angles in radians: about x first, then y, then z."""
    cx, sx, cy, sy, cz, sz = np.cos(x), np.sin(x), np.cos(y), np.sin(y), np.cos(z), np.sin(z)
    one, no = np.ones_like(cx), np.zeros_like(cx)
    a = np.stack((one, no, no, no, cx, -sx, no, sx, cx), -1).reshape(-1, 3, 3)
    b = np.stack((cy, no, sy, no, one, no, -sy, no, cy), -1).reshape(-1, 3, 3)
    c = np.stack((cz, -sz, no, sz, cz, no, no, no, one), -1).reshape(-1, 3, 3)
    return c @ b @ a


def cube(k):
    """The points of a box's surface with k faces along each edge, between -1 and 1, and the faces, turned outward."""
    number, points, faces = {}, [], []

    def at(p):
        if p not in number:
            number[p] = len(points)
            points.append(p)
        return number[p]

    for axis in range(3):
        for side in (0, k):
            for i in range(k):
                for j in range(k):
                    ring = []
                    for a, b in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)):
                        p = [0, 0, 0]
                        p[axis], p[(axis + 1) % 3], p[(axis + 2) % 3] = side, a, b
                        ring.append(at(tuple(p)))
                    faces.append(ring if side else ring[::-1])
    return np.array(points, float) / k * 2 - 1, np.array(faces)


CUBES = {k: cube(k) for k in (1, 2, 4, 6, 12)}


# stones -------------------------------------------------------------------------------------------------------------------


def blocks(heap, name, rng, middle, half, turn=None, round_=2.5, chips=1.2, k=4, tone=None):
    """Boxes with worn edges. `middle` and `half` are (n, 3), `turn` (n, 3, 3)."""
    middle, half = np.atleast_2d(np.asarray(middle, float)), np.atleast_2d(np.asarray(half, float))
    n = len(middle)
    if not n:
        return
    half = np.broadcast_to(half, (n, 3))
    unit, faces = CUBES[k]
    r = np.minimum(np.broadcast_to(np.asarray(round_, float), (n,)), half.min(1) * 0.9)[:, None, None]
    # MORE POINTS NEAR THE EDGES, where the shape turns.
    if k >= 4:
        share = np.clip(1 - 1.1 * r / half[:, None], 0.3, 0.97)
        step = np.abs(unit)[None]
        inner = 1 - 2 / k
        p = np.sign(unit)[None] * np.where(step > inner + 1e-6, 1.0, step / inner * share) * half[:, None]
    else:
        p = unit[None] * half[:, None]
    q = np.clip(p, -(half[:, None] - r), half[:, None] - r)
    away = p - q
    long = np.linalg.norm(away, axis=-1, keepdims=True)
    p = np.where(long > 1e-6, q + away / np.maximum(long, 1e-6) * r, p) if k > 1 else p
    if chips:
        # EDGES LOSE MORE THAN FACES: what lies outermost along two directions is broken off deeper.
        shift = rng.uniform(-5e3, 5e3, (n, 1, 3))
        corner = np.sort(np.abs(unit), axis=-1)[:, 1]
        bite = np.clip(noise(p + shift, 13.0, 3) * 1.6 - 0.35, 0, 1) * corner[None] * 2.2 + 0.55 * noise(p + shift, 21.0, 4) + 0.35 * noise(p + shift, 7.0, 5)
        way = p / np.maximum(np.linalg.norm(p / half[:, None], axis=-1, keepdims=True) * half[:, None], 1e-6)
        way = away / np.maximum(long, 1e-6) if k > 1 else way
        p = p - way * (bite * chips)[..., None]
    grain = None
    if heap.grain is not None:
        grain = p * np.where(np.arange(3)[None] == half.argmax(1)[:, None], 0.05, 1.0)[:, None]
    if turn is not None:
        p = p @ np.swapaxes(turn, 1, 2)
    heap.add(name, p + middle[:, None], faces, rng.random(n) if tone is None else tone, grain)


def rocks(heap, name, rng, middle, size, k=4, flat=0.75, cuts=11, tone=None):
    """Broken stone: a ball cut by planes, wider than high."""
    middle, size = np.atleast_2d(np.asarray(middle, float)), np.asarray(size, float)
    n = len(middle)
    if not n:
        return
    unit, faces = CUBES[k]
    way = unit / np.linalg.norm(unit, axis=1, keepdims=True)
    planes = rng.normal(size=(n, cuts, 3))
    planes /= np.linalg.norm(planes, axis=-1, keepdims=True)
    off = rng.uniform(0.52, 0.95, (n, cuts))
    toward = np.einsum("vk,nck->nvc", way, planes)
    out = np.where(toward > 0.05, off[:, None] / np.maximum(toward, 0.05), 9.0).min(-1)
    out = np.minimum(out, 1.0)
    p = way[None] * out[..., None]
    p = p * np.stack((rng.uniform(0.75, 1.2, n), rng.uniform(0.65, 1.0, n), flat * rng.uniform(0.7, 1.15, n)), -1)[:, None]
    p = p @ np.swapaxes(turns(rng.normal(0, 0.35, n), rng.normal(0, 0.35, n), rng.uniform(0, 6.28, n)), 1, 2)
    p = p * np.broadcast_to(size, (n,))[:, None, None]
    if k > 2:
        p = p + p * (0.10 * noise(p + rng.uniform(-5e3, 5e3, (n, 1, 3)), np.median(size) * 0.45, 9))[..., None]
    heap.add(name, p + middle[:, None], faces, rng.random(n) if tone is None else tone)


# paving -------------------------------------------------------------------------------------------------------------------


def rows(rng, across, along, high=(9.5, 14.5), wide=(9, 24)):
    """Rows of stones that fill a rectangle: for each stone its left, right, lower and upper side."""
    out, v = [], along[0]
    while v < along[1]:
        h = rng.uniform(*high)
        count = int((across[1] - across[0]) / wide[0]) + 2
        cuts = across[0] - rng.uniform(0, wide[1]) + np.cumsum(rng.uniform(*wide, count) * (1 + 0.5 * (rng.random(count) < 0.08)))
        out.append(np.stack((cuts[:-1], cuts[1:], np.full(count - 1, v), np.full(count - 1, v + h)), 1))
        v += h
    return np.vstack(out)


def paving(heap, name, rng, cells, world, keep, joint=0.95, dome=1.8, deep=7.0, around=16, lean=0.03, shake=1.5, square=4.5, tone=None, drop=None):
    """Stones let into the ground. `cells` as from `rows`; `world` turns the cells' own places into x and y; `keep` says which are there.

    `drop` answers for places in the world how far their stones have sunk and how far they lean; the stones at a torn edge need it.
    """
    corners = cells[:, [0, 2, 1, 2, 1, 3, 0, 3]].reshape(-1, 4, 2)
    corners = corners + rng.uniform(-shake, shake, corners.shape)
    middle = world(corners.mean(1))
    there = keep(middle)
    corners, middle = corners[there], middle[there]
    n = len(corners)
    if not n:
        return middle
    a = 2 * np.pi * (np.arange(around) + 0.5) / around
    # A SQUARE WITH ROUND CORNERS as a line round the middle.
    x, y = np.cos(a), np.sin(a)
    power = square
    k = (np.abs(x) ** power + np.abs(y) ** power) ** (-1 / power)
    ring = np.stack((x * k, y * k), -1)
    out = np.array((0.45, 0.80, 0.93, 1.0, 1.0))
    high = np.array((1.0, 0.86, 0.55, -0.1, -deep / max(dome, 0.1)))
    s, t = (np.concatenate(([0], (out[:, None] * ring[None, :, i]).ravel())) for i in (0, 1))
    weight = 0.25 * np.stack(((1 - s) * (1 - t), (1 + s) * (1 - t), (1 + s) * (1 + t), (1 - s) * (1 + t)), -1)
    size = np.linalg.norm(corners[:, 2] - corners[:, 0], axis=1)
    flat = np.einsum("vc,nci->nvi", weight, corners)
    inside = 1 - 2 * joint / np.maximum(size, 8)
    centre = corners.mean(1, keepdims=True)
    flat = world((centre + (flat - centre) * inside[:, None, None]).reshape(-1, 2)).reshape(n, -1, 2)
    z = np.concatenate(([1.0], np.repeat(high, around)))[None] * dome * rng.uniform(0.6, 1.25, (n, 1))
    away = flat - middle[:, None]
    p3 = np.concatenate((flat, np.zeros((*flat.shape[:2], 1))), -1)
    top = np.concatenate(([1.0], np.repeat((1.0, 1.0, 0.9, 0.5, 0.0), around)))[None]
    z = z + top * (0.9 * noise(p3, 11.0, 3) + 0.5 * noise(p3, 4.5, 8))
    # CHIPPED CORNERS and worn hollows, each stone its own.
    chip = np.clip(noise(p3, 7.0, 12) - 0.20, 0, 1) * np.concatenate(([0.0], np.repeat((0.0, 0.7, 1.4, 1.2, 0.3), around)))[None]
    flat = flat - away * (0.16 * chip)[..., None]
    z = z - 2.2 * chip
    sink, tip = (np.zeros(n), np.zeros((n, 2))) if drop is None else drop(middle)
    tilt = rng.normal(0, lean, (n, 2)) + tip
    z = z + (away * tilt[:, None]).sum(-1) + rng.normal(0, 0.7, (n, 1)) - np.asarray(sink)[:, None]
    # The middle is a fan; two triangles are joined to one four-sided face, so that all faces have four sides.
    faces = [(0, 1 + i, 1 + (i + 1) % around, 1 + (i + 2) % around) for i in range(0, around, 2)]
    for r in range(len(out) - 1):
        a0, b0 = 1 + r * around, 1 + (r + 1) * around
        faces += [(a0 + i, b0 + i, b0 + (i + 1) % around, a0 + (i + 1) % around) for i in range(around)]
    heap.add(name, np.concatenate((flat, z[..., None]), -1), np.array(faces), rng.random(n) if tone is None else tone(rng, cells[there]))
    return middle


# walls --------------------------------------------------------------------------------------------------------------------


class Opening:
    """A door or window in a wall: from `left` to `right`, from `low` to `high`; `arch` is how much its top is curved up in the middle."""

    def __init__(self, left, right, low, high, arch=0.0):
        self.left, self.right, self.low, self.high, self.arch = left, right, low, high, arch

    def top(self, u):
        share = np.clip(np.abs((u - (self.left + self.right) / 2) / ((self.right - self.left) / 2)), 0, 1)
        return self.high + self.arch * (1 - share**1.6)

    def holds(self, u, z, more=0.0):
        return (u > self.left - more) & (u < self.right + more) & (z > self.low - more) & (z < self.top(u) + more)


def wall(stones, core, rng, a, b, thick, height, openings=(), course=(11.5, 20), long=(14, 42), keep=None, lean=0.0, name="wall stone", rubble=None):
    """A wall from `a` to `b` in courses of stones. `height(u)` says how high it still stands; `keep(xyz)` what is not gone into the depth."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    length = np.linalg.norm(b - a)
    way = (b - a) / length
    side = np.array((-way[1], way[0]))
    angle = np.arctan2(way[1], way[0])
    middle, half, z = [], [], -14.0
    top = float(np.max(height(np.linspace(0, length, 40))))
    while z < top:
        h = rng.uniform(*course)
        for face in (-1, 1):
            u = -rng.uniform(0, long[1] * 0.5)
            while u < length:
                w = rng.uniform(*long)
                left, right = max(u, -2.0), min(u + w, length + 2.0)
                u += w
                if right - left < 6:
                    continue
                # A stone ends where an opening begins.
                for hole in openings:
                    if hole.low < z + h / 2 < hole.top(np.array(np.clip((left + right) / 2, hole.left, hole.right))):
                        if left < hole.left < right:
                            right = hole.left
                        elif left < hole.right < right:
                            left = hole.right
                        elif hole.left <= left and right <= hole.right:
                            right = left
                if right - left < 5:
                    continue
                m = (left + right) / 2
                if z + h * 0.6 > height(np.array(m)) + rng.normal(0, 7):
                    continue
                middle.append((m, face * (thick / 4 + 1.0 + rng.normal(0, 0.9)), z + h / 2))
                half.append(((right - left) / 2 - 0.9, thick / 4 + 1.5, h / 2 - 0.8))
        z += h
    if not middle:
        return
    middle, half = np.array(middle), np.array(half)
    place = np.c_[a + middle[:, :1] * way + middle[:, 1:2] * side, middle[:, 2]]
    there = np.ones(len(place), bool) if keep is None else keep(place)
    n = int(there.sum())
    turn = turns(rng.normal(0, 0.016, n) + lean, rng.normal(0, 0.012, n), np.full(n, angle) + rng.normal(0, 0.016, n))
    blocks(stones, name, rng, place[there], half[there], turn, rng.uniform(1.2, 3.4, n), 2.3)
    # THE CORE closes the joints from behind: mortar and rubble, a little lower and thinner than the stones.
    u = np.arange(9, length, 18.0)
    for low, high in _between(u, height(u) - 9, openings):
        good = high - low > 6
        place = np.c_[a + u[good, None] * way, (low + high)[good] / 2]
        there = np.ones(len(place), bool) if keep is None else keep(np.c_[place[:, :2], np.maximum(low[good], 0)])
        blocks(core, "wall core", rng, place[there], np.c_[np.full(there.sum(), 9.3), np.full(there.sum(), thick / 2 - 3.2), ((high - low)[good] / 2)[there]],
               turns(*np.zeros((2, there.sum())), np.full(there.sum(), angle)), 1, 0, 1)
    # THE TOP OF A BROKEN WALL shows how it was built: small stones and lumps of mortar lie loose between the two faces and over them.
    if rubble is not None:
        n = int(length * 2.0)
        u, across = rng.uniform(0, length, n), rng.normal(0, 0.27, n)
        size = np.clip(3.2 * (rng.random(n) + 0.02) ** (-1 / 2.6), 3.2, 11)
        up = height(u) - 7 + 7 * noise(np.c_[u, 0 * u, 0 * u], 26, 9) - 26 * across**2
        good = (np.abs(across) < 0.62) & ~np.any([(u > o.left - 5) & (u < o.right + 5) & (up > o.low - 6) & (up < o.top(u) + 26) for o in openings] or [np.zeros(n, bool)], axis=0)
        place = np.c_[a + u[:, None] * way + across[:, None] * thick * side, up]
        good &= keep(np.c_[place[:, :2], 0 * u]) if keep is not None else True
        rocks(rubble, "wall rubble", rng, place[good], size[good], 4, 0.8, 9)


def _between(u, top, openings):
    """The pieces of a wall's core below, between and above its openings: pairs of lower and upper ends for each place `u`."""
    low, layers = np.full(len(u), -14.0), []
    for hole in sorted(openings, key=lambda o: o.low):
        there = (u > hole.left - 4) & (u < hole.right + 4)
        end = np.where(there, np.minimum(hole.low, top), low)
        layers.append((low.copy(), end))
        low = np.where(there, np.maximum(hole.top(u), low), low)
    layers.append((low, top))
    return layers


def frame_stones(stones, rng, a, way, hole: Opening, thick, height, sill=True):
    """Dressed stones round an opening: two posts, a lintel or a curved row of stones, and a sill."""
    angle, side = np.arctan2(way[1], way[0]), np.array((-way[1], way[0]))
    middle, half, lean = [], [], []
    for u, s in ((hole.left, -1), (hole.right, 1)):
        z = hole.low
        while z < hole.high - 4:
            h = min(rng.uniform(17, 31), hole.high - z)
            middle.append((u + s * 5, z + h / 2))
            half.append((rng.uniform(9, 13), thick / 2 + 3.0, h / 2 - 0.6))
            lean.append(0.0)
            z += h
    if hole.arch:
        turn = np.linspace(0, np.pi, 10)
        mid, wide = (hole.left + hole.right) / 2, (hole.right - hole.left) / 2 + 7
        for t0, t1 in zip(turn[:-1], turn[1:], strict=True):
            t = (t0 + t1) / 2
            x = np.cos(t)
            middle.append((mid + wide * x, hole.high + (hole.arch + 7) * (1 - abs(x) ** 1.6)))
            half.append((9.5, thick / 2 + 3.5, 0.52 * np.hypot(wide * (np.cos(t0) - np.cos(t1)), hole.arch * (abs(np.cos(t0)) ** 1.6 - abs(np.cos(t1)) ** 1.6))))
            lean.append(np.arctan2(hole.arch * 1.6 * abs(x) ** 0.6 * np.sign(x), wide) - np.pi / 2)
    else:
        middle.append(((hole.left + hole.right) / 2, hole.high + 12))
        half.append(((hole.right - hole.left) / 2 + 20, thick / 2 + 3.5, 12.5))
        lean.append(0.0)
    if sill and hole.low > 20:
        middle.append(((hole.left + hole.right) / 2, hole.low - 6))
        half.append(((hole.right - hole.left) / 2 + 14, thick / 2 + 8, 6))
        lean.append(0.0)
    middle, half = np.array(middle), np.array(half)
    good = middle[:, 1] + half[:, 2] < height(middle[:, 0]) + 12
    n = int(good.sum())
    if n:
        place = np.c_[np.asarray(a) + middle[good, :1] * way, middle[good, 1]]
        turn = turns(np.zeros(n), np.zeros(n), np.full(n, angle)) @ turns(np.zeros(n), np.array(lean)[good], np.zeros(n))
        blocks(stones, "dressed stone", rng, place + np.c_[np.outer(rng.normal(0, 0.8, n), side), np.zeros(n)], half[good], turn, 2.0, 1.4, tone=rng.uniform(0.62, 1.0, n))


# round things --------------------------------------------------------------------------------------------------------------


def lathe(heap, name, rng, profile, place, turn=None, around=20, staves=0, tone=None):
    """A shape turned about its own z: `profile` is rows of (radius, height). `staves` presses that many grooves into it."""
    profile = np.array(profile, float)
    per = staves * 4 if staves else around
    a = 2 * np.pi * np.arange(per) / per
    groove = np.where(np.arange(per) % 4 == 0, 0.965, 1.0) if staves else np.ones(per)
    r = profile[:, :1] * groove[None]
    p = np.stack((r * np.cos(a), r * np.sin(a), np.repeat(profile[:, 1:], per, 1)), -1).reshape(-1, 3)
    faces = [(i * per + j, i * per + (j + 1) % per, (i + 1) * per + (j + 1) % per, (i + 1) * per + j) for i in range(len(profile) - 1) for j in range(per)]
    grain = (p * (1, 1, 0.05))[None]
    if turn is not None:
        p = p @ np.asarray(turn).reshape(3, 3).T
    heap.add(name, p + np.asarray(place, float), np.array(faces), rng.random() if tone is None else tone, grain)


def tube(heap, name, rng, points, radii, around=8, tone=None):
    """A round bar through some points."""
    from field import tube_mesh

    corners, faces, _ = tube_mesh(points, radii, around)
    n = len(points)
    quads = [f for f in faces if len(f) == 4]
    # The ends are closed with fans; two triangles make one four-sided face.
    for tip, ring, back in ((n * around, 0, True), (n * around + 1, (n - 1) * around, False)):
        for j in range(0, around, 2):
            f = (tip, ring + j, ring + (j + 1) % around, ring + (j + 2) % around)
            quads.append((f[0], f[3], f[2], f[1]) if back else f)
    heap.add(name, corners, np.array(quads), rng.random() if tone is None else tone)


def barrel(wood, iron, rng, place, turn, size=1.0):
    t = np.linspace(-1, 1, 11)
    high, r = 44 * size, (25 + 6.5 * (1 - t**2)) * size
    rim = [(r[0] * 0.90, -high + 3), (r[0] * 0.92, -high)] + list(zip(r, t * high, strict=True)) + [(r[-1] * 0.92, high), (r[-1] * 0.90, high - 4), (1.0, high - 4)]
    lathe(wood, "barrel", rng, rim, place, turn, staves=17)
    for z in (-0.80, -0.34, 0.34, 0.80):
        at = (25 + 6.5 * (1 - z**2)) * size
        lathe(iron, "hoop", rng, [(at - 1, (z - 0.055) * high), (at + 0.9, (z - 0.05) * high), (at + 0.9, (z + 0.05) * high), (at - 1, (z + 0.055) * high)], place, turn, 40)


def planks(wood, name, rng, middle, half, turn, count, axis=1, gap=0.6, missing=0.0):
    """A board of `count` planks side by side along one of the board's own directions."""
    middle, half, turn = np.asarray(middle, float), np.asarray(half, float), np.asarray(turn).reshape(3, 3)
    cuts = np.linspace(-half[axis], half[axis], count + 1) + np.r_[0, rng.normal(0, half[axis] / count * 0.18, count - 1), 0]
    there = rng.random(count) >= missing
    at = np.zeros((count, 3))
    at[:, axis] = (cuts[:-1] + cuts[1:]) / 2
    size = np.repeat(half[None], count, 0)
    size[:, axis] = np.diff(cuts) / 2 - gap / 2
    longest = int(np.argmax(np.where(np.arange(3) == axis, 0, half)))
    size[:, longest] *= rng.uniform(0.955, 1.0, count)
    n = int(there.sum())
    wag = turns(rng.normal(0, 0.012, n), rng.normal(0, 0.012, n), rng.normal(0, 0.012, n))
    blocks(wood, name, rng, middle + at[there] @ turn.T, size[there], turn[None] @ wag, 0.7, 0.35, 4)


def beam(wood, rng, a, b, wide, high=None, name="beam"):
    """A squared timber from one point to another."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    way = b - a
    long = np.linalg.norm(way)
    yaw, pitch = np.arctan2(way[1], way[0]), -np.arcsin(way[2] / long)
    turn = turns(np.zeros(1), np.zeros(1), np.array([yaw])) @ turns(np.array([rng.normal(0, 0.03)]), np.array([pitch]), np.zeros(1))
    blocks(wood, name, rng, (a + b) / 2, (long / 2, wide / 2, (high or wide) / 2), turn, 1.6, 1.3, 6)


def crate(wood, rng, place, angle, size=30.0, lean=(0, 0)):
    turn = turns(*(np.array([v]) for v in (*lean, angle)))[0]
    s = size
    for axis in (0, 1):
        for side in (-1, 1):
            half = np.array((s, s, s * 0.82))
            half[axis] = 1.3
            at = np.zeros(3)
            at[axis] = side * s
            planks(wood, "crate plank", rng, place + turn @ at, half, turn, 4, 2, 0.8, 0.04)
    planks(wood, "crate plank", rng, place + turn @ (0, 0, s * 0.80), (s, s, 1.3), turn, 5, 1, 0.9, 0.12)
    for x in (-1, 1):
        for y in (-1, 1):
            blocks(wood, "crate post", rng, place + turn @ (x * (s + 1), y * (s + 1), 0), (3.1, 3.1, s * 0.86), turn[None], 0.8, 0.5)
        blocks(wood, "crate post", rng, place + turn @ (x * (s - 5), 0, s * 0.80 + 2.2), (3.4, s + 1, 1.2), turn[None], 0.6, 0.4)


def wheel(wood, iron, rng, place, turn, r=48.0):
    turn = np.asarray(turn).reshape(3, 3)
    a = np.linspace(0, 2 * np.pi, 13)[:-1]
    at = np.stack((r * np.cos(a), r * np.sin(a), 0 * a), 1)
    blocks(wood, "wheel rim", rng, place + at @ turn.T, (3.4, r * 0.27, 3.4), turn[None] @ turns(0 * a, 0 * a, a), 0.8, 0.5)
    lathe(iron, "tyre", rng, [(r + 3.2, -3.0), (r + 4.4, -3.0), (r + 4.4, 3.0), (r + 3.2, 3.0)], place, turn, 40)
    lathe(wood, "hub", rng, [(1, -10), (7, -10), (8.5, 0), (7, 10), (1, 10)], place, turn, 12)
    spokes = a[::1] + 0.26
    at = np.stack((r * 0.52 * np.cos(spokes), r * 0.52 * np.sin(spokes), 0 * a), 1)
    there = rng.random(12) > 0.12
    blocks(wood, "spoke", rng, place + at[there] @ turn.T, (r * 0.46, 1.9, 1.7), (turn[None] @ turns(0 * a, 0 * a, spokes))[there], 0.7, 0.3)


def sheet(heap, name, rng, middle, turn, wide, deep, sag, holes=0.18, n=200):
    """A cloth that hangs through between its corners, torn along its edge and with holes."""
    u, v = np.meshgrid(np.linspace(-1, 1, n), np.linspace(-1, 1, n), indexing="ij")
    flat = np.stack((u * wide, v * deep, 0 * u), -1).reshape(-1, 3)
    fold = 4.5 * noise(flat * (1, 0.35, 1) + rng.uniform(0, 1e3, 3), 26, 4) + 2.0 * noise(flat + 500, 11, 5)
    z = sag * (u**2 * 0.55 + v**2 * 0.55 - 0.7).ravel() * (1 - 0.3 * (u**2 * v**2).ravel()) + fold
    p = np.c_[flat[:, :2], z]
    torn = noise(flat * (1, 0.55, 1) + rng.uniform(0, 1e4, 3), 30, 6) + 0.4 * noise(flat, 9, 7)
    edge = np.maximum(np.abs(u), np.abs(v)).ravel()
    there = (torn + 0.9 * np.clip((edge - 0.86) / 0.14, 0, 1) < 0.75 - holes) | (edge < 0.3)
    i = np.arange((n - 1) * n).reshape(n - 1, n)[:, :-1].ravel()
    faces = np.stack((i, i + n, i + n + 1, i + 1), 1)
    faces = faces[there[faces].all(1)]
    # The cloth's tone runs across it, for its stripes.
    heap.add(name, p @ np.asarray(turn).reshape(3, 3).T + np.asarray(middle, float), faces, 0.0)
    heap.tone[-1] = ((u.ravel() + 1) / 2).astype(np.float32)


def grass(heap, rng, place, high, blades=16, spread=9.0):
    """Tufts of dry grass: thin bent leaves, many to a tuft."""
    place, high = np.atleast_2d(np.asarray(place, float)), np.asarray(high, float)
    n = len(place) * blades
    if not n:
        return
    foot = np.repeat(place, blades, 0) + np.c_[rng.normal(0, spread * 0.4, (n, 2)), np.zeros(n)]
    way = rng.uniform(0, 6.28, n)
    long = np.repeat(np.broadcast_to(high, (len(place),)), blades) * rng.uniform(0.5, 1.25, n)
    lean = rng.uniform(0.25, 1.25, n)
    t = np.linspace(0, 1, 5)
    out = np.stack((np.cos(way), np.sin(way)), -1)
    side = np.stack((-out[:, 1], out[:, 0]), -1)
    along = long[:, None] * lean[:, None] * t**1.7
    up = long[:, None] * t * (1 - 0.42 * lean[:, None] * t)
    wide = (0.55 * (1 - t) ** 0.7 + 0.05)[None] * rng.uniform(0.7, 1.5, (n, 1))
    middle = np.concatenate((foot[:, None, :2] + along[..., None] * out[:, None], foot[:, None, 2:] + up[..., None]), -1)
    edge = np.concatenate((side, np.zeros((n, 1))), -1)[:, None] * wide[..., None]
    p = np.stack((middle - edge, middle + edge), 2).reshape(n, 10, 3)
    faces = np.array([(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(4)])
    heap.add("blade of grass", p, faces, np.repeat(rng.random(len(place)), blades) * 0.7 + 0.3 * rng.random(n))
