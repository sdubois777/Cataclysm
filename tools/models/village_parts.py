# TAKEN OVER from `tools/models/void_town_parts.py` of the branch feat/world-sample, 1b9f7bb55: the look sample the owner was shown on 2026-12-24. Only what the village uses.
"""The parts a town is built from, as plain numbers: paving stones, wall stones, slates, beams, broken rock, barrels, grass.

Every part is made MANY AT A TIME in numpy and thrown on a `Heap`; a heap becomes one mesh with one material. No two stones are the same: each
has its own size, lean, chips and tone. Lengths are centimetres. Nothing here needs Blender.
"""

from collections import Counter

import numpy as np
from field import noise


#: WHAT THE GAME GETS, switched on by `light()`: a board or a timber is a plain box of 12 triangles, a stone has 48, a round thing half its
#: sides. At the game's camera one centimetre is about one point of the picture, so an edge rounded by less than 2 cm cannot be seen.
#: Everything below reads `LIGHT[0]`; with it off the shapes are the look sample's own.
LIGHT = [False]
#: Left out of the light shapes: smaller than a point of the picture.
TOO_SMALL = {"nail", "thorn"}
#: Stones that stand in a wall of many: a box of 12 triangles each, though their rounding would be seen on one alone.
BOXES = {"chimney stone", "wall stone", "field stone", "well stone"}


def light(on=True):
    LIGHT[0] = bool(on)


class Heap:
    """Corner points, four-sided faces and one number for each point: which stone's tone it has."""

    def __init__(self, grain=False):
        self.corners, self.faces, self.tone, self.count = [], [], [], 0
        #: For timber: each point's place in its own piece, pressed together along the piece, so that the grain runs with it.
        self.grain = [] if grain else None
        self.pieces, self.triangles = Counter(), Counter()
        #: For pictures: each point's place in its own piece in cm, and which of its three directions is its piece's longest.
        self.own, self.long = [], []

    def add(self, name, corners, faces, tone, grain=None, own=None, long=None):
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
        self.own.append((corners if own is None else np.asarray(own, np.float32)).reshape(-1, 3))
        self.long.append(np.repeat(np.broadcast_to(np.asarray(2 if long is None else long, np.int8), (many,)), points))
        self.count += many * points
        self.pieces[name] += many
        self.triangles[name] += many * 2 * len(faces)

    def all(self):
        return np.vstack(self.corners), np.vstack(self.faces), np.concatenate(self.tone)

    def laid_out(self):
        """Where each corner of each face lies on a picture, in cm: (faces, 4, 2). See `laid_out`."""
        return laid_out(np.vstack(self.own), np.concatenate(self.long), np.vstack(self.faces))


def laid_out(own, long, faces):
    """A picture laid on every face from the side it looks to most, as on the six sides of a box, so that no model needs to be unfolded.

    `own` is each point's place in its own piece. A piece's longest direction runs up the picture, so that wood's grain runs along a board.
    """
    p = own[faces]
    out = np.abs(np.cross(p[:, 1] - p[:, 0], p[:, 3] - p[:, 0])).argmax(1)
    a, b = np.where(out == 0, 1, 0), np.where(out == 2, 1, 2)
    swap = long[faces[:, 0]] == a
    a, b = np.where(swap, b, a), np.where(swap, a, b)
    rows = np.arange(len(faces))[:, None]
    return np.stack((p[rows, np.arange(4)[None], a[:, None]], p[rows, np.arange(4)[None], b[:, None]]), -1)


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


