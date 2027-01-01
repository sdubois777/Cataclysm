"""What is laid on the leather outfit after it fell: seams, edges, the laced front, collar, shoulders, strap, belts, leg leather, hood, hands.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_leather_laid.py --
    B <bodies' folder> <work folder> <Sex>_<which> [tag=_s2]

Reads `leather_<name><tag>.npz` (the garments as they fell, `player_leather.py`) and writes `laid_<name><tag>.npz`: the parts, each with
its kind of surface and the slot it belongs to. NOTHING HERE IS DRAPED and nothing is pushed out from the skin: a seam is a step pressed
into the fallen leather, a panel or band is a second layer on the fallen net's own points, a strap lies where a line round the body meets
the outermost leather, and the hard parts (plates, buckles, pouches) are set on those. So every part sits on the folds that fell, and on
every body the same rows and columns carry the same part.

Lengths are centimetres, front -Y, left +X.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_clothes as pc  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_clothes_laid as cl  # noqa: E402
import player_leather as pl  # noqa: E402

try:                                    # Blender's own; the tests read what needs neither
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
except ImportError:
    Vector = BVHTree = None

SLOTS = ("HEAD", "SHOULDERS", "CHEST", "HANDS", "BELT", "PANTS", "BOOTS")
LAYER = 0.13                # a second layer of leather lies this far over the first
STRAP = 0.22                # a strap's thickness
UP = np.array([0.0, 0.0, 1.0])


def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


class Worn:
    """A fallen garment: its points, faces, the normals that look outward, and a tree to find it by."""

    def __init__(self, points, faces):
        self.p, self.faces = np.array(points, float), np.asarray(faces)
        self.fresh()

    def fresh(self):
        self.n = pb.normals_of(self.p, self.faces)
        self.tree = BVHTree.FromPolygons(self.p.tolist(), self.faces.tolist())

    def outer(self, middle, way, far=70.0):
        """Where a line from `middle` in the direction `way` leaves the garment for the last time: the outermost leather."""
        way = unit(way)
        hit = self.tree.ray_cast(Vector(middle + way * far), Vector(-way), far)
        return None if hit[0] is None else np.array(hit[0])

    def first(self, middle, way, far=30.0):
        """Where a line from `middle` inside a leg or an arm first meets the garment: its own leather, never the other leg's."""
        hit = self.tree.ray_cast(Vector(middle), Vector(unit(way)), far)
        return None if hit[0] is None else np.array(hit[0])


def both(*worn):
    """Several garments as one, to find the outermost of them."""
    points, faces, count = [], [], 0
    for w in worn:
        points.append(w.p)
        faces.append(w.faces + count)
        count += len(w.p)
    return Worn(np.vstack(points), np.vstack(faces))


def calmed(line, closed, turns=2):
    """A strap does not follow every small fold."""
    line = np.array(line, float)
    for _ in range(turns):
        if closed:
            line = 0.25 * np.roll(line, 1, 0) + 0.5 * line + 0.25 * np.roll(line, -1, 0)
        else:
            line[1:-1] = 0.25 * line[:-2] + 0.5 * line[1:-1] + 0.25 * line[2:]
    return line


def pressed(garment: Worn, under, over, outs, middle_of, least=0.22):
    """The leather under a belt lies flat under it: what stood further out than the belt's underside is laid back onto it. `under`
    and `over` are the belt's lower and upper edge, so a belt on a hip that widens downward presses nothing into the hip. Above
    the belt that runs out over 2 cm; under it over 5, so that a hem that ends there lies as flat as the belt holds it."""
    turn = np.arctan2(outs[:, 0], -outs[:, 1])
    low, high = under[:, 2].min() - 5.0, over[:, 2].max() + 2.2
    places = len(turn) - 1 if np.allclose(outs[0], outs[-1]) else len(turn)       # a closed belt's last place is its first
    for i in np.flatnonzero((garment.p[:, 2] > low) & (garment.p[:, 2] < high)):
        p = garment.p[i]
        mid = middle_of(p[2])
        off = (np.arctan2(p[0] - mid[0], -(p[1] - mid[1])) - turn + np.pi) % (2 * np.pi) - np.pi
        k = int(np.argmin(np.abs(off)))
        k2 = (k + (1 if off[k] > 0 else -1)) % places               # BETWEEN the belt's two nearest places: by the nearest alone the pressed edge is a saw
        w = abs(off[k]) / max(abs(off[k]) + abs(off[k2]), 1e-9)
        low_, high_, out = under[k] * (1 - w) + under[k2] * w, over[k] * (1 - w) + over[k2] * w, unit(outs[k] * (1 - w) + outs[k2] * w)
        beyond = max(p[2] - high_[2], 0.0) / 2.2 + max(low_[2] - p[2], 0.0) / 5.0
        if beyond < 1:
            t = float(np.clip((p[2] - low_[2]) / max(high_[2] - low_[2], 1e-6), 0, 1))
            mid = np.array([mid[0], mid[1], 0.0])
            edge = low_ * (1 - t) + high_ * t
            far, most = float((p - mid) @ out), float((edge - mid) @ out) - least
            if far > most:
                garment.p[i] = p - out * (far - most) * float(pc.smooth(1 - beyond))


def band_between(under, over, outs, deep=STRAP):
    """A belt between its lower and its upper edge, both lying on the leather. (points, faces)"""
    rings = np.stack([under, under + outs * deep, over + outs * deep, over], 1)
    count = len(under)
    faces = [(i * 4 + j, (i + 1) * 4 + j, (i + 1) * 4 + (j + 1) % 4, i * 4 + (j + 1) % 4) for i in range(count - 1) for j in range(4)]     # they look outward
    return rings.reshape(-1, 3), faces


def round_a_limb(worn: Worn, middle, side, tilt=0.0, count=41, start=0.3):
    """A line round a leg on its own leather, from before its inside over the front and the outside: points and outward directions."""
    line, outs = [], []
    for turn in np.linspace(start, 2 * np.pi + start, count):
        way = np.array([np.sin(turn) * side, -np.cos(turn), 0.0])
        at = worn.first(middle + [0, 0, tilt * np.cos(turn)], way)
        if at is not None:
            line.append(at)
            outs.append(way)
    return np.array(line), np.array(outs)


class Parts:
    def __init__(self):
        self.items, self.later, self.sewn = [], [], []
        self.notes = {}                             # numbers a piece was drawn by, for whoever measures it afterwards
        self.thin = []                              # which items are a second layer a millimetre or two over another: the game's net leaves them to the pictures

    def add(self, slot, kind, points, faces):
        assert slot in SLOTS, slot
        faces = [tuple(int(i) for i in f) for f in faces]
        self.items.append((slot, kind, np.asarray(points, float), np.array([f if len(f) == 4 else (*f, -1) for f in faces], int)))

    def layer(self, slot, kind, worn, quads, lift, down):
        """A second layer on a garment, made when everything has been laid: a belt may still press the leather under it."""
        self.later.append((slot, kind, worn, quads, lift, down))

    def sew(self, slot, worn, grid, line, closed, way, fine=1.0):
        """A seam's row of stitches, made when everything has been laid, as a layer is."""
        self.sewn.append((slot, worn, grid, line, closed, way, fine))

    def settle(self):
        for slot, kind, worn, quads, lift, down in self.later:
            worn.fresh()
            self.add(slot, kind, *lifted(worn.p, worn.n, quads, lift, down))
            self.thin.append(len(self.items) - 1)
        for seed, (slot, worn, grid, line, closed, way, fine) in enumerate(self.sewn):
            worn.fresh()
            self.add(slot, "thread", *stitches(worn, grid, line, closed, way, seed=seed, fine=fine))
        self.later, self.sewn = [], []


def lifted(p, n, quads, lift=0.0, down=0.05):
    """A second layer over the faces `quads` of a net: its points `lift` over the net's (one number, or one for each point of the
    net), and a wall round its border that reaches `down` under the net. (points, faces)"""
    quads = np.asarray(quads, int)
    used = np.unique(quads)
    to = np.full(len(p), -1)
    to[used] = np.arange(len(used))
    lift = np.broadcast_to(np.asarray(lift, float), (len(p),))
    faces = [tuple(to[q]) for q in quads]
    edges = {(int(a), int(b)) for q in quads for a, b in zip(q, np.roll(q, -1), strict=True)}
    faces += [(to[a], to[a] + len(used), to[b] + len(used), to[b]) for a, b in sorted(edges) if (b, a) not in edges]
    return np.vstack([p[used] + n[used] * lift[used, None], p[used] - n[used] * down]), faces


def quads_of(grid, closed=False, keep=None):
    """The faces between the rows and columns of a grid of numbers, turned as the grid's own garment turns them (`flip` by the caller)."""
    rows, cols = grid.shape
    out = []
    for j in range(rows - 1):
        for c in range(cols if closed else cols - 1):
            o = (c + 1) % cols
            if keep is None or keep(j, c):
                out.append((grid[j, c], grid[j, o], grid[j + 1, o], grid[j + 1, c]))
    return np.array(out, int)


def turned_out(p, n, quads):
    """`quads` turned so that they look where the normals `n` look."""
    quads = np.asarray(quads, int)
    across = np.cross(p[quads[:, 1]] - p[quads[:, 0]], p[quads[:, 2]] - p[quads[:, 0]])
    return quads if (across * n[quads[:, 0]]).sum() >= 0 else quads[:, ::-1]


def seam(worn: Worn, grid, line, closed, way=1, high=0.2, soft=1.3, seed=0, fine=1.0):
    """A panel seam of a garment, at its real size: along the column `line` (one for each row of `grid`) the panel on the side `way`
    lies OVER the other, a step of 1.5 to 2 mm (0.85 of `high`), and comes back down to the body over a few cm. The line wanders a
    little; it is answered as it then runs. The row of stitches beside it is `stitches`. `fine` is how many of this net's columns
    make one of the net of 7 mm that the widths here are counted in."""
    rows, cols = grid.shape
    line = np.asarray(line, float) + 0.35 * fine * pc.waves(31 + seed, rows, (2, 3, 5), closed=False)
    for j in range(rows):
        u = (np.arange(cols) - line[j]) * way
        if closed:
            u = (u + cols / 2) % cols - cols / 2
        u = u / fine
        over = np.clip(u + 0.5, 0, 1)
        d = 0.85 * high * over * over * (3 - 2 * over) * np.exp(-np.maximum(u, 0) / (3.0 * soft))
        d[np.abs(u) > 6 * soft + 2] = 0
        worn.p[grid[j]] += worn.n[grid[j]] * d[:, None]
    return line


