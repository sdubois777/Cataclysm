"""The pieces of the lava islands that are models: iron and stone road, the iron road's rail, the old road's stones, and blocks for the lava.

    blender --background --factory-startup --python tools/models/lava_road.py -- <folder>
    python tools/models/lava_road.py              # only the numbers of each piece, no Blender

A cell of the floor is 4 x 4 m. `plates_*` and `slabs_*` cover one, and lie on it in any quarter turn. `cobble_*` covers one of the old road, whose rows lie across
X and bend; it fits its neighbours as it is and turned half round. `cobble_side_*` thins out toward its +Y side, `cobble_end_*` toward +X, and `cobble_stray_*` is
what lies loose on the next cell, most of it at -Y. `slabs_end_*` is what has broken off a stone road and lies on the ground beside it, from -Y on, and `slabs_edge_*`
the same where the ground ends soon. `rail_*` lies along a cell's side: its length is X, its outer side +Y, and Y = 0 is where the ground ends; its last chain hangs over to the
next cell's rail, and `rail_end` has none. `block_*` are broken basalt, 100 cm wide, their middle in the origin. Centimetres, up is up, 0 is the ground.

EVERY CORNER HOLDS A COLOUR as in `dungeon_wall_tops.py`: red is how bright (a half is as bright as the picture), green how much light reaches it, blue how
much ash lies on it. NOTHING STANDS HIGHER THAN 80 cm: rails stand between the camera and walked ground, and one shoots over them.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

CELL = 400.0
#: How many centimetres one picture of iron and one of broken stone cover.
IRON_CM, STONE_CM = 500.0, 200.0
#: Where the posts of a rail stand along it, and how high they are.
POSTS, POST_HIGH = (-100.0, 100.0), 62.0


class Piece:
    """Corners, the way each looks, its place in the picture, its colour; and faces."""

    def __init__(self, seed, picture):
        self.rng, self.picture, self.grain = np.random.default_rng(seed), picture, False
        self.at, self.way, self.place, self.colour, self.faces, self.many = [], [], [], [], [], 0

    def ring(self, at, way, place, colour):
        at = np.asarray(at, float).reshape(-1, 3)
        first = self.many
        way = np.broadcast_to(np.asarray(way, float), at.shape)
        self.at.append(at)
        self.way.append(way / np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9))
        self.place.append(np.asarray(place, float) / self.picture)
        self.colour.append(np.broadcast_to(np.asarray(colour, float), at.shape))
        self.many += len(at)
        return first

    def whole(self):
        return [np.concatenate(k) for k in (self.at, self.way, self.place, self.colour)]

    def triangles(self):
        return sum(len(f) - 2 for f in self.faces)


def turned(points, angles):
    a, b, c = angles
    x = np.array(((1, 0, 0), (0, np.cos(a), -np.sin(a)), (0, np.sin(a), np.cos(a))))
    y = np.array(((np.cos(b), 0, np.sin(b)), (0, 1, 0), (-np.sin(b), 0, np.cos(b))))
    z = np.array(((np.cos(c), -np.sin(c), 0), (np.sin(c), np.cos(c), 0), (0, 0, 1)))
    return np.asarray(points, float) @ (z @ y @ x).T


def stone(piece, edge, top, bottom, middle=(0, 0, 0), lean=(0, 0, 0), soft=1.2, tone=0.5, ash=0.0, dome=0.0, foot=1.0, rough=0.0):
    """A block with the outline `edge` (seen from above, against the clock), its upper edge taken off by `soft`. `dome` lifts its middle."""
    rng = piece.rng
    edge = np.asarray(edge, float)
    n = len(edge)
    centre = edge.mean(0)
    along = np.roll(edge, -1, 0) - edge
    soft = min(soft, 0.28 * np.linalg.norm(along, axis=1).min())
    out = np.stack((along[:, 1], -along[:, 0]), 1)
    out /= np.linalg.norm(out, axis=1, keepdims=True)
    corner = out + np.roll(out, 1, 0)
    corner /= np.maximum(np.linalg.norm(corner, axis=1, keepdims=True), 1e-9)
    inner = edge - corner * soft
    lift = rng.uniform(-rough, rough, n)
    shift = rng.uniform(0, piece.picture, 2)
    spin = 0.0 if piece.grain else rng.uniform(0, 2 * np.pi)
    tone, light = tone * rng.uniform(0.86, 1.14), 1.0

    def put(points, ways, places, colour):
        ways = np.asarray(ways, float).reshape(-1, 3)
        return piece.ring(turned(points, lean) + np.asarray(middle, float), turned(np.broadcast_to(ways, (len(points), 3)), lean), places, colour)

    def flat(p):
        c, s = np.cos(spin), np.sin(spin)
        return p @ np.array(((c, s), (-s, c))) + shift

    # ITS TOP.
    away = np.linalg.norm(inner - centre, axis=1, keepdims=True)
    up = np.c_[(inner - centre) / away * 2.0 * dome / away, np.ones(n)]
    a = put(np.c_[inner, top + lift], up, flat(inner), (tone, light, ash))
    if dome or rough:
        m = put(np.array([[*centre, top + dome + rng.uniform(0, rough + 1e-9)]]), (0, 0, 1), flat(centre[None]), (tone, light, ash))
        piece.faces += [(a + k, a + (k + 1) % n, m) for k in range(n)]
    else:
        piece.faces.append(tuple(range(a, a + n)))
    # THE BROKEN EDGE AND THE SIDES, each side flat.
    run = np.r_[0, np.cumsum(np.linalg.norm(along, axis=1))]
    low = centre + (edge - centre) * foot
    for k in range(n):
        j = (k + 1) % n
        bevel = np.array((*out[k], 1.0))
        q = put(np.array([(*inner[k], top + lift[k]), (*edge[k], top + lift[k] - soft), (*edge[j], top + lift[j] - soft), (*inner[j], top + lift[j])]), bevel,
                np.array([(run[k], 0), (run[k], soft), (run[k + 1], soft), (run[k + 1], 0)]) + shift, (tone * 1.12, light, ash * 0.6))
        piece.faces.append((q, q + 1, q + 2, q + 3))
        deep = top - bottom
        q = put(np.array([(*edge[k], top + lift[k] - soft), (*low[k], bottom), (*low[j], bottom), (*edge[j], top + lift[j] - soft)]), (*out[k], 0.0),
                np.array([(run[k], soft), (run[k], deep), (run[k + 1], deep), (run[k + 1], soft)]) + shift, np.array([(tone * 0.9, 0.85, 0), (tone * 0.8, 0.35, 0), (tone * 0.8, 0.35, 0), (tone * 0.9, 0.85, 0)]))
        piece.faces.append((q, q + 1, q + 2, q + 3))


def oblong(x0, x1, y0, y1):
    return np.array(((x0, y0), (x1, y0), (x1, y1), (x0, y1)), float)


def rivets(piece, places, size=2.7, high=1.7, around=6, tone=0.42):
    turn = 2 * np.pi * np.arange(around) / around
    for x, y, z in places:
        shift = piece.rng.uniform(0, piece.picture, 2)
        c = np.stack((np.cos(turn), np.sin(turn)), 1)
        rim = piece.ring(np.c_[c * size + (x, y), np.full(around, z)], np.c_[c, np.full(around, 0.25)], c * size + shift, (tone * 0.75, 0.6, 0))
        top = piece.ring(np.c_[c * size * 0.55 + (x, y), np.full(around, z + high)], np.c_[c * 0.4, np.ones(around)], c + shift, (tone * 1.35, 1, 0))
        piece.faces += [(rim + k, rim + (k + 1) % around, top + (k + 1) % around, top + k) for k in range(around)]
        piece.faces.append(tuple(range(top, top + around)))


def split_rows(rng, least, most, side_least, side_most, joint):
    """A cell in rows, and each row in pieces that do not meet the seams of the row before."""
    cuts = [0.0]
    while CELL - cuts[-1] > most:
        cuts.append(cuts[-1] + min(rng.uniform(least, most), CELL - cuts[-1] - least))
    cuts.append(CELL)
    for x0, x1 in zip(cuts, cuts[1:], strict=False):
        many = max(2, round(CELL / rng.uniform(side_least, side_most)))
        seams = np.linspace(0, CELL, many + 1) + np.r_[0, rng.uniform(-0.28, 0.28, many - 1) * CELL / many, 0]
        for y0, y1 in zip(seams, seams[1:], strict=False):
            yield np.array((x0 + joint, x1 - joint, y0 + joint, y1 - joint)) - CELL / 2


def plates(seed):
    """Forged plates that lie a finger apart on a dark skin; none is level, some are doubled."""
    piece = Piece(seed, IRON_CM)
    rng = piece.rng
    stone(piece, oblong(-200, 200, -200, 200), -3.5, -12, tone=0.10, soft=0.1)
    bolts = []

    def plate(x0, x1, y0, y1, z, turn=0.0):
        middle = ((x0 + x1) / 2, (y0 + y1) / 2)
        a, b = (x1 - x0) / 2, (y1 - y0) / 2
        stone(piece, oblong(-a, a, -b, b), 0.6, -4.0, (*middle, z), (rng.normal(0, 0.006), rng.normal(0, 0.006), turn), 0.7, rng.uniform(0.38, 0.60))
        for x in np.linspace(-a + 8, a - 8, max(2, round(a / 17))):
            bolts.extend((x, y, middle, turn, z) for y in (-b + 7, b - 7))

    for x0, x1, y0, y1 in split_rows(rng, 95, 175, 130, 230, 1.1):
        plate(x0, x1, y0, y1, rng.normal(0.4, 0.8))
    for _ in range(rng.integers(0, 3)):
        a, b, x, y = rng.uniform(30, 62), rng.uniform(38, 74), *rng.uniform(-110, 110, 2)
        plate(x - a, x + a, y - b, y + b, 2.6, rng.normal(0, 0.16))
    places = []
    for x, y, middle, turn, z in bolts:
        if rng.random() < 0.93:
            c, s = np.cos(turn), np.sin(turn)
            places.append((middle[0] + c * x - s * y, middle[1] + s * x + c * y, z + 0.5))
    rivets(piece, places)
    return piece


def slabs(seed):
    """Dark blocks as long as a man, cut and laid by hand; corners have broken off, and ash lies in the joints."""
    piece = Piece(seed, STONE_CM)
    rng = piece.rng
    stone(piece, oblong(-200, 200, -200, 200), -3.0, -30, tone=0.36, soft=0.1, ash=0.9)
    for x0, x1, y0, y1 in split_rows(rng, 62, 118, 90, 165, 1.4):
        cut = rng.uniform(3, 9, 4) * np.where(rng.random(4) < 0.3, 2.4, 1.0)
        a, b, c, d = np.minimum(cut, 0.3 * min(x1 - x0, y1 - y0))
        edge = np.array(((x0 + a, y0), (x1 - b, y0), (x1, y0 + b), (x1, y1 - c), (x1 - c, y1), (x0 + d, y1), (x0, y1 - d), (x0, y0 + a))) + rng.normal(0, 0.8, (8, 2))
        stone(piece, edge, rng.normal(0.6, 0.9), -9, (0, 0, 0), (0, 0, 0), rng.uniform(1.6, 3.4), rng.uniform(0.44, 0.66), rng.uniform(0.0, 0.5), 0.6, 1.0, 0.5)
    return piece


def bend(y):
    """How far the old road's rows lie forward at a place across it. THE SAME TURNED HALF ROUND, and at both sides of a cell, so that cells meet in any order."""
    return 17 * np.sin(2 * np.pi * y / CELL) + 8 * np.sin(4 * np.pi * y / CELL)


