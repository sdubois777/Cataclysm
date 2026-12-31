"""What is laid on the body and not draped: the wraps round foot and shin, the cord round the waist, the lace at the neck.

Used by `player_clothes.py` inside Blender. Every count is a constant (`fine` times finer in the net the pictures are made from), so
the points are the same in the same order on every body. Lengths are centimetres.
"""

from __future__ import annotations

import numpy as np
import player_clothes_body as pb

try:
    from mathutils import Vector
except ImportError:         # outside Blender only the numbers above the nets are of use
    Vector = None

ROUND, ACROSS = 20, 3           # a wrap: places in one turn, places over its breadth
TOP = 41.6                      # where the wraps end, under the knee
CLOTH = 0.17                    # how thick a strip is seen
CORD, SIDES, LOOP, END, KNOT = 0.72, 5, 32, 11, 18      # cord: radius, sides, places in a turn, in an end, in the knot


def eased(x, low, high):
    t = np.clip((np.asarray(x, float) - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def noise(seed, a, b, sizes):
    """Quiet noise over two arrays of places (cm), with one wave length for each of `sizes` (along, across)."""
    r, out = np.random.default_rng(seed), 0
    for (la, lb), share in sizes:
        for _ in range(5):
            out = out + share * np.sin(2 * np.pi * (a / la * r.uniform(0.7, 1.4) + b / lb * r.uniform(-1.3, 1.3)) + r.uniform(0, 7)) / 2.2
    return out


class LegWay:
    """The way a wrap goes: from the middle of the foot over the instep to under the knee. At each place `s` a plane with a middle."""

    def __init__(self, body: pb.Body, tree, side: int):
        self.side = side
        mask = body.trunk & (body.corners[:, 0] * side > 0)
        knots = []          # s, middle, how far the plane leans (0 shin, 90 foot)
        foot, ball = body.at["foot_l"].copy(), body.at["ball_l"].copy()
        c = body.corners[mask & (body.corners[:, 2] < 14)].copy()
        c[:, 0] *= side
        for y in np.linspace(ball[1] + 3.2, foot[1] - 6.0, 5):
            own = c[(np.abs(c[:, 1] - y) < 1.0) & (c[:, 2] < 12)]
            knots.append((0.5 * (own[:, 0].min() + own[:, 0].max()), y, 0.5 * own[:, 2].max(), 90.0))
        for z in np.linspace(11.0, TOP + 1.5, 12):
            p = pb.hull(body.cut(z, mask) * (side, 1))
            knots.append((*(0.5 * (p.min(0) + p.max(0))), z, 0.0))
        knots = np.array(knots)
        self.places, self.lean = knots[:, :3], knots[:, 3]
        self.s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(self.places, axis=0), axis=1))])
        self.foot_end, self.shin = self.s[4], self.s[5]
        self.long = self.s[-1]
        self.sg = np.arange(-2.0, self.long + 2.0, 0.5)
        self.pg = np.linspace(0, 2 * np.pi, 72, endpoint=False)
        reach = np.zeros((len(self.sg), 72))
        for i, s in enumerate(self.sg):
            for j, way in enumerate(self.ways(np.full(72, s), self.pg)):
                mid = self.middle(s)
                hit = tree.ray_cast(Vector((mid[0] * side, mid[1], mid[2])), Vector((way[0] * side, way[1], way[2])), 14.0)
                reach[i, j] = hit[3] if hit[3] is not None else np.nan
        for i in range(len(reach)):
            ok = ~np.isnan(reach[i])
            reach[i] = np.interp(self.pg, self.pg[ok], reach[i, ok], period=2 * np.pi)
        drawn = reach.copy()                # linen drawn tight does not follow every hollow
        foot = (self.sg < self.shin + 1.0)[:, None]
        for _ in range(3):
            for k in range(10):
                if k == 0:
                    close = drawn.copy()
                drawn = (np.roll(drawn, 1, 1) + 2 * drawn + np.roll(drawn, -1, 1)) / 4
                drawn[1:-1] = (drawn[:-2] + 2 * drawn[1:-1] + drawn[2:]) / 4
            drawn = np.maximum(np.where(foot, close, drawn), reach + 0.12)
        z = np.interp(self.sg, self.s, self.places[:, 2])
        self.top = drawn + 0.55 * eased(z, 36.0, 39.5)[:, None] * (self.sg > self.shin)[:, None]       # room for the trousers' ends

    def middle(self, s):
        return np.stack([np.interp(s, self.s, self.places[:, k]) for k in range(3)], -1)

    def ways(self, s, turn):
        lean = np.radians(np.interp(s, self.s, self.lean))
        first = np.stack([0 * lean, -np.cos(lean), np.sin(lean)], -1)
        return np.cos(turn)[..., None] * first + np.sin(turn)[..., None] * np.array([1.0, 0, 0])

    def read(self, s, turn):
        i = np.clip((s - self.sg[0]) / 0.5, 0, len(self.sg) - 1.001)
        j = (turn % (2 * np.pi)) / (2 * np.pi) * 72
        i0, j0 = i.astype(int), j.astype(int) % 72
        a, b = i - i0, j - np.floor(j)
        t = self.top
        return (1 - a) * ((1 - b) * t[i0, j0] + b * t[i0, (j0 + 1) % 72]) + a * ((1 - b) * t[i0 + 1, j0] + b * t[i0 + 1, (j0 + 1) % 72])

    def skin(self, s, turn):
        return self.middle(s) + self.ways(s, turn) * self.read(np.clip(s, self.sg[0] + 0.1, self.sg[-1] - 0.1), turn)[:, None]

    def raise_to(self, low_s, high_s, turn, height):
        """What lies on the leg has grown to `height` between two places of one direction."""
        j = int(round((turn % (2 * np.pi)) / (2 * np.pi) * 72)) % 72
        own = (self.sg >= low_s) & (self.sg <= high_s)
        if own.any():
            self.top[own, j] = np.maximum(self.top[own, j], np.interp(self.sg[own], *height))