def stitches(worn: Worn, grid, line, closed, way, apart=0.45, beside=0.45, seed=0, fine=1.0):
    """The row of stitches beside a seam, on the panel that lies over: each 3 to 4 mm long, the thread 1 mm, no two quite alike. (points, faces)"""
    rows, cols = grid.shape
    at, out = [], []
    for j in range(rows):
        c = line[j] + way * beside * fine
        i = int(np.floor(c))
        a, b = ((i % cols, (i + 1) % cols) if closed else (min(max(i, 0), cols - 1), min(max(i + 1, 0), cols - 1)))
        t = c - i
        at.append(worn.p[grid[j, a]] * (1 - t) + worn.p[grid[j, b]] * t)
        out.append(worn.n[grid[j, a]] * (1 - t) + worn.n[grid[j, b]] * t)
    at, out = np.array(at), np.array(out)
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(at, axis=0), axis=1))])
    places = np.arange(0.25, run[-1] - 0.25, apart)
    uneven = np.random.default_rng(100 + seed).uniform(-1, 1, (len(places), 3))
    made = []
    for s_, (shift, longer, askew) in zip(places, uneven, strict=True):
        k = int(np.clip(np.searchsorted(run, s_ + 0.06 * shift), 1, len(run) - 1))
        t = (s_ + 0.06 * shift - run[k - 1]) / max(run[k] - run[k - 1], 1e-6)
        way_out = unit(out[k - 1] * (1 - t) + out[k] * t)
        along = unit(at[k] - at[k - 1])
        along = along + np.cross(way_out, along) * 0.12 * askew
        made.append(box(at[k - 1] * (1 - t) + at[k] * t - way_out * 0.02, way_out, along, 0.1, 0.33 + 0.04 * longer, 0.07, 0.02))
    return joined(made)


def band(line, out, wide, deep=STRAP):
    """A strap along a line of points lying on the leather, `out` its outward directions: a flat box of four sides. (points, faces)"""
    line, out = np.asarray(line, float), unit(out)
    beside = unit(np.cross(np.gradient(line, axis=0), out))
    rings = np.stack([line + out * h + beside * w for h, w in ((-0.05, -wide / 2), (deep, -wide / 2), (deep, wide / 2), (-0.05, wide / 2))], 1)
    count = len(line)
    faces = [(i * 4 + j, i * 4 + (j + 1) % 4, (i + 1) * 4 + (j + 1) % 4, (i + 1) * 4 + j) for i in range(count - 1) for j in range(4)]
    faces += [(0, 3, 2, 1), tuple(4 * (count - 1) + k for k in range(4))]
    return rings.reshape(-1, 3), faces