def rows():
    """The old road's rows, for every cell the same: where each lies, how deep it is, and how far its stones are shifted. The last is the first turned round."""
    rng = np.random.default_rng(2529)
    half = rng.uniform(20, 31, 8)
    half *= CELL / 2 / half.sum()
    deep = np.r_[half, half[::-1]]
    shift = rng.uniform(6, 17, 8) * rng.choice((-1, 1), 8)
    return np.r_[0, np.cumsum(deep)[:-1]] + deep / 2 - CELL / 2, deep, np.r_[shift, -shift[::-1]]


def pebble(piece, x, y, deep, wide, turn, worn):
    """One stone of the old road. `worn`, 0 to 1: how far it has sunk, tipped and moved."""
    rng = piece.rng
    a, b = (deep - 2.6) / 2 * rng.uniform(0.86, 1.0), (wide - 2.6) / 2 * rng.uniform(0.9, 1.0)
    r = min(a, b) * rng.uniform(0.42, 0.65)
    edge = np.array(((-a + r, -b), (a - r, -b), (a, -b + r), (a, b - r), (a - r, b), (-a + r, b), (-a, b - r), (-a, -b + r))) + np.clip(rng.normal(0, 0.8, (8, 2)), -1.3, 1.3)
    tip = 0.045 + 0.10 * worn
    stone(piece, edge, 2.6, -8, (x + rng.normal(0, 1.0 + 4 * worn), y + rng.normal(0, 0.6 + 4 * worn), rng.normal(0.3 - 2.0 * worn, 0.9 + 0.5 * worn)),
          (rng.normal(0, tip), rng.normal(0, tip), turn + rng.normal(0, 0.05 + 0.45 * worn)), 2.4, rng.uniform(0.50, 0.86) * (1 - 0.12 * worn), 0.10 + 0.35 * worn, 1.7)


