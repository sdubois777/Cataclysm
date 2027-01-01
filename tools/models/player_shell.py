"""Shell and thorns ("the beetle's back"), look 5 of the worn gear: the shells, the spikes and the hair in their joints, as fine models.

Runs inside Blender (it casts lines at the body); `player_shell_real.py` gives it its surfaces and photographs it. Lengths are
centimetres, front -Y, left +X. The man is fitted on `player_clothes_body.NEW_MAN`.

HOW A SHELL IS MADE. The body is measured once as two tables of points: the trunk by lines from outside to its own middle (`trunk_table`),
the shoulder and the arm by planes that turn with them (`arm_table`). A shell is stiff, so the tables are calmed and then pushed out until
no part of the body stands through (`stiff`). A shell is a patch of such a table (`Shell`): a rounded, uneven outline with chips broken out
of it, laid on the table by a function that says where each place of the patch lies and how far it stands off. On that come, all as real
geometry on a net of 0.6 to 0.8 millimetres: the black raised rim, the furrow behind it, the growth lines that follow the edge, ridges with
rows of small pits between them, slow unevenness and dents. The edge is round and turns in, 4 to 5 millimetres thick.

WHAT EVERY POINT CARRIES for the surface (`MARKS`): `thin` how near the thin edge it is, `rim`, `groove`, `grow` a pale growth line, `chip` a
broken place, `horn` and `tip` on spikes, `high` what stands out and is rubbed, `spot` a black blotch, `pale` the tan field, `dull` a rougher shell, and `place`, its own flat coordinates in centimetres.

NO TWO SHELLS ARE COPIES: every shell has its own seed for outline, chips, ridges, dents and blotches, and left and right have other seeds.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

try:                                    # Blender's own; what needs neither can be read without it
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    from mathutils.kdtree import KDTree
except ImportError:
    Vector = BVHTree = KDTree = None

MARKS = ("thin", "rim", "groove", "grow", "chip", "horn", "tip", "high", "spot", "pale", "dull")
COARSE = 1.0                        # above 1 the nets are coarser, for a quick picture
THICK = 0.45                        # a shell at its edge
GAP = 0.75                          # from the spine to a wing case's inner edge: half the joint
UNDER = 0.35                        # the leather under the shells lies this far off the skin


def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def eased(x, low, high):
    t = np.clip((np.asarray(x, float) - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def bump(x, wide):
    return np.exp(-((np.asarray(x, float) / wide) ** 2))


def quiet(u, v, size, seed):
    """Slow uneven numbers, -1 to 1, that change over `size` cm: random values on a lattice, joined smoothly."""
    u, v = np.broadcast_arrays(np.asarray(u, float) / size, np.asarray(v, float) / size)
    rng = np.random.default_rng(seed)
    own = rng.uniform(-1, 1, (64, 64))
    shift = rng.uniform(0, 64, 2)
    u, v = u + shift[0], v + shift[1]
    i, j = np.floor(u).astype(int), np.floor(v).astype(int)
    a, b = u - i, v - j
    a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
    at = lambda p, q: own[p % 64, q % 64]  # noqa: E731
    return (at(i, j) * (1 - a) + at(i + 1, j) * a) * (1 - b) + (at(i, j + 1) * (1 - a) + at(i + 1, j + 1) * a) * b


def rough(u, v, size, seed, octaves=3):
    return sum(quiet(u, v, size / 2.1**k, seed + 7 * k) * 0.55**k for k in range(octaves))


def cubic(table, i, j):
    """A table (rows, columns, ...) read between its places, smoothly."""
    rows, columns = table.shape[:2]
    i, j = np.clip(i, 0, rows - 1.001), np.clip(j, 0, columns - 1.001)
    a, b = np.floor(i).astype(int), np.floor(j).astype(int)
    fa, fb = i - a, j - b

    def shares(f):
        return (-0.5 * f + f**2 - 0.5 * f**3, 1 - 2.5 * f**2 + 1.5 * f**3, 0.5 * f + 2 * f**2 - 1.5 * f**3, -0.5 * f**2 + 0.5 * f**3)
    out = 0.0
    for m, wa in enumerate(shares(fa)):
        for n, wb in enumerate(shares(fb)):
            value = table[np.clip(a + m - 1, 0, rows - 1), np.clip(b + n - 1, 0, columns - 1)]
            out = out + value * (wa * wb).reshape(wa.shape + (1,) * (value.ndim - wa.ndim))
    return out


def filled(r):
    """A table of distances with the places no line met filled in from their neighbours."""
    r = r.copy()
    gone = np.isnan(r)
    r[gone] = np.nanmedian(r)
    for _ in range(400):
        p = np.pad(r, 1, mode="edge")
        r[gone] = (0.25 * (p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:]))[gone]
    return r


def calmed(r, turns, wrap=False):
    for _ in range(turns):
        p = np.pad(r, ((1, 1), (0, 0)), mode="edge")
        r = 0.25 * p[:-2] + 0.5 * r + 0.25 * p[2:]
        p = np.pad(r, ((0, 0), (1, 1)), mode="wrap" if wrap else "edge")
        r = 0.25 * p[:, :-2] + 0.5 * r + 0.25 * p[:, 2:]
    return r


def stiff(r, turns, wrap=False):
    """What a stiff thing would take from the table: calmed, and pushed out until the body no longer stands through."""
    out = calmed(r, turns, wrap)
    for _ in range(6):
        out = out + calmed(np.maximum(r - out, 0) * 1.3, max(turns // 3, 2), wrap)
    return out


class Measured:
    """One side of the body, always as if it were the left one (`side` -1: the body is turned over first)."""

    def __init__(self, body, side=1, over=None):
        """`over`: (points, faces) of trousers the trunk's pieces must clear as well."""
        self.sex = body.sex
        flip = np.array([side, 1.0, 1.0])
        self.p = body.corners * flip
        self.faces = body.faces if side > 0 else body.faces[:, ::-1]
        self.at = {k: v * flip for k, v in body.at.items()}
        if side < 0:
            self.at |= {k: body.at[k[:-2] + "_r"] * flip for k in body.at if k.endswith("_l") and k[:-2] + "_r" in body.at}
        arm = body.arm
        self.trunk_tree = self.tree(arm[self.faces].max(1) < 0.5)
        own = self.p[self.faces].mean(1)[:, 0] > 0
        self.arm_tree = self.tree((arm[self.faces].min(1) > 0.25) & own)
        middle = self.p[self.faces].mean(1)                     # the shoulder's own: without neck and head, or a plate climbs up the neck
        self.whole_tree = self.tree((middle[:, 2] < 151.5) & (middle[:, 0] > 7.5))
        trunk = body.trunk & (np.abs(self.p[:, 0]) < 24)
        self.zs = np.arange(88.0, 160.5, 1.0)
        middle = []
        for z in self.zs:
            ring = self.p[trunk & (np.abs(self.p[:, 2] - z) < 1.2)]
            middle.append((ring[:, 1].min() + ring[:, 1].max()) / 2)
        self.middle = calmed(np.array(middle)[:, None], 20)[:, 0]
        self.turns = np.linspace(-np.pi, np.pi, 121)          # from the spine (0) over the left side (+90) to the front
        self.trunk = self.trunk_table(self.trunk_tree)
        if over is not None:
            low = self.trunk_table(BVHTree.FromPolygons((over[0] * flip).tolist(), np.asarray(over[1]).tolist())) + 0.1
            self.trunk = np.where(self.zs[:, None] < over[0][:, 2].max() - 1.0, np.maximum(self.trunk, low), self.trunk)
        self.path, self.along, self.up = self.arm_path()
        self.rounds = np.radians(np.arange(-180, 181, 4.0))
        self.sleeve = self.arm_table(self.arm_tree, outward=True)
        self.shoulder = self.arm_table(self.whole_tree, outward=False)

    def tree(self, own):
        return BVHTree.FromPolygons(self.p.tolist(), self.faces[own].tolist())

    def trunk_table(self, tree):
        r = np.full((len(self.zs), len(self.turns)), np.nan)
        for i, z in enumerate(self.zs):
            mid = Vector((0, self.middle[i], z))
            for j, a in enumerate(self.turns):
                way = Vector((np.sin(a), np.cos(a), 0))
                hit = tree.ray_cast(mid + way * 60, -way, 60)
                if hit[0] is not None and hit[3] < 57:
                    r[i, j] = 60 - hit[3]
        return filled(r)

    def trunk_points(self, r):
        return np.stack([np.sin(self.turns) * r, self.middle[:, None] + np.cos(self.turns) * r, np.broadcast_to(self.zs[:, None], r.shape)], 2)

    def arm_path(self):
        """Middles of planes from over the shoulder blade down the upper arm, one a centimetre, each plane's direction and its upward way."""
        joint, elbow, hand = self.at["upperarm_l"], self.at["lowerarm_l"], self.at["hand_l"]
        down, fore = unit(elbow - joint), unit(hand - elbow)
        knots = np.array([joint + (-11.5, 0, 0.5), joint + (-6, 0, 0.6), joint + (-1.5, 0, -1.0), joint + down * 7, joint + down * 16, elbow - down * 3, elbow + fore * 3, elbow + fore * 12, hand - fore * 1.0])
        far = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(knots, axis=0), axis=1))])
        q = np.arange(0, far[-1], 1.0)
        line = np.stack([np.interp(q, far, knots[:, k]) for k in range(3)], 1)
        for _ in range(8):
            line[1:-1] = 0.25 * line[:-2] + 0.5 * line[1:-1] + 0.25 * line[2:]
        along = unit(np.gradient(line, axis=0))
        up = unit(np.stack([-along[:, 2], np.zeros(len(q)), along[:, 0]], 1))
        return line, along, up

    def ways(self, k, a):
        side = np.cross(self.along[k], self.up[k])            # towards the front (-Y) ...
        side = side * np.where(side[..., 1:2] < 0, -1.0, 1.0)    # ... turned to the back: positive rounds go backwards
        return np.cos(a)[..., None] * self.up[k] + np.sin(a)[..., None] * side

    def arm_table(self, tree, outward):
        r = np.full((len(self.path), len(self.rounds)), np.nan)
        for i, mid in enumerate(self.path):
            for j, a in enumerate(self.rounds):
                way = Vector(self.ways(i, np.array(a)))
                if outward:
                    hit = tree.ray_cast(Vector(mid), way, 14)
                    if hit[0] is not None:
                        r[i, j] = hit[3]
                elif abs(a) < np.radians(110):
                    hit = tree.ray_cast(Vector(mid) + way * 30, -way, 30)
                    if hit[0] is not None:
                        r[i, j] = 30 - hit[3]
        return filled(r)

    def arm_points(self, r):
        i, j = np.meshgrid(np.arange(len(self.path)), np.arange(len(self.rounds)), indexing="ij")
        return self.path[i] + self.ways(i, self.rounds[j]) * r[..., None]


