"""The Corrupted Sentinel's ironwork as a smith would make it: every piece is a thing of its own with a thickness and rounded edges. No Blender in here.

    python sentinel_iron.py <folder>     writes the three pictures of the iron

THE BARREL is iron staves laid side by side and held by hoops, as the first cannon were made; its mouth has burst into tongues that bend outward. THE HOOPS
are bands whose end lies over their beginning, with two rivets through both; one has burst and its ends stand away. NAILS with four-sided heads go through
the flesh, and a CHAIN runs round the root from nail to nail; its torn end hangs down on two bones of its own.

The large forms are corners and faces. What is smaller than half a centimetre is in the pictures: the seams between the staves, the marks of the hammer, the
beads along the hoops' edges, pits and rust. A place on the iron is (turn, y, r): degrees round the barrel's axis, 0 at the outer side of the tail;
centimetres from the barrel's root; centimetres from the axis.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np
from field import noise, ridges
from sentinel_shapes import BONES, CHAIN, CHAINED, GUN, GUN_LONG, GUN_THICK, JOINTS, ROOT, unit

SIZE = 1024
#: Where on the picture each kind of piece lies: x, y, wide, high, all between 0 and 1.
BARREL, INSIDE, HOOP, ROD, KNOB = (0, 0.36, 1, 0.64), (0, 0.23, 1, 0.12), (0, 0.075, 0.6, 0.14), (0, 0.005, 0.6, 0.06), (0.62, 0.005, 0.06, 0.06)
#: The bare bone of the skull lies on the same picture, so that the creature needs no third one; so many dots for each centimetre.
BONE, BONE_FINE = (0.62, 0.075, 0.38, 0.145), 7.0
#: The barrel's lengthwise reach, and how wide a hoop is over its edges, in centimetres.
FROM, TO, OVER = -6.0, GUN_LONG, 18.0
#: The hoops: where each begins, how wide and how thick it is, where its end lies over its beginning, and by how much it leans.
HOOPS = ((28.0, 12.5, 2.6, 205, 0.8), (52.0, 11.0, 2.4, 96, -0.7), (74.5, 12.0, 2.8, 330, 0.5))
BURST = 1
#: The tears at the mouth: where, how deep, and how wide open at the edge in degrees. THE TONGUES, the one after its tear: by how many degrees it is bent
#: outward, and how much of its length has broken off.
TEARS = ((14, 27, 6), (70, 21, 5), (124, 17, 7), (171, 12, 4), (232, 31, 6), (300, 28, 5))
TONGUES = ((14, 0.0), (6, 11.0), (27, 2.0), (-9, 0.0), (96, 0.0), (20, 4.0))
SEAMS = np.array((3, 34, 71, 98, 133, 170, 196, 229, 263, 291, 327), float)


def at(turn, y, r):
    a = np.radians(turn)
    return np.stack(np.broadcast_arrays(np.sin(a) * r, GUN + np.asarray(y, float), ROOT[2] - np.cos(a) * r), -1)


def outside(turn, y):
    """How far the barrel's skin is from its axis, with its dents."""
    r = np.interp(y, (-6, 21, 23.5, 26, 70, 92, 108, 118), np.array((1.17, 1.20, 1.18, 1.0, 1.04, 1.12, 1.24, 1.32)) * GUN_THICK)
    for t, where, deep in ((50, 46, 2.6), (150, 69, 3.4), (268, 64, 2.8), (205, 20, 1.6)):
        off = (np.asarray(turn, float) - t + 180) % 360 - 180
        r = r - deep * np.exp(-((off * 0.32 / 7.5) ** 2) - ((y - where) / 8.0) ** 2)
    return r


class Iron:
    """All pieces together: corners, faces, where each face's corners lie on the picture, how each corner looks outward, how hot it can be, and its bone."""

    def __init__(self):
        self.corners, self.faces, self.places, self.ways, self.inner, self.bones, self.count = [], [], [], [], [], [], 0

    def add(self, points, quads, where, bone="gun", inner=0.0, out=None):
        """`quads`: lists of corner numbers. `where`: for each quad its corners' places. `out`: a point inside the piece, to turn the faces outward."""
        points = np.asarray(points, float)
        kept, spots = [], []
        for q, w in zip(quads, where, strict=True):
            row = [k for k, one in enumerate(q) if np.linalg.norm(points[one] - points[q[k - 1]]) > 1e-4]
            if len(row) > 2:
                kept.append([int(q[k]) for k in row])
                spots.append([tuple(w[k]) for k in row])
        ways = np.zeros_like(points)
        for q in kept:
            a = points[q]
            face = np.cross(a[1] - a[0], a[2] - a[0]) + (np.cross(a[2] - a[0], a[3] - a[0]) if len(q) == 4 else 0)
            ways[q] += face
        if out is not None and (ways * (points - out)).sum() < 0:
            ways, kept, spots = -ways, [q[::-1] for q in kept], [w[::-1] for w in spots]
        # corners that lie on one another look the same way
        _, same = np.unique(np.round(points, 3), axis=0, return_inverse=True)
        total = np.zeros((same.max() + 1, 3))
        np.add.at(total, same.ravel(), ways)
        ways = total[same.ravel()]
        self.corners.append(points)
        self.ways.append(ways / np.maximum(np.linalg.norm(ways, axis=1, keepdims=True), 1e-9))
        self.faces += [tuple(self.count + k for k in q) for q in kept]
        self.places += spots
        self.inner.append(np.broadcast_to(inner, (len(points),)).astype(float))
        self.bones += [bone] * len(points)
        self.count += len(points)

    def whole(self):
        share = np.zeros((self.count, len(BONES)))
        share[np.arange(self.count), [BONES.index(b) for b in self.bones]] = 1
        return np.vstack(self.corners), self.faces, self.places, np.vstack(self.ways), np.concatenate(self.inner), share