def cobble(seed, side=False, end=False):
    """The player's own road on one cell: rounded stones in bent rows, sunk and tipped, with places where they are gone."""
    piece = Piece(seed, STONE_CM)
    rng = piece.rng
    # WHERE THE STONES ARE GONE: a few round places, and past a line that wanders, back to one place at the cell's ends.
    holes = [(*rng.uniform(-150, 150, 2), rng.uniform(22, 62)) for _ in range(rng.integers(2, 5))]
    wander = rng.uniform(-75, 75, 3)

    def line(t):
        u = (t + CELL / 2) / CELL
        return 35 + sum(w * np.sin(np.pi * (k + 1) * u) for k, w in enumerate(wander)) * 0.75

    for x0, deep, shift in zip(*rows(), strict=True):
        many = int(rng.integers(11, 15))
        seams = np.linspace(0, CELL, many + 1) + np.r_[0, rng.uniform(-0.24, 0.24, many - 1) * CELL / many, 0] - CELL / 2 + shift
        for y0, y1 in zip(seams, seams[1:], strict=False):
            y = (y0 + y1) / 2
            x = x0 + bend(y)
            gone = 0.05 + max(np.clip(1.25 - np.hypot(x - hx, y - hy) / r, 0, 0.95) for hx, hy, r in holes)
            worn = 0.12 + 0.5 * min(1, gone)
            for wanted, across, along in ((side, y, x), (end, x, y)):
                if wanted:
                    past = (across - line(along)) / 105
                    gone, worn = max(gone, np.clip(0.42 + 0.55 * past, 0, 0.985)), max(worn, np.clip(0.55 + 0.5 * past, 0, 1))
            if rng.random() > gone:
                pebble(piece, x, y, deep, y1 - y0, np.arctan2(bend(y - 6) - bend(y + 6), 12), worn)
    return piece