def by_length(points, zero):
    """A table of points with its columns laid out anew by length along each row: column `zero` stays 0; (points, the lengths)."""
    step = np.linalg.norm(np.diff(points, axis=1), axis=2)
    far = np.concatenate([np.zeros((len(points), 1)), np.cumsum(step, 1)], 1)
    far -= far[:, zero : zero + 1]
    low, high = far[:, 0].max(), far[:, -1].min()
    lengths = np.arange(np.ceil(low), np.floor(high) + 0.5, 1.0)
    return np.stack([np.stack([np.interp(lengths, far[i], points[i, :, k]) for k in range(3)], 1) for i in range(len(points))]), lengths


def normals_of_grid(p):
    return unit(np.cross(np.gradient(p, axis=1), np.gradient(p, axis=0)))


def nearest(points, line):
    """How far each point lies from a closed line of points, cm."""
    tree = KDTree(len(line))
    for i, q in enumerate(line):
        tree.insert(q, i)
    tree.balance()
    return np.array([tree.find(q)[2] for q in points.reshape(-1, 3)]).reshape(points.shape[:-1])


def pitted(x, y, size, seed):
    """Uneven shallow pits, 0 to 1: one in each cell of a shaken lattice, of every size, many cells without one."""
    rng = np.random.default_rng(seed)
    shake, big = rng.uniform(0, 1, (97, 97, 2)), rng.uniform(0, 1, (97, 97))
    i, j = np.floor(x / size).astype(int), np.floor(y / size).astype(int)
    out = np.zeros_like(x)
    for a in (-1, 0, 1):
        for b in (-1, 0, 1):
            p, q = (i + a) % 97, (j + b) % 97
            d = np.hypot(x / size - i - a - shake[p, q, 0], (y / size - j - b - shake[p, q, 1]) * 0.7)
            wide = 0.06 + 0.30 * big[p, q]
            out = np.maximum(out, (big[p, q] > 0.5) * np.exp(-((d / wide) ** 3)) * (0.5 + 0.5 * big[p, q]))
    return out