def box(at, out, along, wide, long, deep, round_=0.25):
    """A flat box set on the leather at `at`: `long` along, `wide` beside, `deep` outward, its outer corners drawn in. (points, faces)"""
    out, along = unit(out), unit(along - unit(out) * float(along @ unit(out)))
    beside = np.cross(out, along)
    low = [at + along * a * long / 2 + beside * b * wide / 2 for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    top = [at + along * a * (long / 2 - round_) + beside * b * (wide / 2 - round_) + out * deep for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    faces = [(4, 5, 6, 7)] + [(k, (k + 1) % 4, 4 + (k + 1) % 4, 4 + k) for k in range(4)]
    return np.array(low + top), faces


def buckle(at, out, along, wide, long=1.9, bar=0.3):
    """A plain buckle: a frame of four bars, `long` along the strap, and its prong. (points, faces)"""
    out, along = unit(out), unit(along - unit(out) * float(along @ unit(out)))
    beside = np.cross(out, along)
    parts = []
    a, b = 0.5 * long, 0.5 * wide + 0.35
    for mid, way, far in (((a, 0), beside, 2 * b + bar), ((-a, 0), beside, 2 * b + bar), ((0, b), along, 2 * a), ((0, -b), along, 2 * a)):
        parts.append(box(at + along * mid[0] + beside * mid[1] + out * 0.2, out, way, bar, far, bar * 0.95, 0.05))
    parts.append(box(at + out * (0.2 + bar * 0.75) + along * 0.1, out, along, 0.65 * bar, 2 * a + 0.2, 0.6 * bar, 0.04))
    return joined(parts)


def joined(parts):
    points, faces, count = [], [], 0
    for p, f in parts:
        points.append(np.asarray(p, float))
        faces += [tuple(int(i) + count for i in face) for face in f]
        count += len(p)
    return np.vstack(points), faces


def cord(line, radius=0.13, sides=5):
    p, f = cl.rope(np.asarray(line, float), radius, sides)
    return p, [tuple(q) for q in f]


THONG = (0.45, 0.12)                              # a lace is a flat thong of leather: 4 to 5 mm wide, a good millimetre thick
HOLE = 0.27                                       # and the hole it is drawn through


def thong(line, out, beside, wide=THONG[0], deep=THONG[1]):
    """A flat thong along `line`: `out` the way off the leather, `beside` across it. (points, faces)"""
    line = np.asarray(line, float)
    rings = np.stack([line + out * h + beside * w for h, w in ((0.0, -wide / 2), (deep, -wide / 2), (deep, wide / 2), (0.0, wide / 2))], 1)
    count = len(line)
    faces = [(i * 4 + j, i * 4 + (j + 1) % 4, (i + 1) * 4 + (j + 1) % 4, (i + 1) * 4 + j) for i in range(count - 1) for j in range(4)]
    faces += [(0, 3, 2, 1), tuple(4 * (count - 1) + k for k in range(4))]
    return rings.reshape(-1, 3), faces


def lacing(left, right, out, lift=0.12, ends="low"):
    """A lace drawn crosswise through two rows of holes (`left` and `right`, the same count, in order); `out` the outward directions.
    It is a flat thong that GOES INTO each hole and comes out of the next; it begins as a bar between the two holes at one end and
    its two loose ends hang down a little out of the two holes at the other (`ends`: the "low" or the "high" end)."""
    parts = []
    h = min(lift, 0.05)
    into = 0.18
    for k in range(len(left) - 1):
        for over, (a, b) in enumerate(((left[k], right[k + 1]), (right[k], left[k + 1]))):       # the second lies over the first where they cross
            o = unit(out[k])
            mid = 0.5 * (a + b) + o * (h + 0.04 + over * THONG[1])
            line = cl.eased_line([a - o * into, a + o * h, mid, b + o * h, b - o * into], 11)
            parts.append(thong(line, o, unit(np.cross(b - a, o))))
    low_first = left[0][2] < left[-1][2]
    loose = 0 if (ends == "low") == low_first else -1
    bar = -1 - loose
    o = unit(out[bar])
    a, b = left[bar], right[bar]
    parts.append(thong(cl.eased_line([a - o * into, a + o * h, b + o * h, b - o * into], 9), o, unit(np.cross(b - a, o))))
    o = unit(out[loose])
    down = -UP - o * float(-UP @ o)                 # the loose ends hang as the leather under them runs
    down = unit(down) if np.linalg.norm(down) > 0.3 else unit(left[loose] - left[-1 - loose])
    for hole, long, lean in ((left[loose], 3.4, 0.22), (right[loose], 2.5, -0.3)):
        way = unit(down + np.cross(o, down) * lean)
        line = cl.eased_line([hole - o * into, hole + o * h, hole + way * 0.5 * long + o * (h + 0.05), hole + way * long + o * (h + 0.12)], 9)
        parts.append(thong(line, o, unit(np.cross(way, o))))
    return joined(parts)


def lace_holes(left, right, out, radius=HOLE):
    """The holes a lace is drawn through: small flat places on the leather that are given no material. (points, faces)"""
    parts = []
    for row in (left, right):
        for at, o in zip(row, out, strict=True):
            o = unit(o)
            e1 = unit(np.cross(o, UP if abs(o[2]) < 0.9 else np.array([1.0, 0.0, 0.0])))
            e2 = np.cross(o, e1)
            ring = [at + o * 0.012 + (np.cos(t) * e1 + np.sin(t) * e2) * radius for t in np.linspace(0, 2 * np.pi, 9)[:-1]]
            parts.append((np.array([at + o * 0.012] + ring), [(0, 1 + 2 * k, 2 + 2 * k, 1 + (2 * k + 2) % 8) for k in range(4)]))
    return joined(parts)


def round_the_body(worn: Worn, middle_of, height_of, turns, lift=0.0, floor=0.0):
    """A line round the body on the outermost leather: for each turn (radians, 0 in front, over the left), its point and outward direction.
    `height_of(x)` is the line's height where it lies `x` to the left. Under the height `floor` it hangs free, as far out as there."""
    line, outs = [], []
    for turn in turns:
        way = np.array([np.sin(turn), -np.cos(turn), 0.0])
        z = height_of(0.0)
        at = None
        for _ in range(3):
            at = worn.outer(middle_of(max(z, floor)), way)
            if at is None:
                break
            z = height_of(at[0])
        if at is not None:
            here = worn.outer(middle_of(z), way) if z < floor else None      # under `floor` it also stays outside what lies there
            if here is not None and (here - middle_of(z)) @ way > (at - middle_of(max(z, floor))) @ way:
                at = here
            at[2] = z
            line.append(at + way * lift)
            outs.append(way)
    return np.array(line), np.array(outs)


# ------------------------------------------------------------------ CHEST


def opening_half(z, sex):
    """Half the width of the jacket's open front, in columns of the fine net: narrow over the belt, wider to the neck."""
    return 1.0 + 2.2 * float(pc.smooth(z, pl.BELT_AT + 8, 146.0))


def chest(parts: Parts, body, told, f):
    """The jacket becomes a jacket: seams between its shaped panels, the front open over the linen and laced, a low collar, turned hems."""
    sex = body.sex
    worn = Worn(told["jacket"], told["jacket_faces"])
    ring, front, back, zs = told["jacket_ring"], told["jacket_front"], told["jacket_back"], told["jacket_rows"]
    waist = float(told["jacket_waist"])
    rows, around = ring.shape
    n = around // 4
    half, up = front.shape[1] // 2, front.shape[0] - 1
    k = pl.NECK * f
    low = int(np.argmin(np.abs(zs - (pl.BELT_AT + 3.5))))                 # the front opens from this row up
    # THE PANELS. Side seams, two seams over the breast and two over the shoulder blades that run in to the waist, and the back's middle.
    nip = np.exp(-((zs - waist) / 9.0) ** 2)
    c = f / 2                                       # widths below are counted in columns of the net of 7 mm; this net's are 7 mm / c
    nip = nip * c

    def sewn(grid, line, closed, way, **more):
        line = seam(worn, grid, line, closed, way, fine=c, **more)
        parts.sew("CHEST", worn, grid, line, closed, way, fine=c)
        return line

    round_ = [sewn(ring, 15 * f / 2 - 3.5 * nip, True, 1, seed=3), sewn(ring, np.full(rows, n), True, 1, seed=1),
              sewn(ring, 2 * n - 13 * f / 2 + 3.0 * nip, True, -1, high=0.21, seed=5), sewn(ring, np.full(rows, 2 * n), True, 1, high=0.19, seed=7),
              sewn(ring, 2 * n + 13 * f / 2 - 3.0 * nip, True, 1, high=0.21, seed=6), sewn(ring, np.full(rows, 3 * n), True, -1, seed=2),
              sewn(ring, around - 15 * f / 2 + 3.5 * nip, True, -1, seed=4)]
    v = np.linspace(0, 1, up + 1)
    reach = k + 0.55 * (half - k)
    left, right = sewn(front, half + 15 * f / 2 + (reach - 15 * f / 2) * v, False, 1, seed=8), sewn(front, half - 15 * f / 2 - (reach - 15 * f / 2) * v, False, -1, seed=9)
    yoke = 0.42 * up + 0.2 * up * (np.abs(np.arange(back.shape[1]) - half) / half) ** 2          # from shoulder to shoulder, lower in the middle
    low_rows = (np.arange(up + 1) < 0.42 * up + 1)
    behind = [sewn(back[low_rows], line[low_rows], False, way, high=0.21, seed=seed)       # the waist's seams end under the yoke
              for line, way, seed in ((half + 13 * f / 2 + (reach - 13 * f / 2) * v, 1, 10), (half - 13 * f / 2 - (reach - 13 * f / 2) * v, -1, 11))]
    middle = sewn(back[low_rows], np.full(int(low_rows.sum()), half), False, 1, high=0.19, seed=12)
    across = sewn(back.T, yoke, False, 1, high=0.22, seed=13)
    # WHICH HIDE each point is cut from: the eight panels between the seams from hem to shoulder, the yoke, the two sleeves
    panel = np.zeros(len(worn.p))
    for j in range(rows):
        panel[ring[j]] = sum((np.arange(around) >= line[j]).astype(float) for line in round_)
    columns = np.arange(front.shape[1])
    for j in range(up + 1):
        panel[front[j]] = np.where(columns >= left[j], 1, np.where(columns >= half, 0, np.where(columns >= right[j], 7, 6)))
        r = min(j, len(middle) - 1)
        under = np.where(columns >= behind[0][r], 2, np.where(columns >= middle[r], 3, np.where(columns >= behind[1][r], 4, 5)))
        panel[back[j]] = np.where(j >= across, 8, under)
    for number, name in enumerate(("sleeve_left", "sleeve_right")):
        panel[told[f"jacket_{name}"].ravel()] = 9 + number
    told["jacket_panel"] = panel
    worn.fresh()
    # THE OPEN FRONT: between the two front edges the linen shirt is seen, a little deeper than the leather.
    # At the neck, where the fallen net is held, a finer net stands in a comb of small creases: they are evened out there, and only there.
    faces_ = np.asarray(told["jacket_faces"])
    comb = np.zeros(len(worn.p))
    comb[front[1:].ravel()] = pc.smooth(worn.p[front[1:].ravel(), 2], 141.0, 147.0)
    worn.p = pc.evened(worn.p, faces_[faces_[:, 3] >= 0] if faces_.shape[1] == 4 else faces_, comb, int(4 * c * c))
    worn.fresh()
    wide = [c * opening_half(z, sex) for z in zs] + [c * opening_half(float(worn.p[front[r, half], 2]), sex) for r in range(1, up + 1)]       # (each row by its own height: no step at the armhole's row)
    edge = int(round(3 * c))                        # the front edges' second layer: three columns of 7 mm
    def at(j, i):                                   # the number of the point in the row j (ring rows, then the front's) and the column i from the front's middle
        return ring[j, i % around] if j < rows else front[j - rows + 1, half + i]
    total = rows + up
    linen, open_cols = [], {}
    for j in range(low, total):
        w = int(round(wide[j]))
        open_cols[j] = w
        part = wide[j] - w                          # THE EDGE RUNS BETWEEN TWO COLUMNS: the columns at it are drawn that part of a column over, or the edge is a stair
        for side in (1, -1):
            moves = {}
            for t in range(-min(w - 1, int(2 * c)), 2 * edge + 1):
                weight = 1.0 + t / (min(w - 1, int(2 * c)) + 1.0) if t < 0 else (1.0 if t <= edge else 1.0 - (t - edge) / (edge + 1.0))
                i = side * (w + t)
                moves[at(j, i)] = (worn.p[at(j, i + side)] - worn.p[at(j, i)]) * part * weight if part > 0 else (worn.p[at(j, i)] - worn.p[at(j, i - side)]) * part * weight
            for number, move in moves.items():
                worn.p[number] += move
        for i in range(-w + 1, w):
            worn.p[at(j, i)] -= worn.n[at(j, i)] * 0.17 * min(1.0, (w - abs(i)) / (1.5 * c))
    for j in range(low, total - 1):
        w = min(open_cols[j], open_cols[j + 1])
        for i in range(-w, w):
            linen.append((at(j, i), at(j, i + 1), at(j + 1, i + 1), at(j + 1, i)))
    linen = np.array(linen, int)
    own = {tuple(sorted(q)) for q in linen}
    faces = np.array([q for q in worn.faces if tuple(sorted(q)) not in own], int)
    worn.fresh()
    used = np.unique(linen)
    to = np.full(len(worn.p), -1)
    to[used] = np.arange(len(used))
    parts.add("CHEST", "linen", worn.p[used], turned_out(worn.p[used], worn.n[used], to[linen]))
    # the two front edges: a second layer two columns wide, and the lace through them
    edges, holes = [], {1: [], -1: []}
    for j in range(low, total - 1):
        for side in (1, -1):
            w = min(open_cols[j], open_cols[j + 1])
            for i in (range(w, w + edge) if side > 0 else range(-w - edge, -w)):
                edges.append((at(j, i), at(j, i + 1), at(j + 1, i + 1), at(j + 1, i)))
    parts.layer("CHEST", "leather", worn, turned_out(worn.p, worn.n, edges), LAYER, 0.05)
    steps = c * np.cumsum(2.6 + 1.2 * np.abs(pc.waves(41, 12, (2, 3), closed=False)))        # the holes are not evenly spaced
    for j in [low + int(2 * c) + int(s) for s in steps if low + int(2 * c) + int(s) < total - int(3 * c)]:
        for side in (1, -1):
            i = side * (open_cols[j] + int(round(1.5 * c)))
            holes[side].append(worn.p[at(j, i)] + worn.n[at(j, i)] * LAYER)
        holes[0] = holes.get(0, []) + [unit(worn.n[at(j, 0)])]
    p, q = lacing(np.array(holes[1]), np.array(holes[-1]), np.array(holes[0]))
    parts.add("CHEST", "lace", p, q)
    parts.add("CHEST", "hole", *lace_holes(np.array(holes[1]), np.array(holes[-1]), np.array(holes[0])))
    # THE HEM AND THE SLEEVES' ENDS: turned in, a second layer three rows wide
    hem = quads_of(ring[: 3 * f // 2 + 1], closed=True)
    parts.layer("CHEST", "leather", worn, turned_out(worn.p, worn.n, hem), LAYER, 0.12)
    for name in ("sleeve_left", "sleeve_right"):
        grid = told[f"jacket_{name}"]
        parts.layer("CHEST", "leather", worn, turned_out(worn.p, worn.n, quads_of(grid[-(3 * f // 2):], closed=True)), LAYER, 0.12)
    # THE COLLAR: low, standing at the neck, open in front
    w = open_cols[total - 1]
    loop = [front[up, half + i] for i in range(w, k + 1)] + [back[up, half + i] for i in range(k - 1, -k - 1, -1)] + [front[up, half + i] for i in range(-k + 1, -w + 1)]
    base = worn.p[loop]
    middle = np.array([0.0, 0.5 * (base[:, 1].min() + base[:, 1].max()), 0.0])
    away = unit((base - middle) * [1, 1, 0])
    run = np.arange(len(loop))
    high = 2.8 * pc.smooth(np.minimum(run, run[::-1]) / (5.0 * f))                           # it runs out to nothing at its two front ends
    tree = BVHTree.FromPolygons(body.corners.tolist(), body.faces.tolist())
    steps_up = 5
    grid = np.array([pc.pushed(base + UP * high[:, None] * s + away * (0.05 + 0.3 * s ** 1.5) * (high / 2.8)[:, None], tree, 0.4) for s in np.linspace(0, 1, steps_up)])
    numbers = np.arange(grid.shape[0] * grid.shape[1]).reshape(grid.shape[:2])
    quads = quads_of(numbers)
    points = grid.reshape(-1, 3)
    normals = pb.normals_of(points, quads)
    if (normals * np.tile(away, (steps_up, 1))).sum() < 0:
        quads, normals = quads[:, ::-1], -normals
    p, q = lifted(points, normals, quads, 0.0, 0.22)
    parts.add("CHEST", "leather", p, q)
    told["jacket_done"], told["jacket_done_faces"] = worn.p, faces
    return worn


def strap_and_pouches(parts: Parts, body, worn: Worn):
    """One strap from the right shoulder to the left hip, round the back; a buckle on the breast and two small pouches under it."""
    high = np.array([-8.5, 0.0, body.at["clavicle_l"][2] + 5.0])
    hip = worn.p[np.abs(worn.p[:, 2] - (pl.BELT_AT + 3.0)) < 1.0]
    low = np.array([hip[:, 0].max() - 2.0, 0.0, pl.BELT_AT + 3.0])                # on the left hip, never beside it
    y = float(body.at["spine_03"][1]) + 2.0
    middle = 0.5 * (high + low) + [0, y, 0]
    slope = unit(high - low)
    line, outs = [], []
    for turn in np.linspace(0, 2 * np.pi, 97)[:-1]:
        way = np.cos(turn) * np.array([0, -1.0, 0]) + np.sin(turn) * slope
        hit = worn.tree.ray_cast(Vector(middle + way * 70.0), Vector(-way), 70.0)
        if hit[0] is not None:
            line.append(np.array(hit[0]))
            outs.append(np.array(hit[1]) * (1.0 if np.array(hit[1]) @ way > 0 else -1.0))        # the strap lies flat on the leather there
    line, outs = np.array(line), unit(calmed(outs, True, 6))
    line = calmed(line, True, 3)
    line = np.vstack([line, line[:1]])
    outs = np.vstack([outs, outs[:1]])
    line = line + outs * 0.12
    p, q = band(line, outs, 3.0)
    parts.add("CHEST", "strap", p, q)
    count = len(line) - 1
    along = lambda i: line[(i + 1) % count] - line[(i - 1) % count]  # noqa: E731
    i = int(0.11 * count)
    p, q = buckle(line[i] + outs[i] * STRAP, outs[i], along(i), 3.0)
    parts.add("CHEST", "steel", p, q)
    for share, size in ((0.985, (3.8, 4.4, 1.1)), (0.948, (4.2, 4.8, 1.2)), (0.908, (4.0, 5.0, 1.2)), (0.868, (4.3, 4.6, 1.1)), (0.83, (3.8, 4.4, 1.1))):
        i = int(share * count)                      # a row of small flat pouches across the chest
        down = unit(np.cross(along(i), outs[i]))
        down = down if down[2] < 0 else -down
        mid = line[i] + outs[i] * STRAP + down * (0.5 * size[1] - 1.3)
        bag = box(mid, outs[i], down, size[0], size[1], size[2], 0.45)
        flap = box(mid - down * 0.28 * size[1] + outs[i] * size[2] * 0.75, outs[i], down, size[0] + 0.3, 0.5 * size[1], 0.26, 0.22)
        p, q = joined([bag, flap])
        parts.add("CHEST", "leather", p, q)
        p, q = box(mid + down * 0.02 * size[1] + outs[i] * (size[2] * 0.75 + 0.26), outs[i], down, 0.45, 0.45, 0.16, 0.1)
        parts.add("CHEST", "steel", p, q)


# ------------------------------------------------------------------ SHOULDERS


def shoulders(parts: Parts, told, worn: Worn, f):
    """Sewn rolls over both shoulders, pressed into the sleeve's own leather, and thin flat plates over them: three right, two left."""
    up = told["jacket_front"].shape[0] - 1
    for name, plates in (("sleeve_right", ((0, 6, 15, 1.0, 1.7), (3, 6, 14, 0.75, 1.5), (6, 6, 13, 0.55, 2.6))), ("sleeve_left", ((0, 6, 14, 0.9, 1.6), (3, 6, 13, 0.6, 2.4)))):
        grid = told[f"jacket_{name}"]
        rows, cols = grid.shape
        c = np.arange(cols)
        over = pc.smooth((11 * f - np.abs(c - up)) / (2.0 * f))                    # on the shoulder and the arm's outside, not under the arm
        p0, n0 = worn.p.copy(), worn.n.copy()
        for r in range(1, 15 * f // 2 + 1):
            rib = np.abs(np.sin(np.pi * (r - 0.5) / (1.5 * f))) ** 0.7 * (1 - 0.3 * (r / (15 * f // 2)))
            worn.p[grid[r]] += worn.n[grid[r]] * (0.5 * rib * over)[:, None]
        for first, long, wide, lift0, lift1 in plates:
            long = long * f // 2                    # a plate's rows are counted on the net of 7 mm
            v = np.arange(long + 1)
            net = np.zeros((long + 1, 13, 3))
            nor = np.zeros_like(net)
            for j in v:
                reach = 0.31 * wide * f * (1 - 0.45 * (j / long) ** 2.2)            # drawn in to a blunt point below
                at = up + np.linspace(-reach, reach, 13)
                lo = np.floor(at).astype(int)
                t = (at - lo)[:, None]
                row = grid[min(first * f // 2 + j, rows - 1)]
                net[j] = p0[row[lo % cols]] * (1 - t) + p0[row[(lo + 1) % cols]] * t
                nor[j] = unit(n0[row[lo % cols]] * (1 - t) + n0[row[(lo + 1) % cols]] * t)
                net[j] += nor[j] * (lift0 + (lift1 - lift0) * (j / long) ** 1.6)    # its lower edge stands off the arm
            numbers = np.arange(net.shape[0] * 13).reshape(net.shape[:2])
            points, normals = net.reshape(-1, 3), nor.reshape(-1, 3)
            p, q = lifted(points, normals, turned_out(points, normals, quads_of(numbers)), 0.0, 0.14)
            parts.add("SHOULDERS", "strap", p, q)
    worn.fresh()


# ------------------------------------------------------------------ BELT


def belts(parts: Parts, body, worn: Worn, garments=()):
    """Two belts: one level with a small buckle, the lower one slanting to the left hip, where it hangs past the jacket's hem, with a
    large buckle in front, a ring where its ends meet, and two small flat pouches behind."""
    y = float(body.at["pelvis"][1]) + 1.5
    middle = lambda z: np.array([0.0, y, z])  # noqa: E731
    hem = float(np.median(garments[0].p[np.argsort(garments[0].p[:, 2])[:200], 2])) if garments else 0.0
    for wide, height, which, start, lift in ((4.5, lambda x: pl.BELT_AT, "upper", 0.1, 0.0), (5.0, lambda x: pl.BELT_AT - 4.0 - 2.6 * x / 17.0, "lower", 1.25, 0.28)):
        turns = np.linspace(start, 2 * np.pi + start, 121)
        floor = hem + 2.4 if which == "lower" else 0.0
        edges = []
        for way in (-1, 1):                         # the belt's lower and upper edge, each where it meets the outermost leather
            edge, outs = round_the_body(worn, middle, lambda x, way=way, height=height, wide=wide: height(x) + way * 0.5 * wide, turns, floor=floor)
            edge = np.vstack([calmed(edge[:-1], True, 4), edge[-1:]])
            edge[-1] = edge[0]                      # the belt is a closed ring: its two ends lie in one place
            edges.append(edge)
        under, over = edges
        assert len(under) == len(over) == len(turns), (len(under), len(over))
        for garment in garments:
            pressed(garment, under, over, outs, middle)
        under, over = under + outs * lift, over + outs * lift      # the lower belt hangs loosely over the upper one where they cross
        line = 0.5 * (under + over)
        p, q = band_between(under, over, outs)
        parts.add("BELT", "strap", p, q)
        count = len(line)
        along = lambda i, line=line, count=count: line[min(i + 1, count - 1)] - line[max(i - 1, 0)]  # noqa: E731
        if which == "upper":
            p, q = buckle(line[1] + outs[1] * STRAP, outs[1], along(1), wide, 2.4, 0.34)
            parts.add("BELT", "steel", p, q)
            tip = [line[k] + outs[k] * (STRAP + 0.05) for k in range(1, 13)]             # the belt's end, drawn through and lying on the belt
            p, q = band(np.array(tip), outs[1:13], wide - 0.5, 0.18)
            parts.add("BELT", "strap", p, q)
        else:
            ring = [line[0] + outs[0] * 0.3 + 1.6 * (np.cos(a) * unit(along(0)) + np.sin(a) * UP) for a in np.linspace(0, 2 * np.pi, 13)]
            p, q = cord(np.array(ring), 0.2, 5)                                             # a ring before the left hip, where the belt's ends meet
            parts.add("BELT", "steel", p, q)
            i = int(round((2 * np.pi - 0.32 - start) / (2 * np.pi) * (count - 1)))         # the large buckle, a little to the right of the middle
            p, q = buckle(line[i] + outs[i] * STRAP, outs[i], along(i), wide, 5.0, 0.38)       # its bar is 3 to 4 mm of steel
            parts.add("BELT", "steel", p, q)
            for share, size in ((0.24, (5.6, 6.0, 1.4)), (0.37, (4.8, 5.4, 1.3))):
                i = int(share * count)
                mid = line[i] + outs[i] * STRAP - UP * (0.5 * size[1] - 2.2)
                bag = box(mid, outs[i], -UP, size[0], size[1], size[2], 0.5)
                flap = box(mid + UP * 0.28 * size[1] + outs[i] * size[2] * 0.75, outs[i], -UP, size[0] + 0.3, 0.5 * size[1], 0.28, 0.25)
                p, q = joined([bag, flap])
                parts.add("BELT", "leather", p, q)


# ------------------------------------------------------------------ PANTS


def pants(parts: Parts, body, told, f):
    """Cloth trousers with leather sewn over the fronts and outsides of the legs, laced on the outer thigh, a buckled strap above each
    knee and a small piece on it."""
    worn = Worn(told["trousers"], told["trousers_faces"])
    ring, zs = told["trousers_ring"], told["trousers_zs"]
    around = ring.shape[1]
    crotch_row = ring.shape[0] - 1
    parts.sew("PANTS", worn, ring, seam(worn, ring, np.full(ring.shape[0], around // 2), True, 1, high=0.2, seed=21), True, 1)       # the seat's seam
    worn.fresh()
    for side, name in ((1, "trousers_left"), (-1, "trousers_right")):
        grid = told[name]
        rows, cols = grid.shape
        # columns: 0 lies before the leg's inside, they go over the front and the outside to the back; the last ones lie between the legs
        first, slit, last = 2, int(0.375 * cols), int(0.53 * cols) + 5
        top = int(np.argmin(np.abs(zs - 62.0)))                      # the lace ends here
        end = rows - 4
        def leather(j, c, first=first, slit=slit, last=last, top=top, end=end):
            if j >= end or not first <= c < last:
                return False
            return not (j < top and c in (slit - 1, slit))           # open along the outer thigh: the cloth is seen under the lace
        quads = list(quads_of(grid, closed=True, keep=leather))
        for c in range(first, last):                                  # and up over the hip to the band, between the same two seams
            for j in range(2, crotch_row):
                a, b = (c, c + 1) if side > 0 else ((-c) % around, (-c - 1) % around)
                quads.append((ring[j, a], ring[j, b], ring[j + 1, b], ring[j + 1, a]))
        p, q = lifted(worn.p, worn.n, turned_out(worn.p, worn.n, quads), LAYER, 0.04)
        parts.add("PANTS", "leather", p, q)
        steps = np.cumsum(2.3 + 1.0 * np.abs(pc.waves(43 + side, 9, (2, 3), closed=False)))
        js = [1 + int(s) for s in steps if 1 + int(s) < top - 1]
        left = np.array([worn.p[grid[j, slit - 2]] + worn.n[grid[j, slit - 2]] * LAYER for j in js])
        right = np.array([worn.p[grid[j, slit + 2]] + worn.n[grid[j, slit + 2]] * LAYER for j in js])
        outs = np.array([unit(worn.n[grid[j, slit]]) for j in js])
        p, q = lacing(left, right, outs, ends="high")
        parts.add("PANTS", "lace", p, q)
        parts.add("PANTS", "hole", *lace_holes(left, right, outs))
        # the strap above the knee, and the knee's piece
        j = int(np.argmin(np.abs(zs - 60.0)))
        line, outs = round_a_limb(worn, worn.p[grid[j]].mean(0), side, 1.2)
        line = calmed(line, False, 1)
        p, q = band(line, outs, 1.9)
        parts.add("PANTS", "strap", p, q)
        p, q = buckle(line[5] + outs[5] * STRAP, outs[5], line[6] - line[4], 1.9)
        parts.add("PANTS", "steel", p, q)
        front = int(round(0.118 * cols))                              # the column before the knee
        a, b = int(np.argmin(np.abs(zs - 58.3))), int(np.argmin(np.abs(zs - 47.0)))
        long = b - a
        net, nor = np.zeros((long + 1, 9, 3)), np.zeros((long + 1, 9, 3))
        for v in range(long + 1):
            reach = 0.1 * cols * np.sqrt(max(1 - 0.9 * (2 * v / long - 0.75) ** 2, 0.04))
            at = front + np.linspace(-reach, reach, 9)
            lo = np.floor(at).astype(int)
            t = (at - lo)[:, None]
            row = grid[a + v]
            net[v] = worn.p[row[lo % cols]] * (1 - t) + worn.p[row[(lo + 1) % cols]] * t
            nor[v] = unit(worn.n[row[lo % cols]] * (1 - t) + worn.n[row[(lo + 1) % cols]] * t)
        for _ in range(3):                                            # a piece of thick leather does not take the cloth's small folds
            net[1:-1] = 0.25 * net[:-2] + 0.5 * net[1:-1] + 0.25 * net[2:]
        net += nor * 0.5
        numbers = np.arange(net.shape[0] * 9).reshape(net.shape[:2])
        points, normals = net.reshape(-1, 3), nor.reshape(-1, 3)
        p, q = lifted(points, normals, turned_out(points, normals, quads_of(numbers)), 0.0, 0.3)
        parts.add("PANTS", "strap", p, q)
    return worn


# ------------------------------------------------------------------ HANDS


def limb_net(body, tree, start, end, shares, columns, room, first_way):
    """A net round a limb between two joints: rows at the `shares` of the way, `columns` round, `room` off the skin. (points [rows, columns, 3])"""
    axis = unit(end - start)
    long = float(np.linalg.norm(end - start))
    e1 = unit(first_way - axis * float(first_way @ axis))
    e2 = np.cross(axis, e1)
    net = np.zeros((len(shares), columns, 3))
    for j, share in enumerate(shares):
        base = start + axis * long * share
        far = np.zeros(columns)
        ways = [np.cos(a) * e1 + np.sin(a) * e2 for a in np.arange(columns) / columns * 2 * np.pi]
        for i, way in enumerate(ways):
            hit = tree.ray_cast(Vector(base), Vector(way), 12.0)
            far[i] = hit[3] if hit[0] is not None else 4.0
        for _ in range(2):
            far = np.maximum(far, 0.5 * (np.roll(far, 1) + np.roll(far, -1)))
        net[j] = base + np.array(ways) * (far + room)[:, None]
    return net


def hands(parts: Parts, body, f):
    """Cloth sleeves from the elbow to the wrist, bracers laced on the inside of the forearm over them, and gloves with open fingers."""
    tree = BVHTree.FromPolygons(body.corners.tolist(), body.faces.tolist())
    for side, tail in ((1, "_l"), (-1, "_r")):
        elbow, wrist = body.at[f"lowerarm{tail}"], body.at[f"hand{tail}"]
        inward = np.array([-side, 0.0, 0.0])
        cloth = limb_net(body, tree, elbow, wrist, np.linspace(-0.22, 0.99, 22), 24, 0.22, inward)
        numbers = np.arange(cloth.shape[0] * 24).reshape(cloth.shape[:2])
        points = cloth.reshape(-1, 3)
        quads = quads_of(numbers, closed=True)
        middle = np.repeat(cloth.mean(1), 24, 0)
        parts.add("HANDS", "cloth", points, turned_out(points, unit(points - middle), quads))
        shares = np.linspace(0.1, 0.93, 18)
        guard = limb_net(body, tree, elbow, wrist, shares, 30, 0.5, inward)
        numbers = np.arange(guard.shape[0] * 30).reshape(guard.shape[:2])
        points = guard.reshape(-1, 3)
        normals = unit(points - np.repeat(guard.mean(1), 30, 0))
        quads = quads_of(numbers, closed=True, keep=lambda j, c: c not in (0, 29))       # open along the inside
        p, q = lifted(points, normals, turned_out(points, normals, quads), 0.0, 0.25)
        parts.add("HANDS", "strap", p, q)
        steps = np.cumsum(1.4 + 0.8 * np.abs(pc.waves(47 + side, 8, (2, 3), closed=False)))
        js = [int(s) for s in steps if int(s) < len(shares) - 1]
        p, q = lacing(guard[js, 2], guard[js, 28], normals.reshape(guard.shape)[js, 0], 0.05, ends="high")
        parts.add("HANDS", "lace", p, q)
        parts.add("HANDS", "hole", *lace_holes(guard[js, 2], guard[js, 28], normals.reshape(guard.shape)[js, 0]))
        for j in (3, 14):                                             # two narrow straps round it
            line = np.vstack([guard[j, 1:30], guard[j, 1:2]])
            p, q = band(line, unit(line - guard[j].mean(0)), 1.3, 0.2)
            parts.add("HANDS", "leather", p, q)
        # the glove: a net of its own round the hand from the wrist to the knuckles, the fingers and the thumb come out of it
        knuckle = body.at[f"middle_01{tail}"]
        axis = unit(knuckle - wrist)
        long = float(np.linalg.norm(knuckle - wrist))
        e1 = unit(np.cross(axis, UP))
        e2 = np.cross(axis, e1)
        thumb = sum(body.weights[:, i] for i, b in enumerate(body.bones) if b.startswith("thumb") and b.endswith(tail))
        own = (body.arm > 0.5) & (body.corners[:, 0] * side > 0) & (thumb < 0.35)
        rel = body.corners[own] - wrist
        along_it = rel @ axis
        spokes, stations = 18, np.linspace(-2.2, long - 0.2, 12)
        net = np.zeros((len(stations), spokes, 3))
        for k, at in enumerate(stations):
            near = rel[np.abs(along_it - at) < 0.9]
            mid, far = spoked(np.column_stack([near @ e1, near @ e2]), spokes)
            turn = np.arange(spokes) / spokes * 2 * np.pi
            net[k] = wrist + axis * at + np.outer(mid[0] + np.sin(turn) * (far + 0.3), e1) + np.outer(mid[1] + np.cos(turn) * (far + 0.3), e2)
        numbers = np.arange(net.shape[0] * spokes).reshape(net.shape[:2])
        points = net.reshape(-1, 3)
        normals = unit(points - np.repeat(net.mean(1), spokes, 0))
        p, q = lifted(points, normals, turned_out(points, normals, quads_of(numbers, closed=True)), 0.0, 0.25)
        parts.add("HANDS", "leather", p, q)
        line = np.vstack([net[2], net[2, :1]])
        p, q = band(line, unit(line - net[2].mean(0)), 1.1, 0.16)
        parts.add("HANDS", "strap", p, q)


# ------------------------------------------------------------------ BOOTS


def spoked(points, count):
    """The outline round a flat cloud of points as `count` spokes from its middle: (middle, lengths). The cloud's hollows are bridged."""
    hull = pb.hull(points)
    mid = 0.5 * (hull.min(0) + hull.max(0))
    a, b = hull - mid, np.roll(hull, -1, 0) - mid
    far = np.zeros(count)
    for i, turn in enumerate(np.arange(count) / count * 2 * np.pi):
        d = np.array([np.sin(turn), np.cos(turn)])
        e = b - a
        den = d[0] * e[:, 1] - d[1] * e[:, 0]
        ok = np.abs(den) > 1e-9
        t = np.where(ok, (a[:, 0] * e[:, 1] - a[:, 1] * e[:, 0]) / np.where(ok, den, 1), -1)
        u = np.where(ok, (a[:, 0] * d[1] - a[:, 1] * d[0]) / np.where(ok, den, 1), -1)
        hit = t[(t > 0) & (u >= -1e-6) & (u <= 1 + 1e-6)]
        far[i] = hit.min() if len(hit) else 0.0
    return mid, far


def boots(parts: Parts, body, told, worn: Worn, f):
    """Soft boots: the shaft is a second, thicker layer on the trouser leg as it fell (so its folds at the ankle are the leg's own),
    laced in front to under the knee, with a turned cuff and a strap at the ankle; the foot is a shoe round the foot, on a thin sole."""
    zs = told["trousers_zs"]
    top = int(np.argmin(np.abs(zs - 43.0)))
    for side, name in ((1, "trousers_left"), (-1, "trousers_right")):
        grid = told[name]
        rows, cols = grid.shape
        front = int(round(0.125 * cols))
        thick = np.zeros(len(worn.p))
        for j in range(top, rows):
            thick[grid[j]] = 0.34 + (0.2 if j < top + 3 else 0.0)        # the cuff is turned over
        shaft = quads_of(grid[top:], closed=True, keep=lambda j, c, front=front: c not in (front - 1, front))
        p, q = lifted(worn.p, worn.n, turned_out(worn.p, worn.n, shaft), thick, 0.05)
        parts.add("BOOTS", "strap", p, q)
        tongue = quads_of(grid[top:], closed=True, keep=lambda j, c, front=front: c in (front - 1, front))
        p, q = lifted(worn.p, worn.n, turned_out(worn.p, worn.n, tongue), 0.2, 0.05)
        parts.add("BOOTS", "leather", p, q)
        steps = np.cumsum(1.7 + 0.8 * np.abs(pc.waves(53 + side, 16, (2, 3), closed=False)))
        js = [top + 1 + int(s) for s in steps if top + 1 + int(s) < rows - 2]
        left = np.array([worn.p[grid[j, front - 2]] + worn.n[grid[j, front - 2]] * 0.34 for j in js])
        right = np.array([worn.p[grid[j, front + 2]] + worn.n[grid[j, front + 2]] * 0.34 for j in js])
        outs = np.array([unit(worn.n[grid[j, front]]) for j in js])
        p, q = lacing(left, right, outs, 0.1, ends="high")
        parts.add("BOOTS", "lace", p, q)
        parts.add("BOOTS", "hole", *lace_holes(left, right, outs))
        j = int(np.argmin(np.abs(zs - 14.0)))
        line, outs = round_a_limb(worn, worn.p[grid[j]].mean(0), side, 0.8)
        p, q = band(calmed(line, False, 1) + outs * 0.34, outs, 1.5)
        parts.add("BOOTS", "leather", p, q)
        p, q = buckle(line[12] + outs[12] * (0.34 + STRAP), outs[12], line[13] - line[11], 1.5)
        parts.add("BOOTS", "steel", p, q)
        # the shoe: cross cuts of the foot from heel to toe, each bridged round (no toes), on a sole
        foot = body.corners[(body.corners[:, 2] < 11.5) & (body.corners[:, 0] * side > 0) & body.trunk]
        back, tip = foot[:, 1].max(), foot[:, 1].min()
        stations = np.linspace(back + 1.3, tip - 1.7, 34)
        spokes = 20
        net = np.zeros((len(stations), spokes, 3))
        for k, y in enumerate(stations):
            near = foot[np.abs(foot[:, 1] - np.clip(y, tip + 0.8, back - 0.8)) < 1.1][:, [0, 2]]
            mid, far = spoked(near, spokes)
            beyond = max(y - back, tip - y, 0.0)                                                   # past the heel and the toes it is drawn round
            close = np.sqrt(max(1 - (beyond / 1.8) ** 2, 0.0))
            turn = np.arange(spokes) / spokes * 2 * np.pi
            net[k] = np.column_stack([mid[0] + np.sin(turn) * (far + 0.65) * close, np.full(spokes, y), np.maximum(mid[1] + np.cos(turn) * (far + 0.65) * close, 0.5)])
        numbers = np.arange(net.shape[0] * spokes).reshape(net.shape[:2])
        points = np.vstack([net.reshape(-1, 3), net[0].mean(0), net[-1].mean(0)])
        normals = unit(points - np.repeat(np.vstack([net.mean(1), net[:1].mean(1), net[-1:].mean(1)]), [spokes] * len(stations) + [1, 1], 0) + [0, 1e-6, 0])
        quads = turned_out(points, normals, quads_of(numbers, closed=True))
        ends = [(numbers[0, (c + 1) % spokes], numbers[0, c], len(points) - 2) for c in range(spokes)] + [(numbers[-1, c], numbers[-1, (c + 1) % spokes], len(points) - 1) for c in range(spokes)]
        if not np.array_equal(quads[0], quads_of(numbers, closed=True)[0]):
            ends = [e[::-1] for e in ends]
        parts.add("BOOTS", "strap", points, [tuple(q) for q in quads] + ends)
        under = foot[foot[:, 2] < 3.0][:, :2]
        mid, far = spoked(under, 40)
        turn = np.arange(40) / 40 * 2 * np.pi
        edge = np.column_stack([mid[0] + np.sin(turn) * (far + 0.75), mid[1] + np.cos(turn) * (far + 0.75)])
        points = np.vstack([np.column_stack([edge, np.full(40, 0.0)]), np.column_stack([edge, np.full(40, 0.85)]), [[mid[0], mid[1], 0.85]]])
        faces = [(c, (c + 1) % 40, 40 + (c + 1) % 40, 40 + c) for c in range(40)] + [(40 + c, 40 + (c + 1) % 40, 80) for c in range(40)]
        if np.cross(points[1] - points[0], points[40] - points[0]) @ (points[0] - points[80]) < 0:
            faces = [face[::-1] for face in faces]
        parts.add("BOOTS", "sole", points, faces)


# ------------------------------------------------------------------ HEAD


def radial(points, centre, turns):
    """How far the outline round a flat cloud of points (its hollows bridged) lies from `centre` in the directions `turns`
    (radians, 0 in front, over the left)."""
    hull = pb.hull(points)
    a, b = hull - centre, np.roll(hull, -1, 0) - centre
    e = b - a
    far = np.zeros(len(turns))
    for i, turn in enumerate(turns):
        d = np.array([np.sin(turn), -np.cos(turn)])
        den = d[0] * e[:, 1] - d[1] * e[:, 0]
        ok = np.abs(den) > 1e-9
        safe = np.where(ok, den, 1.0)
        r = np.where(ok, (a[:, 0] * e[:, 1] - a[:, 1] * e[:, 0]) / safe, -1.0)
        w = np.where(ok, (a[:, 0] * d[1] - a[:, 1] * d[0]) / safe, -1.0)
        hit = r[(r > 0) & (w >= -1e-6) & (w <= 1 + 1e-6)]
        far[i] = hit.min() if len(hit) else 0.0
    return far


HOOD_OVER, HOOD_BEHIND, HOOD_BESIDE = 6.5, 4.0, 3.0      # room: its tip over the skull, its back behind the head, its sides beside the ears
HOOD_TIP_BACK = 5.0                                       # the tip sits behind the crown
HOOD_BRIM = 7.5                                           # the point of its front edge stands this far before the brow
HOOD_NECK = (3.5, 3.0)                                    # drawn in at the neck: this far beside it and behind it
HOOD_MANTLE = 8.0                                         # below the neck it lies on the shoulders as a short mantle, this broad at the sides
#: The folds where it is drawn in: (round from the front, height, half its breadth in radians, slant) for the right side and the left.
#: They are not each other's mirror image. Lines of a fixed angle run together where the hood is narrowest and open out above and below.
HOOD_FOLDS = (((0.95, 1.2, 0.10, 0.15), (1.42, 0.85, 0.085, -0.10), (1.90, 1.35, 0.12, 0.05), (2.50, 1.0, 0.10, -0.20)),
              ((1.10, 1.0, 0.09, -0.12), (1.62, 1.4, 0.125, 0.10), (2.25, 1.1, 0.10, 0.22)))
#: Creases of the slack crown, from the tip towards the cheeks: (round from the front at the tip, how far it turns forward on the way).
#: THE MANTLE OVER ANOTHER SET'S CHEST PIECE (the iron cuirass: a collar's rim and a back plate's upper edges came through it from
#: behind): how far it stands off it, cm; between which angles from the front the moving-out grows from nothing to all of it (the
#: front and the front corners stay as the owner approved them); and over which rows before the neck's ring it ends: the ring, the
#: narrowest line, does not move, so that the mantle leaves it more flatly and lies on the rim.
HOOD_CLEAR = 0.4
HOOD_HEM = 4                   # the mantle's lowest rows, which are its hem
HOOD_CLEAR_SEEN = 2.6          # how far outside the mantle the other chest is looked for, cm
HOOD_CLEAR_FADE = (0.75, 1.45)
HOOD_CLEAR_ROWS = (-1, 0)
HOOD_CLEAR_RING = (1, 4)       # and where the ring itself still lets a rim through once the mantle lies over it: the ring too, to three rows above
HOOD_VALLEY = 0.45                                        # between two folds the hide lies this far inside the drawn-in line
HOOD_CREASES = (((1.5, 0.7), (2.3, 0.9)), ((1.1, 0.4), (1.7, 0.8), (2.6, 1.1)))


def hood_folds(turn, lower):
    total = np.zeros(np.shape(turn))
    for side, folds in enumerate(HOOD_FOLDS):
        for at, high, half, slant in folds:
            centre = at + slant * lower / 10.0
            total = total + high * np.exp(-((turn - (centre if side == 0 else 2 * np.pi - centre)) / half) ** 2)
    return total


def evenly(line, count):
    """`count` places evenly along a line: (places, the line's direction at each, where each lies between the line's points, their distance)."""
    line = np.asarray(line, float)
    run = np.r_[0.0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    at = (np.arange(count) + 0.5) * run[-1] / count
    place = lambda where: np.column_stack([np.interp(where, run, line[:, k]) for k in range(3)])  # noqa: E731
    return place(at), unit(place(at + 0.2) - place(at - 0.2)), np.interp(at, run, np.arange(len(line))), run[-1] / count


def thong_stitches(line, normals, count, across=False, lift=0.0):
    """Stitches of a thong, sewn by hand, about 3 mm thick: `count` of them along `line`, lying along it, or `across` it (a seam's
    whip stitches, slanting over the raised seam). (points, faces) of all of them."""
    places, ahead, where, step = evenly(line, count)
    normals = np.asarray(normals, float)
    out = unit(np.column_stack([np.interp(where, np.arange(len(normals)), normals[:, k]) for k in range(3)]))
    points, faces = [], []
    for c, a, n in zip(places, ahead, out, strict=True):
        if across:
            way = unit(unit(np.cross(n, a)) + 0.45 * a)
            line_ = [c + way * w + n * h for w, h in ((-0.6, -0.26), (-0.35, -0.08), (0.0, 0.05), (0.35, -0.08), (0.6, -0.26))]
        else:
            way, half = a, 0.31 * step
            line_ = [c + way * w * half + n * (lift + h) for w, h in ((-1.0, -0.06), (-0.6, 0.02), (0.6, 0.02), (1.0, -0.06))]
        p, q = thong(line_, n, unit(np.cross(way, n)), 0.3, 0.12)
        faces += [tuple(i + sum(len(v) for v in points) for i in f) for f in q]
        points.append(p)
    return np.vstack(points), faces


def stands_out(points, worn: Worn, reach=5.0):
    """How far each of another piece's `points` stands OUTSIDE a garment, in cm: negative when the garment lies over it, nan when the
    garment is neither over nor under it (further than `reach`, or past its border: what lies under a hem's end is not under the
    hem). Also the garment's face nearest to each."""
    faces = np.asarray(worn.faces)
    sides = np.sort(np.stack([faces, np.roll(faces, -1, 1)], 2).reshape(-1, 2), 1)
    once = {tuple(side) for side, count in zip(*np.unique(sides, axis=0, return_counts=True), strict=True) if count == 1}
    out, found = np.full(len(points), np.nan), np.full(len(points), -1)
    for i, p in enumerate(points):
        at, _, face, far = worn.tree.find_nearest(Vector(p), reach)
        if at is None:
            continue
        corners = faces[face]
        ends = [(a, b) for a, b in zip(corners, np.roll(corners, -1), strict=True) if (min(a, b), max(a, b)) in once]
        at = np.array(at)
        if any(np.linalg.norm(np.cross(worn.p[b] - worn.p[a], at - worn.p[a])) < 0.02 * np.linalg.norm(worn.p[b] - worn.p[a]) for a, b in ends):
            continue                                # the nearest of the garment is its border: the point lies past it
        out[i], found[i] = np.sign((p - at) @ worn.n[corners].sum(0)) * far, face
    return out, found


def mantle_push(want, front, low_rows, fade=None, ends=None):
    """How far each point of the hood's net moves outward so that a chest piece of another set does not come through the mantle. `want`
    is how far each point would have to move by what lies under it alone (rows by columns, 0 where nothing asks), `front` each point's
    angle from the front. The answer is `want` spread to its neighbours and evened, so that the folds keep their shape; it is NOTHING
    in front of the first angle of `fade` and whole from the second on back, and it ends between the two rows `ends`, counted from
    the neck's ring."""
    fade, ends = HOOD_CLEAR_FADE if fade is None else fade, HOOD_CLEAR_ROWS if ends is None else ends
    rows, cols = want.shape
    spread = want.copy()
    for _ in range(2):                              # the largest of the neighbours: a point between two that must move moves with them
        wide = np.pad(spread, 1, mode="edge")
        spread = np.max([wide[1 + a:1 + a + rows, 1 + b:1 + b + cols] for a in (-1, 0, 1) for b in (-1, 0, 1)], axis=0)
    for _ in range(3):
        wide = np.pad(spread, 1, mode="edge")
        spread = np.maximum(want, np.mean([wide[1 + a:1 + a + rows, 1 + b:1 + b + cols] for a in (-1, 0, 1) for b in (-1, 0, 1)], axis=0))
    up = np.arange(rows)[:, None]
    return spread * pc.smooth(front, *fade) * (1 - pc.smooth(up, low_rows + ends[0], low_rows + ends[1]))


def another_chest(folder, sex, which):
    """The chest piece of another set as its file for the engine has it (`SKM_<Look>_Chest_<Sex>.fbx` in `folder`), on the body `which`:
    its points in cm and its faces. The hood must lie over the bulkiest chest a player can wear with it, and that is the iron set's."""
    import bpy

    file = next(pathlib.Path(folder).glob(f"SKM_*_Chest_{sex}.fbx"))
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(file))
    thing = next(t for t in bpy.data.objects if t.type == "MESH")
    keys = thing.data.shape_keys.key_blocks if thing.data.shape_keys else {}
    shape = keys[which].data if which in keys else thing.data.vertices
    world = np.array(thing.matrix_world)
    points = np.array([v.co for v in shape]) @ world[:3, :3].T + world[:3, 3]
    return (points * 0.01 if np.abs(points).max() > 1000 else points), [tuple(f.vertices) for f in thing.data.polygons]


def hood(parts: Parts, body, under=(), most=None, chest_of_another=None):
    """A HOOD OF STIFF HIDE THAT KEEPS ITS OWN SHAPE; nothing of it falls. (The close one drawn round skull and neck was a knitted cap, the
    owner, 2026-12-31: "I still hate that hood thing"; the first of hide had no neck and read as a helmet from side and back.)
    From the front it has THREE WIDTHS: widest at the ears, DRAWN IN AT THE NECK, and out again below as a short MANTLE that lies on the
    shoulders and ends before the shoulder plates (`most`: where they begin), in two soft points on the chest. It is open in front from
    the brim down; nothing closes under the chin. From the side its back is an S: out behind the crown, in at the nape, out over the
    upper back; its front edge goes back from the brim's point to the corner of the jaw and forward again onto the chest.
    THE CROWN HAS SLACK: the tip sits high and behind, the ridge dips between tip and brim, creases run from the tip towards the cheeks.
    Where it is drawn in it lies in a few broad folds, uneven, left and right not alike. ONE raised seam from the brim's point over the
    crown to the nape, sewn by hand with a thong; a band of a second hide along the front edge; a row of thong stitches along the
    mantle's edge. Its columns run from one front edge round the back to the other, its rows from the lower edge up to the tip; both
    bodies have the same rows and columns. `under` is what it is worn over (things with a `tree`): it stays outside them.
    `chest_of_another` is another set's chest piece (`another_chest`: points, faces): the mantle's back half stands `HOOD_CLEAR` off
    it, so that a collar's rim and a back plate's upper edges do not come through it; its front stays as it is."""
    b = body
    top = float(b.corners[:, 2].max())
    neck0 = next(z for z in np.arange(150.0, 166.0, 0.5) if np.abs(b.cut(z, b.trunk)[:, 0]).max() < 9.0)
    z_neck = neck0 + 2.5
    neck_half = float(np.abs(b.cut(z_neck, b.trunk)[:, 0]).max())
    over_ears = np.arange(top - 9.5, top - 5.0, 0.5)                       # the head's widest place, above the ears
    widest = float(over_ears[np.argmax([np.abs(b.cut(z, b.trunk)[:, 0]).max() for z in over_ears])])
    skull = pl.both_sides(b.cut(widest, b.trunk))
    yc = 0.5 * (skull[:, 1].min() + skull[:, 1].max())
    fine = np.linspace(0, 2 * np.pi, 361)
    levels = np.arange(z_neck + 4.0, top - 5.0, 0.5)                       # the head with its ears: the hood is widest there
    z_ears = float(levels[np.argmax([np.abs(b.cut(z, b.trunk)[:, 0]).max() for z in levels])])
    skull_far = np.maximum(radial(skull, np.array([0.0, yc]), fine), radial(pl.both_sides(b.cut(z_ears, b.trunk)), np.array([0.0, yc]), fine))
    for _ in range(12):                             # no ear is seen through it
        skull_far = 0.25 * np.roll(skull_far, 1) + 0.5 * skull_far + 0.25 * np.roll(skull_far, -1)
    skin = BVHTree.FromPolygons(b.corners.tolist(), b.faces.tolist())
    trees = [skin] + [thing.tree for thing in under]

    def before(x, z):                               # the foremost of what it is worn over, seen from the front
        hits = [tree.ray_cast(Vector((x, -60.0, z)), Vector((0, 1, 0)), 90.0)[0] for tree in trees]
        return min(hit[1] for hit in hits if hit is not None)

    def above(x, y):                                # its highest, seen from above
        hits = [tree.ray_cast(Vector((x, y, top + 20.0)), Vector((0, 0, -1)), 90.0)[0] for tree in trees]
        return max(hit[2] for hit in hits if hit is not None)

    def behind(z, tree=None):
        hits = [t.ray_cast(Vector((0.0, 60.0, z)), Vector((0, -1, 0)), 90.0)[0] for t in ([tree] if tree else trees)]
        return max(hit[1] for hit in hits if hit is not None)

    z_top = top + HOOD_OVER
    z_point = top - 9.0                             # just over the eyebrows: forehead and hairline are hidden, the eyes are seen
    z_row, z_brow = z_point + 1.5, z_point - 3.5    # the edge over the brow is an arch, with the point hanging in its middle
    y_brow = before(0.0, z_point)
    y_point, y_tip = y_brow - HOOD_BRIM, yc + HOOD_TIP_BACK

    def lean(z):                                    # the crown leans back to its tip
        return HOOD_TIP_BACK * np.clip((z - widest) / (z_top - widest), 0, 1) ** 1.6

    # AT THE NECK: a ring beside and behind the neck, open in front.
    side_far = neck_half + HOOD_NECK[0]
    nape_far = behind(z_neck, skin) - yc + HOOD_NECK[1]
    open_neck = 0.62

    def neck_far(turn):
        back = np.clip(-np.cos(turn), 0, 1)         # 0 at the sides and before them, 1 behind
        return side_far * nape_far / np.sqrt((nape_far * np.sqrt(1 - back ** 2)) ** 2 + (side_far * back) ** 2)

    # THE FRONT EDGE: from the brim's point in an arch to the brow's side, back to the corner of the jaw, and to the ring's end beside the throat.
    brow = np.array([6.8, y_brow - 3.2, z_brow])
    ring = np.array([side_far * np.sin(open_neck), yc - side_far * np.cos(open_neck), z_neck])
    jaw = np.array([7.6, y_brow + 0.3, z_neck + 0.38 * (z_brow - z_neck)])
    three = np.array([ring, jaw, brow])

    def edge(z):                                    # (half the opening in radians round from the front, how far the edge stands from the middle line)
        if z >= z_row:                              # the ridge from the brim's point up to the tip: a line that sags
            t = (z - z_row) / (z_top - z_row)
            return 0.0, max(yc + lean(z) - (y_point + (y_tip - y_point) * t + 3.4 * np.sin(np.pi * t)), 0.03)
        if z > z_brow:
            x = brow[0] * np.sqrt(max(1 - ((z - z_brow) / (z_row - z_brow)) ** 2, 0.0))
            y = y_point + (brow[1] - y_point) * (x / brow[0]) ** 1.1
        else:                                       # one curve through the three places
            w = [np.prod([(z - three[k, 2]) / (three[i, 2] - three[k, 2]) for k in range(3) if k != i]) for i in range(3)]
            x, y = float(np.dot(w, three[:, 0])), float(np.dot(w, three[:, 1]))
        return float(np.arctan2(x, yc + lean(z) - y)), float(np.hypot(x, yc + lean(z) - y))

    cols, low_rows, brow_rows, crown_rows = 145, 22, 26, 34
    u = np.arange(cols) / (cols - 1)
    dents = [pc.waves(73 + k, cols, (2, 3, 5)) for k in range(2)]
    heights = np.r_[np.linspace(z_neck, z_row, brow_rows, endpoint=False), z_row + (z_top - z_row) * np.linspace(0, 0.985, crown_rows)]
    upper = np.zeros((len(heights), cols, 3))
    for j, z in enumerate(heights):
        open_, edge_far = edge(z)
        turn = open_ + (2 * np.pi - 2 * open_) * u
        front = np.abs((turn + np.pi) % (2 * np.pi) - np.pi)
        wide = np.interp(turn, fine, skull_far) + HOOD_BESIDE + (HOOD_BEHIND - HOOD_BESIDE) * pc.smooth(front, 2.0, np.pi)
        arch = 1 - (1 - np.clip((z_top - z) / (z_top - widest), 0, 1)) ** 2.2          # pointed: the two panels meet in an edge at the top
        drawn = 0.5 * (1 + np.cos(np.pi * np.clip((z - z_neck) / (z_ears - 1.0 - z_neck), 0, 1)))      # 1 at the neck, 0 from the ears up
        far = wide * arch * (1 - drawn) + neck_far(turn) * drawn
        far = far + (hood_folds(turn, z - z_neck) - HOOD_VALLEY * pc.smooth(front, 0.7, 1.0)) * np.exp(-((z - z_neck) / 5.0) ** 2)
        down = float(np.clip((z_top - z) / (z_top - z_brow), 0, 1))                   # the slack crown's creases
        for side, creases in enumerate(HOOD_CREASES):
            for at, forward in creases:
                centre = at - forward * down
                groove = np.exp(-((turn - (centre if side == 0 else 2 * np.pi - centre)) / 0.11) ** 2)
                far = far - 0.5 * groove * pc.smooth(down, 0.1, 0.35) * (1 - pc.smooth(down, 0.75, 1.0))
        far = far * (1 + 0.02 * dents[0] * np.sin(0.25 * (z - z_neck) + 0.4) + 0.014 * dents[1])    # hide is not turned on a lathe
        more = [(edge_far - far[c0]) * np.exp(-((turn - turn[c0]) / 0.6) ** 2) for c0 in (0, cols - 1)]
        far = far + more[0] + more[1]               # the shell runs out into the front edge
        z = z - 1.4 * np.exp(-(front / 0.3) ** 2) * np.exp(-((z - z_row) / 1.6) ** 2)   # the brim's point hangs a little
        upper[j] = np.column_stack([far * np.sin(turn), yc + lean(heights[j]) - far * np.cos(turn), z])
    # THE MANTLE'S LOWER EDGE: two soft points on the chest, on the shoulders' slope at the sides, a little lower behind.
    z_chest = float(b.at["clavicle_l"][2]) - 3.0
    chest = np.array([4.5, before(4.5, z_chest) - 0.8, z_chest])
    open_low = float(np.arctan2(chest[0], yc - chest[1]))
    turn_low = open_low + (2 * np.pi - 2 * open_low) * u
    front_low = np.abs((turn_low + np.pi) % (2 * np.pi) - np.pi)
    out_far = side_far + HOOD_MANTLE if most is None else min(side_far + HOOD_MANTLE, most - 0.6)
    z_side = above(out_far, yc) + 0.5
    z_back = z_side - 4.0
    low = np.interp(front_low, [open_low, 0.85, 1.5, 2.3, np.pi], [z_chest, z_chest + 0.55 * (z_side - z_chest), z_side, z_side - 1.0, z_back])
    low_far = np.interp(front_low, [open_low, np.pi / 2, np.pi], [np.hypot(chest[0], yc - chest[1]), out_far, behind(z_back) - yc + 0.7])
    for _ in range(8):
        low[1:-1], low_far[1:-1] = 0.25 * low[:-2] + 0.5 * low[1:-1] + 0.25 * low[2:], 0.25 * low_far[:-2] + 0.5 * low_far[1:-1] + 0.25 * low_far[2:]
    edge_low = np.column_stack([low_far * np.sin(turn_low), yc - low_far * np.cos(turn_low), low])
    steep = 1.3 + 0.7 * pc.smooth(front_low, 0.5, 1.2)          # in front it hangs from the neck to the chest; at the sides and behind it lies down at once
    mantle = np.zeros((low_rows, cols, 3))
    for j in range(low_rows):
        m = 1 - j / low_rows
        mantle[j, :, :2] = upper[0, :, :2] + (edge_low[:, :2] - upper[0, :, :2]) * m ** 0.9
        mantle[j, :, 2] = z_neck - (z_neck - low) * (1 - (1 - m) ** steep)
    net = np.concatenate([mantle, upper])
    rows = len(net)
    points = net.reshape(-1, 3)
    for tree, least in [(skin, np.where(points[:, 2] > z_neck + 5.0, 1.6, 0.6))] + [(tree, 0.6) for tree in trees[1:]]:
        points = pc.pushed(points, tree, least)
    moved = points.reshape(net.shape) - net         # it stays outside what it lies on, and neither an ear nor a wrinkle shows through it:
    for _ in range(5):                              # what moved one point out moves its neighbours with it
        moved[1:-1, 1:-1] = 0.2 * (moved[1:-1, 1:-1] + moved[:-2, 1:-1] + moved[2:, 1:-1] + moved[1:-1, :-2] + moved[1:-1, 2:])
        moved[0, 1:-1] = 0.25 * moved[0, :-2] + 0.5 * moved[0, 1:-1] + 0.25 * moved[0, 2:]
    net = net + moved
    for _ in range(3):                              # no edge where the mantle leaves the neck
        near = slice(low_rows - 3, low_rows + 4)
        net[near] = 0.25 * net[low_rows - 4:low_rows + 3] + 0.5 * net[near] + 0.25 * net[low_rows - 2:low_rows + 5]
    points = net.reshape(-1, 3)
    numbers = np.arange(rows * cols).reshape(rows, cols)
    points = np.vstack([points, [[0.0, y_tip, z_top]]])
    axis = np.array([0.0, yc, 0.0]) + UP * np.clip(points[:, 2:3], z_neck - 14.0, widest)
    plain = quads_of(numbers)
    worn = Worn(points, turned_out(points, unit(points - axis + UP * (points[:, 2:3] < z_neck) * 6.0), plain))
    relief = np.zeros(len(points))                  # the folds go on down the mantle and open out there
    for j in range(low_rows):
        m = 1 - j / low_rows
        p = worn.p[numbers[j]]
        turn = np.arctan2(p[:, 0], yc - p[:, 1]) % (2 * np.pi)
        front = np.abs((turn + np.pi) % (2 * np.pi) - np.pi)
        relief[numbers[j]] = (hood_folds(turn, -9.0 * m) - HOOD_VALLEY * pc.smooth(front, 0.7, 1.0)) * (1 - 0.6 * m)
    closed = np.arange(rows) >= low_rows + brow_rows      # the rows over the brim's point: the two front edges are one line there
    for j in range(low_rows, rows):                 # THE SEAM, raised: from the brim's point over the crown to the nape
        lines = [0.5 * (cols - 1)] + ([0.0, cols - 1.0] if closed[j] else [])
        d = np.min([np.abs(np.arange(cols) - line) for line in lines], axis=0)
        relief[numbers[j]] = 0.24 * np.exp(-(d / 1.1) ** 2)
    worn.p += worn.n * relief[:, None]
    worn.fresh()
    cleared = np.zeros(2)                           # how far the other chest's points stood outside the mantle where it is moved, and still do
    if chest_of_another is not None:
        iron = BVHTree.FromPolygons(chest_of_another[0].tolist(), chest_of_another[1])
        near = chest_of_another[0][chest_of_another[0][:, 2] > worn.p[numbers[0]][:, 2].min() - 6.0]
        turn = np.arctan2(worn.p[numbers, 0], yc - worn.p[numbers, 1]) % (2 * np.pi)
        front = np.abs((turn + np.pi) % (2 * np.pi) - np.pi)
        reached = mantle_push(np.ones(numbers.shape), front, low_rows, ends=HOOD_CLEAR_RING) > 0.3
        quads = np.asarray(worn.faces)

        def by_its_points():                        # what the other chest's own points ask of the net's points: a rim's edge lies between two lines of sight
            out, faces = stands_out(near, worn)
            asks = np.flatnonzero(out > -HOOD_CLEAR)
            want = np.zeros(len(worn.p))
            for corner in range(4):
                np.maximum.at(want, quads[faces[asks], corner], out[asks] + HOOD_CLEAR)
            want = want[numbers]
            return want, max(float(want[reached].max(initial=0.0)) - HOOD_CLEAR, 0.0)

        cleared[0] = by_its_points()[1]
        start, way, moved = worn.p[numbers].copy(), worn.n[numbers].copy(), np.zeros(numbers.shape)      # each point moves along one line
        for _ in range(8):                          # outward as the mantle lies, not as the wall of one fold looks
            wide = np.pad(way, ((1, 1), (1, 1), (0, 0)), mode="edge")
            way = np.mean([wide[1 + a:1 + a + rows, 1 + b:1 + b + cols] for a in (-1, 0, 1) for b in (-1, 0, 1)], axis=0)
        way[:, :, 2] = np.maximum(way[:, :, 2], 0.0)                  # never down: under the neck's ring the hood looks down, and the rim lies there
        beside = unit(np.dstack([start[:, :, 0], start[:, :, 1] - yc, np.zeros(numbers.shape)]))
        level = pc.smooth(np.arange(rows), low_rows - 9, low_rows - 3)[:, None, None]      # near the ring straight away from the neck: no roll round it
        way = unit(way * (1 - level) + beside * level)
        way[:, :, 0] *= pc.smooth(np.arange(rows), 6, 14)[:, None]    # on the shoulders up and back, not sideways: the mantle ends before the plates
        way = unit(way)
        way[:HOOD_HEM] = way[HOOD_HEM]              # the hem's rows lie a millimetre apart: they move as one, or the hem curls
        for ends in (HOOD_CLEAR_ROWS, HOOD_CLEAR_RING):     # the mantle first; then what the ring itself still lets through
            share = mantle_push(np.ones(numbers.shape), front, low_rows, ends=ends)
            for _ in range(8):
                want = by_its_points()[0]
                for r, c in zip(*np.nonzero(share > 0.0), strict=True):
                    at = Vector(start[r, c] + way[r, c] * (moved[r, c] + HOOD_CLEAR_SEEN))
                    met = iron.ray_cast(at, Vector(-way[r, c]), HOOD_CLEAR_SEEN + HOOD_CLEAR)
                    if met[0] is not None:
                        want[r, c] = max(want[r, c], HOOD_CLEAR_SEEN + HOOD_CLEAR - met[3])
                if want[share > 0.3].max(initial=0.0) < 0.03:
                    break
                moved = np.minimum(moved + mantle_push(want, front, low_rows, ends=ends), HOOD_CLEAR_SEEN)      # no further than it was looked for
                moved[:HOOD_HEM] = moved[HOOD_HEM]
                worn.p[numbers] = start + way * moved[:, :, None]
                worn.fresh()
        cleared[1] = by_its_points()[1]
    cap = [(numbers[-1, c], len(points) - 1, numbers[-1, c + 1]) for c in range(cols - 1)]
    middle = cap[cols // 4]
    if np.cross(worn.p[middle[1]] - worn.p[middle[0]], worn.p[middle[2]] - worn.p[middle[0]]) @ worn.n[middle[0]] < 0:
        cap = [t[::-1] for t in cap]
    parts.add("HEAD", "leather", worn.p, [tuple(q) for q in worn.faces] + cap)
    mid = (cols - 1) // 2                           # sewn by hand with a thong: up the back, over the tip, down the brim's ridge to its point
    back_line = numbers[low_rows:, mid]
    ridge = numbers[closed][::-1]
    seam = np.vstack([worn.p[back_line], worn.p[ridge[:, 0]]])
    seam_out = np.vstack([worn.n[back_line], unit(worn.n[ridge[:, 0]] + worn.n[ridge[:, -1]])])
    parts.add("HEAD", "lace", *thong_stitches(seam, seam_out, 58, across=True))
    band = 9                                        # A BAND OF A SECOND HIDE along the front edge, 3 to 4 cm broad, sewn on
    last = low_rows + brow_rows - 1
    strip = [q for q in plain if all(i // cols <= last for i in q) and (all(i % cols <= band for i in q) or all(i % cols >= cols - 1 - band for i in q))]
    parts.layer("HEAD", "strap", worn, turned_out(worn.p, worn.n, strip), 0.16, 0.3)
    rim = [q for q in plain if all(i // cols <= 2 and band <= i % cols <= cols - 1 - band for i in q)]
    parts.layer("HEAD", "leather", worn, turned_out(worn.p, worn.n, rim), 0.18, 0.35)   # the mantle's edge, turned
    for column, count in ((band - 2, 22), (cols - 1 - band + 2, 22)):
        line = numbers[1:last + 1, column]
        parts.add("HEAD", "lace", *thong_stitches(worn.p[line], worn.n[line], count, lift=0.16))
    line = numbers[3, band + 1:cols - 1 - band]
    parts.add("HEAD", "lace", *thong_stitches(worn.p[line], worn.n[line], 46, lift=0.0))
    parts.notes["head"] = np.array([top, y_brow, float(skull[:, 1].max()), yc, widest, z_point, float(np.abs(skull[:, 0]).max()), neck0])
    parts.notes["hood_cleared"] = cleared
    return worn


def lay(bodies, work, name, tag="", over=None):
    bodies, work = pathlib.Path(bodies), pathlib.Path(work)
    sex, which = name.split("_", 1)
    body = pb.Body(bodies, sex, which)
    told = dict(np.load(work / f"leather_{name}{tag}.npz"))
    f = int(told["fine"])
    parts = Parts()
    fj = int(told.get("jacket_fine", f))            # the jacket may have fallen on a finer net than the trousers
    jacket = chest(parts, body, told, fj)
    shoulders(parts, told, jacket, fj)
    trousers = pants(parts, body, told, f)
    belts(parts, body, both(jacket, trousers), (jacket,))
    jacket.fresh()
    strap_and_pouches(parts, body, jacket)
    boots(parts, body, told, trousers, f)
    hands(parts, body, f)
    jacket.fresh()
    plates = [p for slot, kind, p, _ in parts.items if slot == "SHOULDERS" and kind == "strap"]
    hood(parts, body, under=(jacket,), most=min(float(np.abs(p[:, 0]).min()) for p in plates),      # over the collar and the jacket's shoulders
         chest_of_another=another_chest(over, sex, which) if over else None)
    parts.settle()
    out = {"count": len(parts.items), "jacket": jacket.p, "jacket_faces": told["jacket_done_faces"], "trousers": trousers.p, "trousers_faces": told["trousers_faces"],
           "jacket_panel": told["jacket_panel"]}
    for i, (slot, kind, p, q) in enumerate(parts.items):
        out |= {f"slot_{i}": slot, f"kind_{i}": kind, f"points_{i}": p, f"faces_{i}": q}
    out |= {f"note_{k}": v for k, v in parts.notes.items()} | {"thin": np.array(parts.thin, int)}
    np.savez_compressed(work / f"laid_{name}{tag}.npz", **out)
    by_slot = {slot: sum(int((q[:, 3] >= 0).sum()) * 2 + int((q[:, 3] < 0).sum()) for s, _, _, q in parts.items if s == slot) for slot in SLOTS}
    print(f"## {name}: {len(parts.items)} parts laid; triangles of the laid parts by slot {by_slot}", flush=True)


if __name__ == "__main__":
    words = sys.argv[sys.argv.index("--") + 1:]
    options = dict(w.split("=", 1) for w in words if "=" in w)
    plain = [w for w in words if "=" not in w]
    for name in plain[2:]:
        lay(plain[0], plain[1], name, options.get("tag", ""), options.get("over"))