def stray(seed):
    """Single stones of the old road that lie on the next cell: many beside the road, at -Y, few at the far side, some in twos and threes."""
    piece = Piece(seed, STONE_CM)
    rng = piece.rng
    for _ in range(26):
        x, y = rng.uniform(-195, 195), -200 + 330 * rng.random() ** 1.9
        for _ in range(int(rng.choice((1, 1, 2, 3)))):
            pebble(piece, x, y, rng.uniform(18, 27), rng.uniform(20, 36), rng.uniform(0, np.pi), rng.uniform(0.6, 1.0))
            x, y = x + rng.uniform(-34, 34), y + rng.uniform(8, 34)
            if y > 175 or abs(x) > 195:
                break
    return piece


def fallen(seed, reach):
    """What has broken off a stone road, on the ground beside it: slabs in halves and corners, tipped, half under the ash. `reach`: how far from the road, which
    ends at Y = 0; X is along it. Most of it lies over the road's own last hand, so that no straight cut is seen."""
    piece = Piece(seed, STONE_CM)
    rng = piece.rng

    def shard(x, y, size, z, tip):
        n = int(rng.integers(5, 8))
        turn = np.sort(2 * np.pi * (np.arange(n) + rng.uniform(-0.32, 0.32, n)) / n)
        edge = np.stack((np.cos(turn) * rng.uniform(0.9, 1.5), np.sin(turn)), 1) * rng.uniform(0.75, 1.1, (n, 1)) * size
        stone(piece, edge, 2.2, -9, (x, y, z), (rng.normal(0, tip), rng.normal(0, tip), rng.uniform(0, np.pi)), rng.uniform(1.6, 3.2), rng.uniform(0.40, 0.66), rng.uniform(0.2, 0.8), 0.5, 1.0, 0.6)

    x = -200.0
    while x < 196:
        size = rng.uniform(16, 37)
        shard(x + size, rng.uniform(-9, 11), size, rng.uniform(0.2, 1.8), 0.05)
        x += size * rng.uniform(1.25, 2.1)
    for _ in range(int(reach / 5)):
        share = rng.random() ** 1.5
        shard(rng.uniform(-190, 190), 10 + (reach - 24) * share, rng.uniform(9, 34) * (1 - 0.35 * share), rng.uniform(-2.4, 0.8) - 0.8 * share, 0.09)
    return piece