def inside_box(box, u, w):
    return np.stack(np.broadcast_arrays(box[0] + box[2] * np.asarray(u, float), box[1] + box[3] * np.asarray(w, float)), -1)


def net(rows, across, skip=()):
    """Faces between rows of corners, `rows` x `across`."""
    return [(r * across + c, r * across + c + 1, (r + 1) * across + c + 1, (r + 1) * across + c) for r in range(rows - 1) for c in range(across - 1) if (r, c) not in skip]


def tongues(rows, columns, which, open_at):
    """Where the skin and the hollow of the barrel lie, row by row: each tongue bends sharply near its root and is straight behind it, as iron does."""
    rng = np.random.default_rng(12)
    outer, inner, turns = [], [], []
    for (a, b, s), j in zip(columns, which, strict=True):
        turn = np.array([a + open_at(j, y) + (b - open_at(j + 1, y) - a - open_at(j, y)) * s for y in rows])
        bent, gone = TONGUES[j]
        root = TO - 0.8 * min(TEARS[j][1], TEARS[(j + 1) % 6][1]) - 2
        # THE BROKEN END: sharp teeth, no two alike, and as a whole it runs aslant.
        tooth = rng.uniform(2.5, 7.0) if round(s * 1000) % 2 or rng.random() < 0.35 else rng.uniform(-1.5, 0.8)
        end = TO - gone - tooth - 5.0 * (s - 0.5) * (-1) ** j
        flat = np.where(rows > root, root + (rows - root) * (end - root) / (TO - root), rows)
        far = np.linspace(0, max(flat[-1] - root, 0.1), 60)
        lean = np.radians(bent) * np.clip(far / far[-1] / 0.42, 0, 1) ** 0.8
        go = np.vstack(((0, 0), np.cumsum(np.stack((np.cos(lean[1:]), np.sin(lean[1:])), 1) * far[1], 0)))
        over = np.clip(flat - root, 0, None)
        ahead, out, tilt = (np.interp(over, far, k) for k in (go[:, 0], go[:, 1], lean))
        skin, y = outside(turn, np.minimum(flat, root)) * 0.5 + outside(turn, flat) * 0.5 + out, np.where(over > 0, root + ahead, flat)
        thick = np.interp(rows, (0, 40, 80, 100, 118), (6.5, 5.6, 4.9, 4.5, 4.2))
        # it keeps its breadth while it bends away from the axis
        middle = a + (b - a) / 2
        at_ = middle + (turn - middle) * (skin - out) / np.maximum(skin, 1)
        outer.append(at(at_, y, skin))
        inner.append(at(at_, y + thick * np.sin(tilt), skin - thick * np.cos(tilt)))
        turns.append(np.stack((turn, flat), 1))
    return (np.array(k).swapaxes(0, 1) for k in (outer, inner, turns))