def blocks(heap, name, rng, middle, half, turn=None, round_=2.5, chips=1.2, k=4, tone=None, keep=None, no_bottom=False, no_top=False):
    """Boxes with worn edges. `middle` and `half` are (n, 3), `turn` (n, 3, 3). `keep`: of a plain box, only the faces that look along
    these of its own directions (0, 1, 2); the others are never seen. `no_bottom`: a plain box without the face it lies on; `no_top`: and without the face another lies on."""
    middle, half = np.atleast_2d(np.asarray(middle, float)), np.atleast_2d(np.asarray(half, float))
    n = len(middle)
    if not n:
        return
    half = np.broadcast_to(half, (n, 3))
    if LIGHT[0]:
        if name in TOO_SMALL:
            return
        k = 1 if np.max(round_) < 2.0 or k < 4 or name in BOXES else 2
    unit, faces = CUBES[k]
    if keep is not None and k == 1:
        faces = faces[np.isin(np.abs(unit[faces].mean(1)).argmax(1), keep)]
    if no_bottom and k == 1:
        faces = faces[unit[faces].mean(1)[:, 2] > -0.9]
    if no_top and k == 1:
        faces = faces[unit[faces].mean(1)[:, 2] < 0.9]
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
    # EACH PIECE lies on another part of its picture: 61 and 37 cm further for every piece made before it.
    own = p + ((heap.count // 8 + np.arange(n)) % 97)[:, None, None] * np.array((61.0, 37.0, 53.0))
    if turn is not None:
        p = p @ np.swapaxes(turn, 1, 2)
    heap.add(name, p + middle[:, None], faces, rng.random(n) if tone is None else tone, grain, own, half.argmax(1))


def rocks(heap, name, rng, middle, size, k=4, flat=0.75, cuts=11, tone=None):
    """Broken stone: a ball cut by planes, wider than high."""
    middle, size = np.atleast_2d(np.asarray(middle, float)), np.asarray(size, float)
    n = len(middle)
    if not n:
        return
    if LIGHT[0]:
        # A stone smaller than a hand has 12 triangles and a larger one 48.
        small = np.broadcast_to(size, (n,)) < 7.0
        if small.any() and not small.all():
            tone = rng.random(n) if tone is None else np.broadcast_to(tone, (n,))
            for part in (small, ~small):
                rocks(heap, name, rng, middle[part], np.broadcast_to(size, (n,))[part], k, flat, cuts, tone[part])
            return
        k = 1 if small.all() else 2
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


# round things --------------------------------------------------------------------------------------------------------------


def lathe(heap, name, rng, profile, place, turn=None, around=20, staves=0, tone=None):
    """A shape turned about its own z: `profile` is rows of (radius, height). `staves` presses that many grooves into it."""
    profile = np.array(profile, float)
    if LIGHT[0]:
        staves, around = 0, max(8, (staves or around) // 2)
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

    if LIGHT[0]:
        if name in TOO_SMALL:
            return
        around = max(4, around // 4 * 2)
    corners, faces, _ = tube_mesh(points, radii, around)
    n = len(points)
    quads = [f for f in faces if len(f) == 4]
    # The ends are closed with fans; two triangles make one four-sided face.
    for tip, ring, back in ((n * around, 0, True), (n * around + 1, (n - 1) * around, False)):
        for j in range(0, around, 2):
            f = (tip, ring + j, ring + (j + 1) % around, ring + (j + 2) % around)
            quads.append((f[0], f[3], f[2], f[1]) if back else f)
    heap.add(name, corners, np.array(quads), rng.random() if tone is None else tone)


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
    blocks(wood, name, rng, (a + b) / 2, (long / 2, wide / 2, (high or wide) / 2), turn, 1.6, 1.3, 6)  # 12 triangles when light: 1.6 < 2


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


def grass(heap, rng, place, high, blades=16, spread=9.0):
    """Tufts of dry grass: thin bent leaves, many to a tuft."""
    place, high = np.atleast_2d(np.asarray(place, float)), np.asarray(high, float)
    if LIGHT[0]:
        return light_grass(heap, rng, place, high, spread)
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


#: A light tuft: this many blades, each one bent piece of two triangles, so a tuft has 10.
LIGHT_BLADES = 5


def light_grass(heap, rng, place, high, spread=9.0):
    """The same tufts for the game: five wider blades of two triangles, leaning out from one foot."""
    n = len(place) * LIGHT_BLADES
    if not n:
        return
    foot = np.repeat(place, LIGHT_BLADES, 0) + np.c_[rng.normal(0, spread * 0.3, (n, 2)), np.zeros(n)]
    way = np.tile(np.arange(LIGHT_BLADES) * 2 * np.pi / LIGHT_BLADES, len(place)) + rng.uniform(-0.5, 0.5, n) + np.repeat(rng.uniform(0, 6.28, len(place)), LIGHT_BLADES)
    long = np.repeat(np.broadcast_to(high, (len(place),)), LIGHT_BLADES) * rng.uniform(0.6, 1.25, n)
    lean = rng.uniform(0.35, 1.15, n)
    out = np.stack((np.cos(way), np.sin(way)), -1)
    side = np.concatenate((-out[:, 1:], out[:, :1], np.zeros((n, 1))), -1) * rng.uniform(0.9, 1.6, (n, 1))
    tip = foot + np.concatenate((out * (long * lean * 0.62)[:, None], (long * (1 - 0.30 * lean))[:, None]), -1)
    p = np.stack((foot - side, foot + side, tip + side * 0.12, tip - side * 0.12), 1)
    heap.add("blade of grass", p, np.array([(0, 1, 2, 3)]), np.repeat(rng.random(len(place)), LIGHT_BLADES) * 0.7 + 0.3 * rng.random(n))