def chain(piece, line, long=21.0, r=2.4, around=6, k=12):
    """Real links along a line: each lies across the one before it."""
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    pitch = long - 2.3 * r
    half, w = long / 2 - r, 0.32 * long
    t, q = 2 * np.pi * np.arange(k) / k, 2 * np.pi * np.arange(around) / around
    for number, s in enumerate(np.arange(pitch / 2, run[-1], pitch)):
        at, ahead, behind = (np.array([np.interp(np.clip(s + d, 0, run[-1]), run, line[:, i]) for i in range(3)]) for d in (0, 8, -8))
        way = (ahead - behind) / np.linalg.norm(ahead - behind)
        side = np.cross(way, (0, 0, 1.0))
        side /= np.linalg.norm(side)
        roll = (number % 2) * np.pi / 2 + 0.6 + piece.rng.normal(0, 0.15)
        a = np.cos(roll) * side + np.sin(roll) * np.cross(side, way)
        b = np.cross(way, a)
        x, y = np.sign(np.cos(t)) * (half - w) * (np.abs(np.cos(t)) > 0.22) + w * np.cos(t), w * np.sin(t)
        c, d = np.cos(t), np.sin(t)
        ways = (np.cos(q)[None, :, None] * (c[:, None, None] * way + d[:, None, None] * a) + np.sin(q)[None, :, None] * b)
        points = at + x[:, None, None] * way + y[:, None, None] * a + r * ways
        place = np.stack(np.meshgrid(q * r, t * w, indexing="xy"), -1) + piece.rng.uniform(0, piece.picture, 2)
        first = piece.ring(points.reshape(-1, 3), ways.reshape(-1, 3), place.reshape(-1, 2), (piece.rng.uniform(0.40, 0.60), 0.95, 0))
        piece.faces += [(first + i * around + j, first + (i + 1) % k * around + j, first + (i + 1) % k * around + (j + 1) % around, first + i * around + (j + 1) % around) for i in range(k) for j in range(around)]