def spotted(x, y, size, count, seed, long=0):
    """Black blotches, 0 to 1, as they grow on a beetle: each of one to four drops that melted together, with an uneven edge that is firm here
    and frayed there, a few specks beside them; `long` more of them run along the ribs. None is a drawn oval, none stands in a row."""
    rng = np.random.default_rng(seed)
    u = x + 0.60 * quiet(x, y, 1.7, seed + 1) + 0.13 * quiet(x, y, 0.65, seed + 2)
    v = y + 0.60 * quiet(x, y, 1.9, seed + 3) + 0.16 * quiet(x, y, 0.60, seed + 4)
    small, drops, kept = min(1.0, min(size) / 6.0), [], []
    for _ in range(600):
        if len(kept) >= count + long:
            break
        run = len(kept) < long
        at, half = rng.uniform(-0.90, 0.90, 2) * size, rng.uniform(0.5, 2.1) ** 1.2 * small
        if run:
            at[1] *= 0.55
        if any(np.hypot(*(at - a)) < half + h + (2.6 if run else 0.7) or abs(at[0] - a[0]) < 0.7 for a, h in kept):
            continue
        kept.append((at, half))
        way = rng.choice((-1, 1)) * np.pi / 2 + rng.normal(0, 0.45)                     # they melt together lengthwise, as the shell grew
        for k in range(rng.integers(6, 11) if run else rng.integers(1, 5)):
            own = rng.uniform(0.32, 0.72) * small if run else half * (1.0 if k == 0 else rng.uniform(0.35, 0.85))
            drops.append((at.copy(), own))
            way += rng.normal(0, 0.5)
            at = at + (np.array([rng.normal(0, 0.22), rng.uniform(0.7, 1.5)]) * small if run else own * rng.uniform(0.9, 1.5) * np.array([np.cos(way), np.sin(way)]))
        for _ in range(rng.integers(0, 4)):
            drops.append((kept[-1][0] + rng.normal(0, 1, 2) * (half + 0.5), rng.uniform(0.06, 0.20)))
    if not drops:
        return np.zeros_like(x)
    field = np.log(sum(np.exp(np.clip(2.6 * (own - np.hypot(u - at[0], v - at[1])), -40, 40)) for at, own in drops)) / 2.6
    field = field + 0.045 * quiet(x, y, 0.33, seed + 5) + 0.045 * quiet(x, 0.25 * y, 0.16, seed + 6)
    soft = 0.07 + 0.30 * eased(quiet(x, y, 2.2, seed + 7), -0.2, 1.0)
    return np.maximum(eased(field, -soft, soft), 0.38 * eased(field, -0.75, 0.1))                # a brown shadow round each