def way_of_the_strip(leg: LegWay, seed):
    """Turns of the strip: at each half turn, where its middle lies. Twice it crosses over the instep and leaves the heel free."""
    r = np.random.default_rng(seed)
    f, a = leg.foot_end, leg.shin
    stops = [1.6, 3.9, 6.0, a + 0.4, f - 1.4, a + 1.0, a + 3.6]
    pitch = np.array([3.5, 3.1, 4.0, 3.3, 3.7, 3.0, 3.9, 3.4])
    pitch = pitch * (leg.long - 3.6 - stops[-1]) / pitch.sum()
    stops += list(stops[-1] + np.cumsum(pitch))
    return np.array(stops) + np.concatenate([[0] * 6, r.uniform(-0.35, 0.35, len(stops) - 7), [0]])


def wraps(body: pb.Body, tree, f: int):
    """Both legs' wraps: points, faces, and for each point (turn, place round, place over the breadth)."""
    points, faces = [], []
    for side in (1, -1):
        leg = LegWay(body, tree, side)
        stops = way_of_the_strip(leg, 40 + side)
        turns = len(stops) - 1
        count = turns * ROUND * f + 1
        t = np.arange(count) / (ROUND * f)
        turn = np.pi + 2 * np.pi * t                # begins and ends at the sole and at the back of the leg
        # between two stops the strip goes over evenly, but keeps longer to each where it crosses the instep
        k = np.minimum(t.astype(int), turns - 1)
        u = t - k
        jump = np.abs(stops[k + 1] - stops[k]) > 6.5
        u = np.where(jump, eased(u, 0.12, 0.88), u)
        s = stops[k] * (1 - u) + stops[k + 1] * u
        r = np.random.default_rng(70 + side)
        breadth = np.interp(t, np.arange(turns + 1), r.uniform(4.6, 7.0, turns + 1))
        breadth *= np.interp(t, [0, 3, 4, 6, 7, turns - 0.6, turns], [0.8, 0.85, 0.72, 0.72, 0.95, 1.0, 0.45])
        slant = np.interp(t, np.arange(turns + 1), r.uniform(0.2, 1.0, turns + 1)) * eased(t, 5, 7) * (1 - eased(t, turns - 1.2, turns))
        s += slant * np.sin(turn + np.interp(t, np.arange(turns + 1), np.cumsum(r.uniform(-1.4, 1.4, turns + 1))))
        # between foot and shin the planes stand like a fan: at the heel's side the strip would grow as broad as the fan
        spread = np.linalg.norm(leg.skin(s + 1.5, turn) - leg.skin(s - 1.5, turn), axis=1) / 3.0
        breadth = breadth / np.clip(np.convolve(np.pad(spread, 2 * f, mode="edge"), np.ones(4 * f + 1) / (4 * f + 1), "valid"), 0.75, 3.5)
        s += 0.35 * noise(5 + side, t * 24, 0 * t, [((24, 1), 1.0)])
        across = ACROSS * f
        q = np.concatenate([[0.0], np.linspace(0, 1, across)])      # the first point is the lower edge's inner side
        base = len(points)
        long = 20 * t
        rows = []
        for i in range(count):
            # the upper edge stays, the lower goes over the strip before
            where = s[i] + (q - 0.5) * breadth[i]
            under = leg.read(np.clip(where, -1.9, leg.long + 1.8), np.full(len(q), turn[i]))
            flat = under.copy()
            flat[1:] = np.maximum(under[1:], np.convolve(np.pad(under[1:], f, mode="edge"), np.ones(2 * f + 1) / (2 * f + 1), "valid"))
            loose = 0.10 + 0.10 * noise(9, long[i], 0.0, [((9, 1), 1.0)])
            on_foot = 1 - eased(s[i], leg.shin - 1, leg.shin + 3)          # round the foot it is drawn tight, or its layers stand off
            loose *= 1 - on_foot
            lift = CLOTH * (1 - 0.5 * on_foot) + np.maximum(loose, 0) * np.exp(-q * 5) - 0.08 * eased(q, 0.8, 1.0)
            creases = 0.085 * noise(21 + side, long[i] * np.ones(len(q)), q * breadth[i] + 3 * k[i], [((14, 1.7), 0.8), ((7, 0.9), 0.5), ((30, 3.1), 0.7)])
            height = flat + lift + creases * eased(q, 0.02, 0.15)
            height[0] = under[0] + 0.02
            mids, ways = leg.middle(where), leg.ways(where, np.full(len(q), turn[i]))
            p = mids + ways * height[:, None]
            rows.append(p)
            if i % max(1, ROUND * f // 72) == 0 or f == 1:
                leg.raise_to(where[1], where[-1], turn[i], (where[1:], height[1:] - 0.02))
        rows = np.array(rows)
        rows[..., 0] *= side
        rows[..., 2] = np.maximum(rows[..., 2], 0.02)
        points += list(rows.reshape(-1, 3))
        n = len(q)
        for i in range(count - 1):
            for j in range(n - 1):
                quad = (base + i * n + j, base + (i + 1) * n + j, base + (i + 1) * n + j + 1, base + i * n + j + 1)
                faces.append(quad if side > 0 else quad[::-1])
    points, faces = np.array(points), np.array(faces, int)
    return points, facing_out(points, faces)


def facing_out(points, faces):
    """Each leg's strip wound outward: judged on the whole leg, away from its middle line."""
    for side in (1, -1):
        own = np.flatnonzero(points[faces[:, 0], 0] * side > 0)
        c = points[faces[own]]
        mid = c.mean(1)
        n = np.cross(c[:, 2] - c[:, 0], c[:, 3] - c[:, 1])
        shin = mid[:, 2] > 14
        away = mid[shin] - np.array([1, 1, 0]) * mid[shin].mean(0)
        if (away[:, :2] * n[shin, :2]).sum() < 0:
            faces[own] = faces[own][:, ::-1]
    return faces


def rope(line, radius, sides, twist=0.0, strands=3, deep=0.0, start=0.0):
    """A cord along a line of points: rings of `sides` points, twisted; its strands are seen when it has sides enough."""
    line = np.asarray(line, float)
    along = np.gradient(line, axis=0)
    along /= np.linalg.norm(along, axis=1, keepdims=True)
    first = np.cross(along[0], (0.3, 0.2, 1.0))
    first /= np.linalg.norm(first)
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
    radius = np.broadcast_to(radius, len(line))
    points = []
    for i, at in enumerate(line):
        first = first - along[i] * first.dot(along[i])
        first /= np.linalg.norm(first)
        second = np.cross(along[i], first)
        a = np.arange(sides) / sides * 2 * np.pi
        r = radius[i] * (1 - deep * (0.5 - 0.5 * np.abs(np.cos(strands / 2 * (a - twist * (run[i] + start))))) * 2)
        points.append(at + (np.cos(a) * r)[:, None] * first + (np.sin(a) * r)[:, None] * second)
    n, faces = len(line), []
    for i in range(n - 1):
        for j in range(sides):
            o = (j + 1) % sides
            faces.append((i * sides + j, i * sides + o, (i + 1) * sides + o, (i + 1) * sides + j))
    return np.vstack(points), np.array(faces, int)


def eased_line(p, count):
    """A line through few points, smooth, with `count` places."""
    p = np.asarray(p, float)
    for _ in range(4):
        p = np.vstack([p[:1], np.stack([0.75 * p[:-1] + 0.25 * p[1:], 0.25 * p[:-1] + 0.75 * p[1:]], 1).reshape(-1, 3), p[-1:]])
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
    at = np.linspace(0, run[-1], count)
    return np.stack([np.interp(at, run, p[:, k]) for k in range(3)], 1)


def joined(parts):
    points, faces, count = [], [], 0
    for p, q in parts:
        points.append(p)
        faces.append(q + count)
        count += len(p)
    return np.vstack(points), np.vstack(faces)


def fallen(line, tree, clear):
    """A hanging line laid on the cloth behind it."""
    out = np.array(line)
    for _ in range(3):
        for i, p in enumerate(out):
            at, n, _, d = tree.find_nearest(Vector(p), 8.0)
            if at is None:
                continue
            n = Vector((n.x, n.y, 0)).normalized() if abs(n.z) < 0.95 else n
            deep = (Vector(p) - at).dot(n)
            out[i] = np.array(Vector(p) + n * (clear - deep)) if i else out[i]
        out[1:-1] = 0.25 * out[:-2] + 0.5 * out[1:-1] + 0.25 * out[2:]
    return out


def cord(rows, shirt_tree, f: int, thick: float = 1.0):
    """The cord: twice round the waist on the shirt's held rows, knotted at the left front, two ends hanging."""
    radius = CORD * thick
    ring = rows[len(rows) // 2]
    mid = ring.mean(0)
    turn = np.arctan2(ring[:, 0] - mid[0], -(ring[:, 1] - mid[1])) % (2 * np.pi)
    order = np.argsort(turn)
    far = np.linalg.norm(ring - mid, axis=1)[order]
    turn = turn[order]
    grid = np.linspace(0, 2 * np.pi, 91)[:-1]
    reach = np.array([far[np.abs((turn - g + np.pi) % (2 * np.pi) - np.pi) < 0.09].max(initial=0) for g in grid])
    reach = np.where(reach > 0, reach, np.interp(grid, turn, far, period=2 * np.pi))
    for _ in range(3):
        reach = np.maximum(reach, (np.roll(reach, 1) + np.roll(reach, -1)) / 2) * 0.5 + 0.5 * (np.roll(reach, 1) + np.roll(reach, -1)) / 2
    height = np.interp(grid, turn, ring[order, 2], period=2 * np.pi)
    knot_at = np.radians(24)
    sides = SIDES * (f if f < 3 else 4)
    parts = []
    t = np.linspace(0, 2, 2 * LOOP * f + 1)
    a = knot_at + 2 * np.pi * t
    r = np.interp(a % (2 * np.pi), grid, reach, period=2 * np.pi) + radius * 0.72
    z = np.interp(a % (2 * np.pi), grid, height, period=2 * np.pi)
    lay = radius * 0.93 * np.where(t < 1, 1, -1) * 1.0
    lay = np.interp(t, [0, 0.94, 1.06, 2], [radius * 0.95, radius * 1.0, -radius * 0.95, -radius * 1.0])
    lay = lay + 0.18 * np.sin(3 * a + 1) * np.where(t < 1, 1, 0.6)
    line = np.stack([mid[0] + r * np.sin(a), mid[1] - r * np.cos(a), z + lay], 1)
    line = np.array(line)
    deep = 0.16 if f > 1 else 0.0
    parts.append(rope(line, radius, sides, 1.5, deep=deep))
    out = np.array([np.sin(knot_at), -np.cos(knot_at), 0])
    beside = np.array([np.cos(knot_at), np.sin(knot_at), 0])
    up = np.array([0, 0, 1.0])
    at = mid + out * (np.interp(knot_at, grid, reach) + 1.6 * thick) + up * (np.interp(knot_at, grid, height) - mid[2])
    t = np.linspace(0, 2 * np.pi, KNOT * f + 1)[:-1]
    t = np.append(t, t[0] + 2 * np.pi)
    trefoil = at + (0.78 * thick * (np.sin(t) + 1.75 * np.sin(2 * t)))[:, None] * beside + (0.78 * thick * (np.cos(t) - 1.75 * np.cos(2 * t)))[:, None] * up - (0.62 * thick * np.sin(3 * t))[:, None] * out
    parts.append(rope(trefoil, radius * 0.95, sides, 1.5, deep=deep))
    for long, lean, seed in ((17.0, -1.4, 1), (12.5, 1.9, 2)):
        s = np.linspace(0, 1, END * f + 1)
        hang = at - out * 0.3 - up * (0.7 + long * s)[:, None] + beside * (lean * s ** 0.6 + 0.35 * np.sin(4.2 * s + seed))[:, None]
        hang = fallen(hang, shirt_tree, radius * 1.15)
        size = radius * np.interp(s, [0, 0.86, 0.9, 0.93, 1.0], [0.9, 0.9, 1.55, 1.0, 1.25])
        parts.append(rope(hang, size, sides, 1.5, deep=deep))
    return joined(parts)