def rail(seed, over=True, fallen=False):
    """A beam along the road's side with spikes on it, and posts with a chain. `over`: whether its last chain hangs over to the next cell."""
    piece = Piece(seed, IRON_CM)
    rng = piece.rng
    cut = rng.uniform(-60, 60)
    for x0, x1 in ((-200, cut), (cut, 200)):
        stone(piece, oblong(x0 + 0.8, x1 - 0.8, 1, 29), 7 + rng.normal(0, 0.8), -44, lean=(0, 0, rng.normal(0, 0.004)), soft=1.6, tone=0.40)
        rivets(piece, [(x, 15, 7.6) for x in np.arange(x0 + 16, x1 - 8, 34.0)], 3.6, 2.4)
    for x in np.arange(-168, 190, 62.0):
        if rng.random() < 0.12:
            continue
        # A SPIKE on its outer side, bent up a little.
        turn = 2 * np.pi * np.arange(6) / 6
        line = np.array(((x, 28, -14), (x + rng.normal(0, 2), 48, -11), (x + rng.normal(0, 4), 70, rng.uniform(-2, 8))))
        rings = [piece.ring(p + np.c_[np.cos(turn) * r, np.zeros(6), np.sin(turn) * r], np.c_[np.cos(turn), np.full(6, 0.2), np.sin(turn)], np.c_[turn * r, np.full(6, p[1])], (0.42, 0.9, 0)) for p, r in zip(line, (5.5, 4.2, 0.5), strict=True)]
        piece.faces += [(a + (k + 1) % 6, a + k, b + k, b + (k + 1) % 6) for a, b in zip(rings, rings[1:], strict=False) for k in range(6)]
    for number, x in enumerate(POSTS):
        if fallen and number == 1:
            continue
        lean = (rng.normal(0, 0.03), rng.normal(0, 0.03), 0.78 + rng.normal(0, 0.05))
        stone(piece, oblong(-11, 11, -11, 11), 13, 5, (x, 15, 0), (0, 0, rng.normal(0, 0.05)), 1.2, 0.36)
        stone(piece, oblong(-6.5, 6.5, -6.5, 6.5), POST_HIGH, 8, (x, 15, 0), lean, 1.6, 0.42)
        stone(piece, oblong(-7.5, 7.5, -7.5, 7.5), POST_HIGH + 15, POST_HIGH - 2, (x, 15, 0), lean, 6.4, 0.46)

    def hang(x0, x1, sag, end=POST_HIGH - 12):
        t = np.linspace(0, 1, 24)
        chain(piece, np.c_[x0 + (x1 - x0) * t, np.full(24, 15.0), (POST_HIGH - 12) * (1 - t) + end * t - 4 * sag * t * (1 - t)])

    if fallen:
        # THE SECOND POST IS GONE and its chain lies on the beam.
        hang(POSTS[0], 60, 6, 9.5)
    else:
        hang(*POSTS, rng.uniform(20, 32))
        if over:
            hang(POSTS[1], POSTS[0] + CELL, rng.uniform(20, 32))
    return piece