class Shell:
    """One shell. `size` is half its width and half its height, cm; `where(s, t)` answers the base points for places -1 to 1 across and
    downwards; `off(s, t)` how far it stands off them; `sculpt(x, y, s, t)` its own ridges as (height, groove, high) for places in cm."""

    def __init__(self, name, size, where, off, sculpt, seed, corner=4.0, chips=5, step=0.07, rim=0.15, edge=0.28, outward=1, inside=None, spots=3, pale=None, dull=0.0, square=False, long=0, laid=None, turned_in=None):
        self.name, rng = name, np.random.default_rng(seed)
        columns, rows = (int(2 * k / (step * COARSE)) | 1 for k in size)
        s, t = np.meshgrid(np.linspace(-1, 1, columns), np.linspace(-1, 1, rows))
        r = np.maximum(np.maximum(np.abs(s), np.abs(t)), 1e-9)
        ds, dt = np.where(r > 1e-8, s / r, 1.0), t / r                                     # the place on the square's edge this place looks at
        own = corner + (24.0 * eased(-ds, -0.2, 0.5) if square else 0.0)                   # `square`: no rounded corners where it meets its fellow
        k = (np.abs(ds) ** own + np.abs(dt) ** own) ** (-1 / own)
        px, py = ds * k * size[0], dt * k * size[1]
        far = np.maximum(np.hypot(px, py), 1e-6)
        turn = np.arctan2(py, px)
        uneven = edge * rough(px, py, 6.0, seed + 1, 3)                   # a grown edge is never a drawn curve
        bitten = np.zeros_like(px)
        for _ in range(chips):                                         # pieces broken out of the edge: steep on one side, flat on the other
            a = rng.uniform(-np.pi, np.pi)
            at = np.array([np.cos(a), np.sin(a)])
            at = at * (np.abs(at[0] / size[0]) ** corner + np.abs(at[1] / size[1]) ** corner) ** (-1 / corner)
            wide, deep, lean = rng.uniform(0.35, 1.7), rng.uniform(0.15, 0.55), rng.uniform(-0.6, 0.6)
            across = ((px - at[0]) * -np.sin(a) + (py - at[1]) * np.cos(a)) / wide
            there = np.abs((turn - a + np.pi) % (2 * np.pi) - np.pi) < 0.6
            across = np.where(across < 0, across / (1 + lean), across / (1 - lean))
            bite = deep * np.clip(1 - np.abs(across), 0, 1) ** 0.6 * (1 + 0.45 * quiet(px, py, 0.16, seed + 3))
            bitten = np.maximum(bitten, np.where(there, bite, 0))
        k0, k1 = k * (1 + uneven / far), k * (1 + (uneven - bitten) / far)
        share = r**3
        whole, now = (1 + (kk - 1) * share for kk in (k0, k1))
        s0, t0, s, t = s * whole, t * whole, s * now, t * now
        self.s, self.t = s, t
        x, y = (s * size[0], t * size[1]) if laid is None else laid(s, t)                 # `laid`: the cm along a shell whose strips are not equally long
        base = where(s, t)
        n = normals_of_grid(base)
        outward = outward if inside is None else np.sign((n * (base - np.asarray(inside, float))).sum())
        n = outward * n
        loop = np.concatenate([np.arange(columns), np.arange(2, rows) * columns - 1, np.arange(rows * columns - 1, (rows - 1) * columns - 1, -1), np.arange(rows - 2, 0, -1) * columns])
        edge_now = base.reshape(-1, 3)[loop]
        edge_was = where(s0.ravel()[loop], t0.ravel()[loop])
        d, d0 = nearest(base, edge_now), nearest(base, edge_was)
        d0 = np.maximum(d0, d * 0.999)
        bitten_here = eased(d0 - d, 0.10, 0.22) * (1 - eased(d, 0.10, 0.45))
        # the relief, from large to small
        height, groove, high = sculpt(x, y, s, t)
        calm = eased(d0, 0.9, 3.0)
        height = height * calm
        slow = 0.065 * quiet(x, y, 5.0, seed + 11) + 0.042 * quiet(x, y, 2.3, seed + 12) + 0.012 * quiet(x, y, 0.9, seed + 13)
        dents = np.zeros_like(x)
        for _ in range(int(size[0] * size[1] / 14) + 2):
            cx, cy, wide = rng.uniform(-size[0], size[0]), rng.uniform(-size[1], size[1]), rng.uniform(0.25, 1.1)
            dents -= 0.07 * wide * bump(np.hypot(x - cx, (y - cy) * rng.uniform(0.6, 1.4)), wide)
        lines = d0 * (1 + 0.10 * quiet(x, y, 4.0, seed + 15)) + 0.22 * quiet(x, y, 3.0, seed + 16)            # growth lines follow the edge, wavering
        which = np.floor(lines / 0.34)
        each = np.random.default_rng(seed + 17).uniform(0, 1, 400)[np.clip(which.astype(int), 0, 399)]
        saw = lines / 0.34 - which
        reach = (1 - eased(d0 + 0.8 * quiet(x, y, 4.0, seed + 18), 1.3, 3.4)) * eased(d0, 0.8, 1.2) * eased(quiet(x, y, 2.7, seed + 19), -0.5, 0.4)
        height = height + slow * eased(d0, 0.3, 2.0) + dents + 0.013 * reach * (0.3 + each) * (1 - saw)
        band = rim * (1 + 0.45 * quiet(x, y, 2.4, seed + 21) + 0.2 * quiet(x, y, 0.8, seed + 24))
        height = height + band * bump(d0 - 0.32, 0.22) - 0.30 * band * bump(d0 - 0.80, 0.24) + 0.012 * quiet(x, y, 0.28, seed + 22) * bump(d0 - 0.36, 0.4)
        roll = THICK / 2
        height = height - 0.10 * np.clip(1 - d / 0.22, 0, 1) ** 2 + bitten_here * 0.05 * quiet(x, y, 0.15, seed + 23)
        p = base + n * (off(s, t) + height)[..., None]
        rim_mark = eased(bump(d0 - 0.33, 0.30), 0.30, 0.75) * (1 - bitten_here)
        rim_mark = np.maximum(rim_mark, (1 - eased(d0, 0.1, 0.35)) * (1 - bitten_here))
        marks = {"thin": 1 - eased(d0 + 0.7 * quiet(x, y, 2.5, seed + 31), 0.6, 2.9), "rim": rim_mark, "groove": np.maximum(groove * calm, bump(d0 - 0.95, 0.22)),
                 "grow": reach * eased(saw, 0.72, 0.9) * each, "chip": bitten_here, "horn": 0 * x, "tip": 0 * x, "high": np.maximum(high * calm, 0.9 * bump(d0 - 0.36, 0.15)),
                 "spot": spotted(x, y, size, spots, seed + 71, long), "pale": eased(d0, 1.2, 5.0) * (0.45 if pale is None else pale(s, t)), "dull": dull + 0 * x}
        self.grid, self.n, self.x, self.y = p, outward * normals_of_grid(p), x, y
        quads = self.quads(rows, columns)
        # the edge: round, and turned in under the shell
        ring, out = p.reshape(-1, 3)[loop], n.reshape(-1, 3)[loop]
        run = np.roll(ring, -2, 0) - np.roll(ring, 2, 0)
        away = unit(np.cross(unit(run), out))
        ci, ri = np.clip(loop % columns, 4, columns - 5), np.clip(loop // columns, 4, rows - 5)             # from a place a little inside the edge
        away = away * np.sign((away * (ring - p[ri, ci])).sum(1).mean())
        rings = [ring + away * roll * np.sin(a) - out * roll * (1 - np.cos(a)) for a in np.radians((35, 75, 110, 145, 180))]
        inward = 1.0 if turned_in is None else turned_in(s.ravel()[loop])[:, None]           # less where the shell itself is narrow
        rings += [ring - out * THICK - away * w * inward for w in (0.5, 1.2, 2.0)]
        more, count, start = [], len(loop), p[..., 0].size
        before = loop
        for i in range(len(rings)):
            now_ = start + i * count + np.arange(count)
            more.append(np.stack([before, np.roll(before, -1), np.roll(now_, -1), now_], 1))
            before = now_
        points = np.vstack([p.reshape(-1, 3), *rings])
        quads = np.vstack([quads, *more])
        # outward: the patch's faces look where its normals do
        f = quads[len(quads) // 3]
        if np.cross(points[f[1]] - points[f[0]], points[f[3]] - points[f[0]]) @ n.reshape(-1, 3)[f[0] % n[..., 0].size] < 0:
            quads = quads[:, ::-1]
        self.points, self.faces = points, quads
        self.marks = {k: np.concatenate([v.ravel(), np.tile(v.ravel()[loop], len(rings))]) for k, v in marks.items()}
        place = np.stack([x + 53.0 * (seed % 17), y + 31.0 * (seed % 23), 0 * x + seed % 101], -1).reshape(-1, 3)
        self.place = np.vstack([place, *[place[loop]] * len(rings)])

    @staticmethod
    def quads(rows, columns):
        a = (np.arange(rows - 1)[:, None] * columns + np.arange(columns - 1)).ravel()
        return np.stack([a, a + 1, a + columns + 1, a + columns], 1)

    def nearest_to(self, x, y):
        """(point, outward way) of the shell where its own flat coordinates are (x, y) cm."""
        k = np.unravel_index(np.argmin((self.x - x) ** 2 + (self.y - y) ** 2), self.x.shape)
        return self.grid[k], self.n[k]

    def place_at(self, x, y):
        return self.place[int(np.argmin((self.x - x) ** 2 + (self.y - y) ** 2))]

    def swell(self, x, y, wide, high):
        """A place where the shell rises to a spike's root."""
        d = np.hypot(self.x - x, self.y - y)
        rise = high * np.exp(-((d / wide) ** 1.6))
        count = self.grid[..., 0].size
        self.points[:count] += (self.n * rise[..., None]).reshape(-1, 3)
        self.grid = self.points[:count].reshape(self.grid.shape)
        self.marks["high"][:count] = np.maximum(self.marks["high"][:count], 0.5 * bump(d, wide).ravel())
        self.marks["spot"][:count] *= eased(d, 0.9 * wide, 1.4 * wide).ravel()            # no blotch under a thorn: its foot has the shell's brown


    def grow_out(self, at, way, profile, seed, top=2.0, half=0.0):
        """The shell itself rises into a horn: `profile(c)` is the horn's radius at the height `c` over its foot, and the shell follows it up to
        `top`, so that no seam lies round the foot. `half`: the foot is
        that much longer to both sides, for two horns that share it, and lower between them. The horn's dark tongue runs back along the ridge, as on a Hercules beetle."""
        c = np.linspace(-1.5, top, 200)
        q = self.grid - at
        up = q @ way
        beside = np.clip(q[..., 0], -half, half)
        d = np.linalg.norm(q - up[..., None] * way - np.stack([beside, 0 * beside, 0 * beside], -1), axis=-1)
        h = np.interp(-d, -profile(c), c)
        h = np.where((d < 7) & (up > -4), 0.5 * (h + np.sqrt(h * h + 0.16)) - 0.5 * (-1.5 + np.sqrt(2.25 + 0.16)), 0.0)
        h = h * eased(up, -3.2, -1.2) * eased(1 - np.abs(self.t), 0.04, 0.16)            # what lies below the foot, and the edge, stay where they are
        if half:
            h = h * (0.50 + 0.50 * eased(np.abs(q[..., 0]), 0.2, half))
        near = np.clip(h / 0.5, 0, 1)
        wrinkled = 0.05 * quiet(self.x, self.y, 0.35, seed) * bump(h - 0.8, 0.7)
        count = self.grid[..., 0].size
        self.points[:count] += ((h - np.minimum(up, 0) * near + wrinkled)[..., None] * way).reshape(-1, 3)
        self.grid = self.points[:count].reshape(self.grid.shape)
        uneven = 0.5 * quiet(self.x, self.y, 1.3, seed + 1)
        tongue = eased(1 - np.abs(self.x) / (1.5 + 0.4 * half) + uneven, 0.0, 0.5) * (1 - eased(np.abs(q[..., 1] * 0 + d), 5.0, 8.0)) * (self.y > 0 * self.y + self.y.ravel()[d.argmin()])
        dark = np.maximum(eased(h + 0.5 * uneven, 0.10, 0.7), 0.8 * tongue)
        for k, v in (("horn", dark), ("groove", 0.5 * bump(h - 0.9, 0.6) * (quiet(self.x, self.y, 0.35, seed) < -0.2))):
            self.marks[k][:count] = np.maximum(self.marks[k][:count], v.ravel())
        self.marks["spot"][:count] *= 1 - dark.ravel()
        self.marks["pale"][:count] *= 1 - dark.ravel()
        self.n = normals_of_grid(self.grid) * np.sign((normals_of_grid(self.grid) * self.n).sum())


def grown(line, across, wide, thick, tip, seed, root=(0.0, 0.0, 0.0), rings=1.0):
    """Horn along a line: an oval, `wide` half its breadth along `across` and `thick` half its depth, with uneven growth rings that fade to a
    polished tip; `tip` 0 to 1 is how dark it is. (points, faces, marks, place)"""
    rng, count, sides = np.random.default_rng(seed), len(line), 48
    ways = unit(np.gradient(line, axis=0))
    first = unit(across - (across * ways).sum(-1, keepdims=True) * ways)
    second = np.cross(ways, first)
    cm = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
    edges = np.concatenate([[-5], np.cumsum(rng.uniform(0.14, 0.6, 90))])
    k = np.searchsorted(edges, cm) - 1
    saw = (cm - edges[k]) / (edges[k + 1] - edges[k])
    strong = rings * np.random.default_rng(seed + 1).uniform(0.2, 1, 92)[k] * (1 - eased(tip, 0.3, 0.75))
    swell_ = 1 + 0.055 * strong * np.sin(np.pi * saw**0.6) ** 1.3
    a, c = np.meshgrid(np.linspace(0, 2 * np.pi, sides, endpoint=False), cm)
    uneven = 1 + 0.035 * quiet(2 * np.cos(a) + 0.3 * c, 2 * np.sin(a) + c, 1.3, seed + 3) + 0.02 * quiet(6 * np.cos(a), 6 * np.sin(a) + 0.25 * c, 1.0, seed + 2)
    p = line[:, None] + (swell_[:, None] * uneven)[..., None] * (wide[:, None, None] * np.cos(a)[..., None] * first[:, None] + thick[:, None, None] * np.sin(a)[..., None] * second[:, None])
    marks = {k: np.zeros(p.shape[:2]) for k in MARKS}
    marks["horn"] += 1.0
    marks["tip"] += tip[:, None] + 0.06 * quiet(3 * np.cos(a), c, 1.0, seed + 5)
    marks["groove"] += (0.45 * strong * eased(saw, 0.80, 0.97))[:, None]
    marks["grow"] += (strong * bump(saw - 0.35, 0.2))[:, None]
    marks["high"] += eased(tip, 0.5, 1.0)[:, None] * 0.5
    i, j = np.arange(count - 1)[:, None] * sides, np.arange(sides)
    faces = np.stack([i + j, i + (j + 1) % sides, i + sides + (j + 1) % sides, i + sides + j], -1).reshape(-1, 4)
    q, f = p.reshape(-1, 3), faces[(count // 2) * sides]
    if np.cross(q[f[1]] - q[f[0]], q[f[3]] - q[f[0]]) @ (q[f[0]] - line[count // 2]) < 0:
        faces = faces[:, ::-1]
    place = np.stack([root[0] + np.abs(a / np.pi - 1) * 1.6 - 0.8, root[1] + c, 0 * c + root[2]], -1).reshape(-1, 3)
    return q, faces, {k: v.ravel() for k, v in marks.items()}, place


def round_end(share, from_=0.9):
    """1 along a line and round to nothing at its end."""
    return np.sqrt(np.clip(1 - np.clip((share - from_) / (1.0001 - from_), 0, 1) ** 2, 0, 1)) + 0.004


def spike(at, out, lean, long, seed, broken=0.0, thick=1.0, root=(0.0, 0.0, 0.0), blunt=False, flare=0.62):
    """A thorn that has grown out of a shell: a swollen root, rings of growth, a bend towards `lean`, a dark point, or broken off at `broken`
    of its length. `root` is the shell's own `place` there, so that its blotches run on into the thorn. (points, faces, marks, place)"""
    rng = np.random.default_rng(seed)
    wide = (0.30 + 0.098 * long) * thick
    end = broken or 1.0
    count, sides = int(70 + 24 * long), 56
    share = np.linspace(-0.09, end, count)
    bend = np.radians(rng.uniform(42, 62))
    out, lean = unit(out), unit(lean - unit(out) * (unit(out) @ lean))
    angle = bend * np.clip(share, 0, 1) ** 1.3
    ways = np.cos(angle)[:, None] * out + np.sin(angle)[:, None] * lean
    line = at + np.concatenate([[[0, 0, 0]], np.cumsum(0.5 * (ways[1:] + ways[:-1]) * np.diff(share)[:, None] * long, 0)]) + share[0] * long * out
    cm = share * long
    radius = wide * np.clip(1 - np.clip(share, 0, 1), 0, 1) ** 0.82 + 0.035 + flare * wide * np.exp(-np.clip(cm + 0.1, 0, None) / (0.55 * wide + 0.15))
    if blunt:
        radius = np.maximum(radius, 0.40 * wide) * np.sqrt(np.clip(1 - np.clip((share - 0.91) / 0.0901, 0, 1) ** 2, 0, 1))
    edges = np.concatenate([[-5], np.cumsum(rng.uniform(0.12, 0.62, 60))])                  # growth rings: uneven, closer at the root
    k = np.searchsorted(edges, cm) - 1
    saw = (cm - edges[k]) / (edges[np.minimum(k + 1, 60)] - edges[k])
    strong = np.random.default_rng(seed + 1).uniform(0.3, 1, 62)[k] * (1 - eased(share, 0.35, 0.8)) * eased(cm, 0.1, 0.5)
    radius = radius * (1 + 0.060 * strong * np.sin(np.pi * saw**0.6) ** 1.3)
    turn = np.linspace(0, 2 * np.pi, sides, endpoint=False)
    first = lean
    second = np.cross(ways, first)
    first = unit(np.cross(second, ways))
    a, c = np.meshgrid(turn, cm)
    uneven = 1 + 0.014 * quiet(7 * np.cos(a), 7 * np.sin(a), 0.8, seed + 8) + 0.030 * quiet(6 * np.cos(a), 6 * np.sin(a) + 0.25 * c, 1.2, seed + 2) + 0.045 * quiet(2 * np.cos(a) + 0.3 * c, 2 * np.sin(a) + c, 1.3, seed + 3)
    p = line[:, None] + radius[:, None, None] * uneven[..., None] * (1.10 * np.cos(a)[..., None] * first[:, None] + 0.90 * np.sin(a)[..., None] * second[:, None])
    marks = {k: np.zeros(p.shape[:2]) for k in MARKS}
    marks["horn"] += eased(c + 0.25 * quiet(3 * np.cos(a), 3 * np.sin(a), 1.2, seed + 9), 0.15, 1.5)
    marks["tip"] += share[:, None] + 0.06 * quiet(3 * np.cos(a), c, 1.0, seed + 5)
    marks["groove"] += (0.45 * strong * eased(saw, 0.80, 0.97))[:, None] + 0.15 * bump(cm - 0.1, 0.25)[:, None]
    marks["grow"] += (strong * bump(saw - 0.35, 0.2))[:, None]
    marks["high"] += eased(share, 0.5, 1.0)[:, None] * 0.6
    rings = [p]
    if broken:                                              # torn across: an uneven face, lower on one side, fibres standing
        middle, way = line[-1], ways[-1]
        for share_ in (0.93, 0.8, 0.62, 0.42, 0.2, 0.02):
            q = middle + (p[-1] - middle) * share_
            flat = np.array([q @ first[-1], q @ second[-1]])
            q = q + way * (0.30 * quiet(flat[0], flat[1], 0.22, seed + 6) + 0.5 * ((q - middle) @ first[-1]) - 0.12 * (1 - share_))[:, None]
            rings.append(q[None])
        tilt = (0.5 * ((p[-1] - middle) @ first[-1]))[:, None] * way
        for back in range(6):
            p[-1 - back] += tilt * (1 - back / 6)
    p = np.vstack(rings)
    rows = len(p)
    for k in marks:
        extra = np.full((rows - count, sides), {"chip": 1.0, "horn": 1.0, "tip": end}.get(k, 0.0))
        marks[k] = np.vstack([marks[k], extra]).ravel()
    i = np.arange(rows - 1)[:, None] * sides
    j = np.arange(sides)
    faces = np.stack([i + j, i + (j + 1) % sides, i + sides + (j + 1) % sides, i + sides + j], -1).reshape(-1, 4)
    mid, f = line[count // 2], faces[(count // 2) * sides]
    q = p.reshape(-1, 3)
    if np.cross(q[f[1]] - q[f[0]], q[f[3]] - q[f[0]]) @ (q[f[0]] - mid) < 0:
        faces = faces[:, ::-1]
    place = np.stack([root[0] + np.abs(a / np.pi - 1) * 1.6 - 0.8, root[1] + c, 0 * c + root[2]], -1)
    place = np.vstack([place, np.repeat(place[-1:], rows - count, 0)]).reshape(-1, 3)
    return q, faces, marks, place


def hairs(roots, outs, long, seed, thick=0.016):
    """Short stiff hair, each a thin three-sided blade."""
    rng = np.random.default_rng(seed)
    count = len(roots)
    way = unit(outs + rng.normal(0, 0.42, (count, 3)) + (0, 0, -0.55))
    tall = (long * rng.uniform(0.5, 1.15, count))[:, None]
    side = unit(np.cross(way, rng.normal(0, 1, (count, 3))))
    other = np.cross(way, side)
    fall = np.array([0, 0, -1.0]) * tall * rng.uniform(0.1, 0.4, (count, 1))
    points = []
    for share, w in ((0.0, 1.0), (0.55, 0.8)):
        for a in (0, 2.1, 4.2):
            points.append(roots + way * tall * share + fall * share**2 + thick * w * (np.cos(a) * side + np.sin(a) * other))
    points.append(roots + way * tall + fall)
    points = np.stack(points, 1)
    own = np.array([(0, 1, 4, 3), (1, 2, 5, 4), (2, 0, 3, 5), (3, 4, 6, 6), (4, 5, 6, 6), (5, 3, 6, 6)])
    return points.reshape(-1, 3), (np.arange(count)[:, None, None] * 7 + own).reshape(-1, 4)


# ---------------------------------------------------------------- the pieces of this look

#: a wing case's outer edge: (height, how far round from the spine, cm); its inner edge lies `GAP` from the spine and gives way at the tip
WING_OUT = ((97.0, 7.5), (100.0, 10.6), (104.0, 12.8), (110.0, 15.0), (118.0, 17.2), (127.0, 18.9), (136.0, 19.4), (142.0, 18.2), (149.0, 15.5))
WING_IN = ((97.0, 2.6), (101.0, 1.5), (107.0, 0.85), (114.0, GAP), (148.0, GAP))


#: by sex: the belt's middle; the breast shells' upper and lower edge; the first band's top and how much of each band is seen, cm; how wide the trunk's shells are
LINES = {"Man": {"belt": 100.0, "breast": (146.0, 121.0), "bands": (123.0, (4.2, 2.8, 3.7, 2.6, 3.3)), "wide": 1.0}, "Woman": {"belt": 105.0, "breast": (144.5, 121.5), "bands": (124.0, (3.8, 2.6, 3.2, 2.6, 2.0)), "wide": 0.84}}
#: of each band: how deep it bows in the middle, how far its ends come down, how it leans, how wide it is against the others, cm
BANDS = ((1.9, 0.9, 0.25, 0.0), (1.3, 0.3, -0.35, 0.7), (2.0, 0.8, 0.10, -0.5), (1.4, 0.2, 0.40, 0.4), (1.8, 1.1, -0.20, -0.9))


def wing_case(m: Measured, table, seed):
    """One of the two shells of the back: domed, five ridges lengthwise, ends at the waist."""
    points, lengths = by_length(table[:63], int(np.argmin(np.abs(m.turns))))          # up to where the neck begins
    low, high = LINES[m.sex]["belt"] - 5.0, 148.5
    zs, outs = np.array(WING_OUT).T
    zi, ins = np.array(WING_IN).T

    def edges(z):
        z = 97.0 + (z - low) / (high - low) * 51.5                            # the outline is drawn for the man
        return np.interp(z, zi, ins), cubic(np.interp(np.arange(90, 151.0), zs, outs)[:, None], np.clip(z - 90, 0, 59.9), 0 * z)

    def where(s, t):
        z = high - (t + 1) / 2 * (high - low) - 1.8 * eased(s, -0.2, 1.0) * eased(-t, 0.3, 1.0)
        a, b = edges(z)
        x = a + (s + 1) / 2 * (b * LINES[m.sex]["wide"] - a)
        return cubic(points, z - m.zs[0], x - lengths[0])

    def off(s, t):
        dome = np.clip(1 - s**2, 0, 1) ** 0.8 * np.clip(1 - np.abs(t) ** 2.6, 0, 1) ** 0.7
        return 1.05 + 1.5 * dome + 0.70 * eased(t, 0.25, 0.8)              # over the belt

    def sculpt(x, y, s, t):
        # four raised ribs that draw together towards the tip, and shallow uneven pits in the fields between them: never a row, a row of pits reads as a seam
        lines = (s + 1) / 2 * 5.0 + 0.09 * quiet(x, y, 8.0, seed + 41)
        which = np.clip(np.round(lines), 1, 4)
        wide = (3.3 - 1.1 * eased(t, 0.1, 1.0)) * (lines - which)                   # from the nearest rib's middle, cm
        inside = eased(1 - np.abs(s), 0.02, 0.10) * eased(1 - np.abs(t) - 0.05 * np.abs(which - 2.5), 0.03, 0.20)
        strong = 0.80 + 0.35 * quiet(5.0 * which, y, 6.0, seed + 42) + 0.10 * quiet(9.0 * which, y, 1.1, seed + 43)
        rib = (bump(wide, 0.34) + 0.35 * bump(wide, 0.9)) * strong
        pits = pitted(x, y, 0.55, seed + 44) * eased(np.abs(wide), 0.45, 0.8) * eased(quiet(x, y, 4.5, seed + 45), -0.5, 0.7)
        height = (0.19 * rib - 0.030 * pits) * inside
        return height, np.maximum(0.55 * bump(np.abs(wide) - 0.62, 0.20), 0.8 * pits) * inside, bump(wide, 0.26) * inside
    return Shell("wing", (8.6, (high - low) / 2), where, off, sculpt, seed, corner=4.6, chips=6, step=0.075, spots=6, long=2 + seed % 2, pale=lambda s, t: 1 - eased(t, -0.25, 0.45))


def belly_band(m: Measured, table, number, seed):
    """One of the bands over the belly; each lies over the next one down and stands off at its lower edge."""
    points, lengths = by_length(table[:63], table.shape[1] // 2)          # the front's middle is the table's
    first, seen = LINES[m.sex]["bands"]
    bow, ends_, leans, more = BANDS[number]
    tall = seen[number] + 2.3
    top, wide = first - sum(seen[:number]), (18.6 - 0.35 * number + more) * LINES[m.sex]["wide"]

    def where(s, t):
        dip = (bow * (1 - np.abs(s) ** 1.7) + ends_ * np.abs(s) ** 4) * (0.55 + 0.45 * (t + 1) / 2)
        z = top - (t + 1) / 2 * tall - dip + leans * s + (0.15 + 0.22 * (t + 1) / 2) * quiet(s * wide, 0 * s, 5.0, seed + 51)
        return cubic(points, z - m.zs[0], s * wide - lengths[0])

    def off(s, t):
        return 0.75 + 1.15 * eased(t, -0.9, 1.0) + 0.30 * np.clip(1 - np.abs(s) ** 2, 0, 1)

    def sculpt(x, y, s, t):
        keel = bump(x + 0.25 * quiet(y, 0 * y, 3.0, seed + 52), 1.5) * (1 - 0.3 * quiet(x, y, 3.0, seed + 53))
        rng, furrow = np.random.default_rng(seed + 54), np.zeros_like(x)
        for at in np.cumsum(rng.uniform(0.9, 2.4, 6)) - tall / 2:                    # uneven furrows; most of them run out before the other side
            line = at + 0.5 * quiet(x, 0 * x, 6.0, rng.integers(1 << 30)) + rng.uniform(-0.05, 0.05) * x
            ends = np.sort(rng.uniform(-1.25, 1.25, 2)) + (-0.35, 0.35)
            furrow = np.maximum(furrow, bump(y - line, rng.uniform(0.10, 0.22)) * eased(s, ends[0], ends[0] + 0.3) * (1 - eased(s, ends[1] - 0.3, ends[1])) * rng.uniform(0.4, 1.0))
        furrow = furrow * eased(1 - np.abs(s), 0.02, 0.15) * eased(tall / 2 + 0.6 - np.abs(y), 0.9, 1.4)
        return 0.28 * keel - 0.09 * furrow + 0.03 * quiet(x, y, 1.1, seed + 55), 0.9 * furrow, 0.8 * keel
    return Shell(f"band{number}", (wide, tall / 2 + 0.6), where, off, sculpt, seed, corner=3.4 + 0.5 * (number % 3), chips=6, step=0.07, edge=0.34, spots=3, dull=1.0)


#: the three shells of a shoulder: (from, to) along the shoulder and down the arm, cm; half its width round the arm, cm; how far it
#: stands off at its upper and its lower edge; how much it is domed; how far it is turned to the back, cm
SPAULDER = (((1.8, 15.2), 13.4, (0.7, 2.5), 1.6, 1.0), ((11.3, 20.2), 11.9, (0.9, 2.0), 0.7, 0.6), ((16.8, 25.0), 10.0, (0.7, 1.7), 0.6, 0.2))
#: the spikes: (which shell, place along it -1 to 1, place round the arm -1 (front) to 1 (back), length cm, broken at which share of it)
SPIKES = ((0, 0.18, -0.47, 4.6, 0.0), (0, 0.05, -0.12, 7.0, 0.44), (0, 0.14, 0.20, 7.0, 0.0), (0, 0.06, 0.52, 5.4, 0.0), (1, 0.24, 0.30, 4.2, 0.0))


def spaulder(m: Measured, table, number, seed):
    (start, end), wide, (near, far), dome, turned = SPAULDER[number]
    points, lengths = by_length(table[:32], int(np.argmin(np.abs(m.rounds))))
    tall = end - start

    def where(s, t):
        q = start + (t + 1) / 2 * tall + (0.9 * s**2 * (1 if number else -1.2)) * eased(t, -1, 1) + 0.5 * s * (t + 1) / 2
        return cubic(points, q, s * wide * (1 - 0.10 * (1 - t) / 2) + turned - lengths[0])

    def off(s, t):
        return near + (far - near) * eased(t, -1.0, 1.0) + dome * np.clip(1 - s**2, 0, 1) * np.clip(1 - np.abs(t) ** 2.2, 0, 1)

    def sculpt(x, y, s, t):
        if number == 0:                                             # the large one: a broad fold where the spikes stand, and shallow rays down from it
            fold = bump(t - 0.10 - 0.05 * quiet(x, 0 * x, 5.0, seed + 61), 0.20) * eased(1 - np.abs(s), 0.05, 0.35)
            lines = s * 4.6 + 0.12 * quiet(x, y, 4.0, seed + 62) + 0.5
            gap = np.abs(lines - np.round(lines))
            low = eased(t, 0.20, 0.5)
            furrow = bump(gap * wide / 4.6, 0.17) * low
            height = 0.38 * fold + 0.13 * np.abs(np.sin(np.pi * lines)) ** 0.6 * low
            grain = np.clip(quiet(x, y, 0.36, seed + 63), 0.35, 1)
            return height - 0.018 * grain, 0.75 * furrow, np.maximum(fold * 0.7, 0.7 * low * eased(gap, 0.3, 0.5))
        lines = y / 2.5 + 0.15 * quiet(x, y, 5.0, seed + 64)
        gap = np.abs(lines - np.round(lines))
        furrow = bump(gap * 2.5, 0.15) * eased(1 - np.abs(s), 0.04, 0.3)
        grain = np.clip(quiet(x, y, 0.34, seed + 65), 0.35, 1)
        return 0.13 * np.abs(np.sin(np.pi * lines)) ** 0.6 - 0.018 * grain, 0.7 * furrow, 0.6 * eased(gap, 0.3, 0.5)
    return Shell(f"shoulder{number}", (wide, tall / 2), where, off, sculpt, seed, corner=3.2 if number == 0 else 4.0, chips=5, step=0.065, outward=-1)


class Parts:
    """What is drawn: {name: {"slot", "kind", "points", "faces", "marks", "place"}}."""

    def __init__(self):
        self.all = {}

    def add(self, slot, name, kind, points, faces, marks=None, place=None, side=1):
        assert name not in self.all, name                   # two parts of one name: the later would silently take the earlier's place
        points, faces = np.asarray(points, float), np.asarray(faces, int)
        if side < 0:                            # made as if it were the left one: turned over to the right
            points, faces = points * (-1, 1, 1), faces[:, ::-1]
        self.all[name] = {"slot": slot, "kind": kind, "points": points, "faces": faces, "marks": marks, "place": place}

    def shell(self, slot, shell, side=1, spikes=()):
        self.add(slot, f"{shell.name}_{side}", "shell", shell.points, shell.faces, shell.marks, shell.place, side)
        for k, (p, f, marks, place) in enumerate(spikes):
            self.add(slot, f"{shell.name}_spike{k}_{side}", "horn", p, f, marks, place, side)