def barrel(iron):
    mouth = TO - np.array((32, 27, 22, 17, 12.5, 8.5, 5, 2.2, 0))
    rows = np.concatenate(((FROM, 9, 21, 23.5, 26, 40, 48, 60, 69, 78), mouth))
    first = len(rows) - len(mouth)
    tears = np.array([t[0] for t in TEARS], float)
    # THE COLUMNS: on both sides of every tear one, and some between, unevenly.
    columns, which, rng = [], [], np.random.default_rng(5)
    for j, start in enumerate(tears):
        end = tears[(j + 1) % 6] + (360 if j == 5 else 0)
        many = max(5, round((end - start) / 7.5))
        for k in range(many + 1):
            columns.append((start, end, (k + (rng.uniform(-0.2, 0.2) if 0 < k < many else 0)) / many))
            which.append(j)
    columns, which = np.array(columns), np.array(which)
    across = len(columns)

    def open_at(j, y):
        """Half the gap at a tear. The crack does not run straight: both its sides wander together."""
        place, deep, wide = TEARS[j % 6]
        s = np.clip((y - (TO - deep)) / deep, 0, 1)
        return 0.5 * wide * s**0.6

    wander = {(j, y): 1.6 * np.sin(2.3 * y + 9.1 * j) * np.clip((y - (TO - TEARS[j][1])) / 6, 0, 1) for j in range(6) for y in rows}
    outer, inner, turn = tongues(rows, columns, which, open_at)
    for c, ((_, _, s), j) in enumerate(zip(columns, which, strict=True)):  # the crack's wandering, less and less away from the crack
        for r, y in enumerate(rows):
            shift = wander[j, y] * np.clip(1 - s * 2.5, 0, 1) + wander[(j + 1) % 6, y] * np.clip(1 - (1 - s) * 2.5, 0, 1)
            if shift:
                w = np.radians(shift)
                for net_ in (outer, inner):
                    x, z = net_[r, c, 0], net_[r, c, 2] - ROOT[2]
                    net_[r, c, 0], net_[r, c, 2] = x * np.cos(w) - z * np.sin(w), ROOT[2] + x * np.sin(w) + z * np.cos(w)

    def spots(box, r, c, high):
        return inside_box(box, 1 - (turn[r, c, 0] - 14) / 360, np.clip((turn[r, c, 1] - high[0]) / (high[1] - high[0]), 0, 1))

    quads = [q for q in net(len(rows), across) if which[q[0] % across] == which[q[1] % across]]
    iron.add(outer.reshape(-1, 3), quads, [[spots(BARREL, *divmod(k, across), (FROM, TO)) for k in q] for q in quads], out=at(0, 60, 0))
    deep = 5  # the hollow begins at the sixth row; behind it is the slag
    low = inner[deep:]
    start = len(iron.corners)
    iron.add(low.reshape(-1, 3), quads := [q for q in quads if q[2] < len(low) * across], [[spots(INSIDE, k // across + deep, k % across, (rows[deep], TO + 4)) for k in q] for q in quads], inner=1.0, out=at(0, 60, 0))
    iron.ways[start] = -iron.ways[start]  # it looks inward
    iron.faces[-len(quads) :] = [q[::-1] for q in iron.faces[-len(quads) :]]
    iron.places[-len(quads) :] = [w[::-1] for w in iron.places[-len(quads) :]]
    # THE SLAG that closes the hollow: a rough lid with a hump.
    ring = low[0][:-1]
    lid = np.vstack((ring, 0.5 * (ring + at(0, 0, 0)) * (1, 0, 1) + (0, 0, 0)))
    lid[len(ring) :] = [at(t, 47 + 3 * np.sin(3.3 * t), 8.0) for t in turn[deep, :-1, 0]]
    lid = np.vstack((lid, at(0, 51, 0)))
    m = len(ring)
    quads = [(k, (k + 1) % m, m + (k + 1) % m, m + k) for k in range(m)] + [(m + k, m + (k + 1) % m, 2 * m, 2 * m) for k in range(m)]
    place = [inside_box(INSIDE, k / m, 0.0) for k in range(m)] + [inside_box(INSIDE, k / m, 0.22) for k in range(m)] + [inside_box(INSIDE, 0.5, 0.4)]
    iron.add(lid, quads, [[place[k] for k in q] for q in quads], inner=1.0, out=at(0, 0, 0))
    # THE BROKEN EDGE between skin and hollow: rough flat faces with sharp corners, each a piece of its own, along the mouth and up both sides of every tear.
    for j in range(6):
        own = np.flatnonzero(which == j)
        up, down = ([r for r in range(first, len(rows)) if rows[r] >= TO - TEARS[k % 6][1] - 5] for k in (j, j + 1))
        path = [(r, own[0]) for r in up[:-1]] + [(len(rows) - 1, c) for c in own] + [(r, own[-1]) for r in down[-2::-1]]
        a, b = np.array([outer[p] for p in path]), np.array([inner[p] for p in path])
        body = np.array([outer[max(r - 2, 0), own[len(own) // 2]] for r, _ in path])
        for k in range(len(path) - 1):
            points = np.array((a[k], a[k + 1], b[k + 1], b[k]))
            if np.linalg.norm(points[0] - points[1]) < 0.05:
                continue
            u = rng.uniform(0, 0.9)
            place = inside_box(ROD, (u, u + 0.06, u + 0.06, u), (0.45, 0.45, 0.85, 0.85))
            iron.add(points, [(0, 1, 2, 3)], [list(place)], out=points.mean(0) - unit(points.mean(0) - (body[k] + body[k + 1]) / 2))


def hoop(iron, k):
    """A band round the barrel. Its section: up one side, a narrow slope, the flat top, a slope, down the other side."""
    start, wide, thick, lap, lean = HOOPS[k]
    burst = k == BURST
    turns = np.linspace(0, 258, 20) if burst else np.concatenate((np.linspace(0, 330, 25), (345, 352, 358, 372, 386)))
    section = np.array(((0.0, -1.5), (0.0, thick - 0.75), (0.75, thick), (wide - 0.75, thick), (wide, thick - 0.75), (wide, -1.5)))
    along = np.concatenate(((0,), np.cumsum(np.linalg.norm(np.diff(section, axis=0), axis=1))))
    points = []
    for t in turns:
        turn, y = lap + t, start + lean * np.sin(np.radians(t + 40)) + 0.35 * np.sin(3 * np.radians(t) + k)
        lift = 0.0
        if burst:
            off = np.clip(np.maximum(32 - t, t - 222) / 34, 0, 1)
            lift = (13.0 if t > 129 else 8.0) * off**1.7
            y += (3.0 if t > 129 else -2.0) * off**2
        elif t > 340:
            lift = (thick + 0.15) * np.clip((t - 345) / 10, 0, 1)
        under = max(outside(turn, y + s) for s in (0, wide / 2, wide))
        points.append(at(turn, y + section[:, 0], under + 0.1 + lift + section[:, 1]))
    points = np.array(points)
    if burst:  # torn, not cut: each end is ragged
        for end, way in ((0, -1), (-1, 1)):
            step = way * unit(points[-1 if end else 0, 2] - points[-2 if end else 1, 2])
            points[end] += (np.array((1.6, 1.6, 1.6, -0.9, -0.9, -0.9))[:, None] * step) * way
    rows, across = points.shape[:2]
    quads = net(rows, across)
    where = lambda n: inside_box(HOOP, turns[n // across] / 400, along[n % across] / OVER)  # noqa: E731
    iron.add(points.reshape(-1, 3), quads, [[where(n) for n in q] for q in quads], out=at(0, start, 0))
    for end, other in ((0, 1), (rows - 1, rows - 2)):  # the ends are closed
        iron.add(points[end], [(0, 1, 4, 5), (1, 2, 3, 4)], [[inside_box(ROD, 0.1 * n, 0.5) for n in range(4)]] * 2, out=points[other].mean(0))
    for t in ((55, 92, 131, 168, 206) if burst else (16, 62, 108, 160, 205, 251, 300, 365, 379)):
        turn = lap + t
        y = start + lean * np.sin(np.radians(t + 40)) + 0.35 * np.sin(3 * np.radians(t) + k) + (wide * (0.5 + 0.06 * np.sin(5 * t)))
        lift = 2 * thick + 0.15 if t > 355 else thick
        top = max(outside(turn, y + s) for s in (-wide / 2, 0, wide / 2)) + 0.1 + lift
        rivet(iron, at(turn, y, top - 0.15), at(turn, y, top + 1) - at(turn, y, top), 2.35 + 0.25 * np.sin(7 * t), 1.35)


def ring_of(place, way, r, sides, twist=0.0):
    way = unit(way)
    a = unit(np.cross((0, 1, 0) if abs(way[1]) < 0.9 else (1, 0, 0), way))
    b = np.cross(way, a)
    w = 2 * np.pi * np.arange(sides) / sides + twist
    return place + r * (np.cos(w)[:, None] * a + np.sin(w)[:, None] * b), np.stack((np.cos(w), np.sin(w)), 1)


def rivet(iron, place, way, r, high, sides=8, bone="gun"):
    """A head beaten round: a short upright edge, a dome, a flattened top."""
    way = unit(way)
    rings = [ring_of(place + way * high * h, way, r * s, sides) for h, s in ((0.0, 1.0), (0.45, 0.95), (0.88, 0.62))]
    points = np.vstack([p for p, _ in rings] + [place + way * high])
    spots = [inside_box(KNOB, 0.5 + 0.48 * s * k[:, 0], 0.5 + 0.48 * s * k[:, 1]) for (_, k), s in zip(rings, (1.0, 0.86, 0.5), strict=True)] + [inside_box(KNOB, 0.5, 0.5)[None]]
    spots = np.vstack(spots)
    quads = [(j * sides + k, j * sides + (k + 1) % sides, (j + 1) * sides + (k + 1) % sides, (j + 1) * sides + k) for j in range(2) for k in range(sides)]
    quads += [(2 * sides + k, 2 * sides + (k + 1) % sides, 3 * sides, 3 * sides) for k in range(sides)]
    iron.add(points, quads, [[spots[n] for n in q] for q in quads], bone, out=place - way)


def nail(iron, foot, tip, wide, twist):
    """A forged nail: a four-sided shank and a head of four beaten faces, each a face of its own so that its edges are sharp."""
    way = unit(tip - foot)
    low, high = ring_of(foot, way, 1.5, 4, twist)[0], ring_of(tip, way, 1.8, 4, twist)[0]
    under, rim, top = (ring_of(tip + way * h, way, wide * s, 4, twist)[0] for h, s in ((-0.2, 0.96), (0.8, 1.0), (1.9, 0.42)))
    peak = tip + way * 2.4
    for a, b in ((low, high), (under, rim), (rim, top)):
        for k in range(4):
            n = (k + 1) % 4
            iron.add((a[k], a[n], b[n], b[k]), [(0, 1, 2, 3)], [inside_box(ROD, (0.1 + 0.2 * k, 0.17 + 0.2 * k, 0.17 + 0.2 * k, 0.1 + 0.2 * k), (0.2, 0.2, 0.8, 0.8))], out=(foot + tip) / 2)
    iron.add((*top, peak), [(0, 1, 4, 4), (1, 2, 4, 4), (2, 3, 4, 4), (3, 0, 4, 4)], [inside_box(KNOB, (0.2, 0.8, 0.5, 0.5), (0.2, 0.2, 0.7, 0.7))] * 4, out=tip)
    iron.add((*high, *under), [(k, (k + 1) % 4, 4 + (k + 1) % 4, 4 + k) for k in range(4)], [inside_box(ROD, (0.1, 0.2, 0.2, 0.1), (0.2, 0.2, 0.8, 0.8))] * 4, out=tip + way)


#: One link: half its length between the middles of its ends, half its breadth, and how thick the rod is; from link to link is what is left inside.
LINK, BROAD, ROD_THICK = 4.0, 3.9, 1.65
PITCH = 2 * (LINK + BROAD) - 2 * ROD_THICK - 0.2


def link(iron, middle, way, out, bone="gun", worn=0):
    """A rod bent to a long ring and welded: fourteen pieces round, seven sides."""
    way = unit(way)
    out = unit(out - way * (np.asarray(out) @ way))
    side = np.cross(way, out)
    bends = np.radians((0, 30, 60, 90, 90, 120, 150, 180, 210, 240, 270, 270, 300, 330))
    ends = np.array((1, 1, 1, 1, -1, -1, -1, -1, -1, -1, -1, 1, 1, 1))
    points, sides, many = [], 7, len(ends)
    for k, (a, end) in enumerate(zip(bends, ends, strict=True)):
        ray = np.cos(a) * way + np.sin(a) * side
        centre = middle + way * LINK * end + ray * BROAD
        thick = ROD_THICK * (1.16 if k == (4 + worn) % many else 1.0)  # where it was welded it is thicker
        w = 2 * np.pi * (np.arange(sides) + 0.5) / sides
        points.append(centre + thick * (np.cos(w)[:, None] * ray + np.sin(w)[:, None] * out))
    points = np.vstack(points)
    quads, where = [], []
    for k in range(many):
        for s in range(sides):
            n, e = (k + 1) % many, (s + 1) % sides
            quads.append((k * sides + s, k * sides + e, n * sides + e, n * sides + s))
            where.append(inside_box(ROD, np.array((k, k, k + 1, k + 1)) / many * 0.32 + 0.33 * (worn % 3), np.array((s, s + 1, s + 1, s)) / sides))
    before = len(iron.faces)
    iron.add(points, quads, where, bone)
    centre = np.repeat(points.reshape(many, sides, 3).mean(1), sides, 0)
    if (iron.ways[-1] * (points - centre)).sum() < 0:
        iron.ways[-1] = -iron.ways[-1]
        iron.faces[before:] = [f[::-1] for f in iron.faces[before:]]
        iron.places[before:] = [w[::-1] for w in iron.places[before:]]


#: The nails: turn and place along the barrel. The chain runs from the first to the second and hangs down from there.
NAILS = ((-62, 3.0), (CHAINED, 9.0), (150, 13.0), (213, 4.0))


def chain(iron):
    many = 9
    t = np.linspace(NAILS[0][0], NAILS[1][0], 200)
    r = 1.40 * GUN_THICK + 1.2 * np.sin(np.radians(t * 3.1))
    line = at(t, np.linspace(NAILS[0][1], NAILS[1][1], 200) + 3.5 * np.sin(np.pi * np.linspace(0, 1, 200)), r)
    far = np.concatenate(((0,), np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))))
    many = int(far[-1] // PITCH)
    for k in range(many):
        s = (k + 0.5) / many * far[-1]
        p, q = (np.array([np.interp(s + d, far, line[:, j]) for j in range(3)]) for d in (-3, 3))
        out = ((p + q) / 2 - at(0, 0, 0)) * (1, 0, 1)
        flat = np.radians(38 if k % 2 else -52)
        out = unit(out)
        link(iron, (p + q) / 2, q - p, np.cos(flat) * out + np.sin(flat) * np.cross(unit(q - p), out), worn=k)
    # WHAT HANGS: built straight outward from the nail, and turned downward by its two bones.
    way = unit(JOINTS["chain_2"] - JOINTS["chain_1"])
    for k in range(6):
        place = JOINTS["chain_1"] + way * (PITCH * (k + 0.45))
        link(iron, place, way, (0, 1, 0) if k % 2 else np.cross(way, (0, 1, 0)), "chain_1" if k < CHAIN // PITCH else "chain_2", worn=k + 1)


def made():
    iron = Iron()
    barrel(iron)
    for k in range(len(HOOPS)):
        hoop(iron, k)
    for n, (turn, y) in enumerate(NAILS):
        nail(iron, at(turn, y + 1.5, GUN_THICK * 0.95), at(turn + 3, y, GUN_THICK * 1.53), 3.4, 0.5 + n)
    chain(iron)
    return iron.whole()


# the pictures -------------------------------------------------------------------------------------------------------------


def step(x, low, high):
    x = np.clip((x - low) / (high - low), 0, 1)
    return x * x * (3 - 2 * x)


#: Turned so that the grid of the noise does not run along the picture.
ASLANT = np.linalg.qr(np.array(((0.62, 0.35, 0.70), (-0.51, 0.86, 0.12), (0.33, -0.44, 0.83))))[0]


def beaten(p, size, seed):
    """The marks of the hammer: shallow hollows that meet in soft ridges. Between 0 in a hollow's middle and 1 on a ridge."""
    cell = np.floor(p / size).astype(int)
    best = np.full(p.shape[:-1], 9.0)
    for a in range(-1, 2):
        for b in range(-1, 2):
            for c in range(-1, 2):
                k = cell + (a, b, c)
                spot = np.stack([(np.sin(k @ np.array(w) + seed * s) * 43758.5453) % 1 for w, s in (((12.9898, 78.233, 37.719), 1), ((39.346, 11.135, 83.155), 2), ((73.156, 52.235, 9.151), 3))], -1)
                best = np.minimum(best, (((k + spot) - p / size) ** 2).sum(-1))
    return np.clip(best, 0, 1)


def skin(p, seed):
    """Forged iron anywhere: its height in centimetres, and how much rust sits there."""
    scale = noise(p @ ASLANT, 2.6, seed) + 0.5 * noise(p @ ASLANT, 1.1, seed + 1)
    pits = step(noise(p @ ASLANT, 0.8, seed + 2) + 0.6 * noise(p, 4.5, seed + 3), 0.55, 1.15)
    lift = 0.20 * beaten(p, 4.2, seed) + 0.035 * step(scale, 0.0, 0.35) - 0.09 * pits + 0.02 * noise(p, 0.45, seed + 4)
    rust = np.clip(0.42 + 0.7 * noise(p, 9, seed + 5) + 0.45 * noise(p, 2.2, seed + 6) + 0.5 * pits, 0, 1)
    return lift, rust


def tinted(p, lift, rust, wear, soot, seed):
    """Colour, how rough, and how open: black scale, rust in the hollows, bright metal where it is rubbed."""
    fine = noise(p, 0.7, seed + 9)
    colour = np.array((0.040, 0.041, 0.046)) * (1 + 0.35 * noise(p, 5, seed + 7) + 0.15 * fine)[..., None]
    share = (step(rust, 0.45, 0.95) * 0.8)[..., None]
    colour = colour * (1 - share) + np.array((0.105, 0.040, 0.017)) * (1 + 0.5 * fine)[..., None] * share
    bright = (np.clip(wear, 0, 1) * np.clip(0.75 + 0.8 * noise(p, 1.6, seed + 8), 0, 1))[..., None]
    colour = colour * (1 - bright) + np.array((0.30, 0.295, 0.29)) * bright
    colour = colour * (1 - 0.8 * soot[..., None])
    rough = 0.52 + 0.30 * share[..., 0] - 0.22 * bright[..., 0] + 0.10 * fine + 0.2 * soot
    return np.clip(colour, 0, 1), np.clip(rough, 0.15, 1)


def grid(box):
    wide, high = round(box[2] * SIZE), round(box[3] * SIZE)
    return np.meshgrid((np.arange(wide) + 0.5) / wide, (np.arange(high) + 0.5) / high)


def round_place(turn, y, r):
    return np.stack((np.sin(np.radians(turn)) * r, y, np.cos(np.radians(turn)) * r), -1)


def _barrel():
    u, w = grid(BARREL)
    turn, y = 14 + 360 * (1 - u), FROM + (TO - FROM) * w
    p = round_place(turn, y, 18.5)
    lift, rust = skin(p, 11)
    # THE STAVES: eleven, none as broad as the next, each a little higher or lower, with a dark open seam between them.
    wander = turn + 1.1 * noise(np.stack((0 * y, y, np.floor(turn / 30)), -1), 17, 3)
    off = (wander[..., None] - SEAMS + 180) % 360 - 180
    near = np.abs(off).min(-1) * 0.323
    own = np.argmin(np.where(off >= 0, off, 999), -1)
    front = y > 26.5
    seam = np.where(front, near, 9.0)
    lift += np.where(front, np.array((0, 0.22, -0.1, 0.16, 0.05, -0.12, 0.2, 0, 0.14, -0.08, 0.1))[own] * step(near, 0, 0.6) + 0.12 * step(near, 0.2, 1.6), 0)
    lift -= 0.55 * np.exp(-((seam / 0.32) ** 2))
    shade = 1 - 0.75 * np.exp(-((seam / 0.5) ** 2))
    rust = rust + 0.4 * np.exp(-((seam / 1.6) ** 2))
    wear = 0.75 * step(near, 0.45, 0.65) * step(-near, -1.25, -0.75) * front * step(noise(p, 7, 31), -0.1, 0.5)
    for start, wide, *_ in HOOPS:  # dirt and shadow at the hoops' feet
        edge = np.maximum(np.abs(y - start - wide / 2) - wide / 2, 0)
        shade *= 1 - 0.6 * np.exp(-edge / 1.3)
        rust += 0.5 * np.exp(-edge / 2.2)
    for turn0, y0, turn1, y1 in ((40, 70, 62, 88), (190, 90, 214, 66), (280, 30, 262, 47), (120, 28, 128, 60), (330, 95, 344, 70)):  # deep cuts, one a claw's
        a, b = np.array((turn0 * 0.32, y0)), np.array((turn1 * 0.32, y1))
        here = np.stack(((turn % 360) * 0.32, y), -1) - a
        s = np.clip(here @ (b - a) / ((b - a) @ (b - a)), 0, 1)
        far = np.linalg.norm(here - s[..., None] * (b - a), axis=-1)
        cut = np.exp(-((far / (0.45 * np.sin(np.pi * np.clip(s, 0.03, 0.97)) + 0.05)) ** 2))
        lift -= 0.4 * cut
        wear += 0.8 * np.exp(-(((far - 0.55) / 0.3) ** 2)) * (s > 0.02) * (s < 0.98)
    lip = step(y, TO - 9, TO - 1)
    wear += 0.25 * lip * step(noise(p, 2.5, 33), 0.1, 0.5) + 0.35 * step(beaten(p, 4.2, 11), 0.45, 0.8) * step(noise(p, 11, 35), 0.0, 0.5)
    soot = np.clip(step(y, TO - 34, TO - 4) * (0.55 + 0.6 * noise(p, 7, 36)), 0, 0.9) * (1 - 0.5 * np.clip(wear, 0, 1))
    colour, rough = tinted(p, lift, rust, wear, soot, 11)
    return lift, colour, rough, shade, 0 * y, (SIZE / (360 * 0.323), round(BARREL[3] * SIZE) / (TO - FROM))


def _inside():
    """Slag that has run and set: lumps, and between them it glows. The deeper in, the more."""
    u, w = grid(INSIDE)
    p = round_place(360 * u, 70 * w, 13.0)
    lumps = ridges(p, 9, 41)
    lift = 1.0 * (1 - lumps) + 0.25 * noise(p, 2.2, 42)
    colour = np.array((0.030, 0.026, 0.025)) * (1 + 0.6 * noise(p, 2.0, 43))[..., None]
    colour = colour + np.array((0.05, 0.022, 0.012)) * (step(w, 0.55, 0.95) * np.clip(0.6 + noise(p, 6, 45), 0, 1))[..., None]
    heat = step(lumps + 0.10 * noise(p, 1.6, 44), 0.60, 0.92) * (1 - step(w, 0.25, 0.80)) ** 0.8
    return lift, colour, 0.85 + 0 * u, np.clip(0.6 + 0.5 * (1 - lumps), 0, 1) * (1 - 0.3 * w), np.clip(heat, 0, 1), (SIZE / 82, round(INSIDE[3] * SIZE) / 78)


def _hoop():
    u, w = grid(HOOP)
    far, s = 400 * 0.36 * u, OVER * w
    p = np.stack((far, s, 0 * s), -1)
    lift, rust = skin(p, 51)
    # `s` runs over the section: up the side, over the edge, across the top, down again. A bead lies along each edge of the top.
    side = 3.6
    middle = np.abs(s - (side + 6.0)) - 5.0
    lift += 0.16 * np.exp(-(((middle + 0.8) / 0.55) ** 2)) - 0.10 * np.exp(-(((middle + 2.0) / 0.5) ** 2))
    wear = 0.95 * np.exp(-(((middle + 0.55) / 0.55) ** 2)) * step(noise(p, 6, 53), -0.55, 0.15) + 0.4 * step(noise(p * (0.15, 1, 1), 1.0, 54), 0.5, 0.8)
    shade = np.where((s < 2.2) | (s > 2 * side + 9.0), 0.55, 1.0)
    colour, rough = tinted(p, lift, rust, wear, 0 * u, 51)
    return lift, colour, rough, shade, 0 * u, (u.shape[1] / (400 * 0.36), u.shape[0] / OVER)


def _rod():
    u, w = grid(ROD)
    p = np.stack((90 * u, 10 * w, 0 * u), -1)
    lift, rust = skin(p, 61)
    wear = 0.7 * step(noise(p, 3.0, 63), 0.1, 0.6) + 0.35 * np.exp(-(((w - 0.45) / 0.12) ** 2))
    colour, rough = tinted(p, lift, rust, wear, 0 * u, 61)
    return 0.7 * lift, colour, rough, 1 - 0.25 * step(-np.abs(w - 0.5), -0.5, -0.42), 0 * u, (u.shape[1] / 90, u.shape[0] / 10)


def _knob():
    u, w = grid(KNOB)
    p = np.stack((5 * u, 5 * w, 0 * u), -1)
    lift, rust = skin(p, 71)
    r = np.hypot(u - 0.5, w - 0.5) * 2
    colour, rough = tinted(p, lift, rust * (0.5 + 0.6 * r), 0.9 * (1 - step(r, 0.30, 0.72)), 0 * u, 71)
    return lift, colour, rough, 1 - 0.6 * step(r, 0.72, 1.0), 0 * u, (u.shape[1] / 5, u.shape[0] / 5)


def _bone():
    """Old bone that has been in a fire: pale, with fine cracks, stained brown in its pores and black where it burned."""
    u, w = grid(BONE)
    p = np.stack((u.shape[1] / BONE_FINE * u, u.shape[0] / BONE_FINE * w, 0 * u + 3), -1) @ ASLANT
    cracks = step(ridges(p, 9, 81, 2), 0.86, 0.985)
    grain = noise(p * (1, 0.3, 1), 0.9, 83)
    pores = 0.6 * step(noise(p, 0.55, 84) + 0.8 * noise(p, 5, 85), 0.75, 1.3)
    lift = 0.16 * noise(p, 4.5, 86) - 0.34 * cracks - 0.10 * pores + 0.03 * grain
    stain = np.clip(0.30 + 0.75 * noise(p, 8, 87) + 0.3 * noise(p, 2.4, 88), 0, 1)[..., None]
    colour = np.array((0.50, 0.425, 0.315)) * (1 - stain) + np.array((0.25, 0.170, 0.095)) * stain
    colour = colour * (1 + 0.10 * grain)[..., None] * (1 - 0.80 * cracks - 0.45 * pores * (1 - cracks))[..., None]
    burnt = step(noise(p, 10, 89), 0.35, 0.8)[..., None]
    colour = colour * (1 - 0.7 * burnt)
    return lift, np.clip(colour, 0, 1), 0.62 + 0.15 * stain[..., 0], 1 - 0.4 * cracks, 0 * u, (BONE_FINE, BONE_FINE)


def pictures():
    """Colour, normal, and (rough, shade, heat), the first row at the bottom, as `imp_pictures.pictures`."""
    colour, normal, third = np.ones((SIZE, SIZE, 3)) * 0.04, np.ones((SIZE, SIZE, 3)) * (0.5, 0.5, 1), np.ones((SIZE, SIZE, 3)) * (0.7, 1, 0)
    for box, one in ((BARREL, _barrel), (INSIDE, _inside), (HOOP, _hoop), (ROD, _rod), (KNOB, _knob), (BONE, _bone)):
        lift, tint, rough, shade, heat, (wide, high) = one()
        x, y = round(box[0] * SIZE), round(box[1] * SIZE)
        here = slice(y, y + lift.shape[0]), slice(x, x + lift.shape[1])
        up, across = np.gradient(lift)
        way = np.stack((-across * wide, up * high, np.ones_like(lift)), -1)
        normal[here] = way / np.linalg.norm(way, axis=-1, keepdims=True) * 0.5 + 0.5
        colour[here], third[here] = tint, np.stack((rough, shade, heat), -1)
    return colour, normal, third


def main():
    import imp_pictures

    folder = pathlib.Path(sys.argv[1])
    for name, picture in zip(("colour", "normal", "rough_shade_heat"), pictures(), strict=True):
        imp_pictures.save(folder / f"sentinel_iron_{name}.png", imp_pictures.to_file(picture) if name == "colour" else picture)


if __name__ == "__main__":
    main()