def block(seed):
    """A broken piece of basalt, its top split aslant."""
    piece = Piece(seed, STONE_CM)
    rng = piece.rng
    # ONE LARGE PIECE and one or two that have split off it and stand lower.
    for share, away in ((1.0, 0.0), (0.62, 34.0), (0.48, 40.0))[: rng.integers(2, 4)]:
        n = int(rng.integers(7, 11))
        turn = 2 * np.pi * (np.arange(n) + rng.uniform(-0.3, 0.3, n)) / n
        edge = np.stack((np.cos(turn), np.sin(turn)), 1) * rng.uniform(30, 44, (n, 1)) * share * (1, rng.uniform(0.7, 1.0))
        where = rng.uniform(0, 2 * np.pi)
        top = 30 * share - away * 0.35
        stone(piece, edge, top, -50, (away * np.cos(where), away * np.sin(where), 0), (rng.normal(0, 0.16), rng.normal(0, 0.16), 0), rng.uniform(3, 6), 0.5, 0.0, rng.uniform(2, 7), rng.uniform(0.95, 1.2), 4.0)
    return piece


PIECES = {f"plates_{k}": (plates, 2510 + k) for k in range(1, 5)} | {f"slabs_{k}": (slabs, 2520 + k) for k in range(1, 4)}
PIECES |= {f"cobble_{k}": (cobble, 2530 + k) for k in range(1, 4)} | {f"cobble_side_{k}": (lambda s: cobble(s, side=True), 2560 + k) for k in range(1, 4)}
PIECES |= {f"cobble_end_{k}": (lambda s: cobble(s, end=True), 2570 + k) for k in range(1, 3)} | {f"cobble_stray_{k}": (stray, 2580 + k) for k in range(1, 4)}
PIECES |= {f"slabs_end_{k}": (lambda s: fallen(s, 190.0), 2590 + k) for k in range(1, 4)} | {f"slabs_edge_{k}": (lambda s: fallen(s, 34.0), 2600 + k) for k in range(1, 4)}
PIECES |= {"rail_1": (rail, 2541), "rail_2": (rail, 2542), "rail_end": (lambda s: rail(s, over=False), 2543), "rail_torn": (lambda s: rail(s, fallen=True), 2544)}
PIECES |= {f"block_{k}": (block, 2550 + k) for k in range(1, 7)}


def export(folder):
    import bpy

    folder.mkdir(parents=True, exist_ok=True)
    for name, (make, seed) in PIECES.items():
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.context.scene.unit_settings.scale_length = 0.01
        piece = make(seed)
        at, way, place, tint = piece.whole()
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(at.tolist(), [], piece.faces)
        if len(mesh.polygons) != len(piece.faces) or mesh.validate():
            raise RuntimeError(f"{name}: Blender dropped or changed a face")
        which = np.empty(len(mesh.loops), int)
        mesh.loops.foreach_get("vertex_index", which)
        mesh.uv_layers.new(name="UVMap").uv.foreach_set("vector", place[which].astype(np.float32).ravel())
        colour = mesh.color_attributes.new("Col", "FLOAT_COLOR", "CORNER")
        colour.data.foreach_set("color", np.c_[tint, np.ones(len(tint))][which].astype(np.float32).ravel())
        mesh.polygons.foreach_set("use_smooth", np.ones(len(mesh.polygons), bool))
        mesh.normals_split_custom_set_from_vertices(way.tolist())
        mesh.materials.append(bpy.data.materials.new("lava_road"))
        thing = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(thing)
        thing.select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="FACE",
                                 axis_forward="-Z", axis_up="Y", colors_type="LINEAR")
        print("LAVA file", name, "triangles", piece.triangles())


if __name__ == "__main__":
    if "--" in sys.argv:
        export(pathlib.Path(sys.argv[sys.argv.index("--") + 1]))
    else:
        for name, (make, seed) in PIECES.items():
            piece = make(seed)
            at, way, _, _ = piece.whole()
            # HOW MANY FACES LOOK THE WRONG WAY: their corners' own way against the one their order gives.
            wrong = sum(np.dot(np.cross(at[f[1]] - at[f[0]], at[f[2]] - at[f[0]]), way[list(f)].mean(0)) < 0 for f in piece.faces)
            print(name, "triangles", piece.triangles(), "wrong", wrong, "from", at.min(0).round(1), "to", at.max(0).round(1))
