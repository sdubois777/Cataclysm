"""The clothes a character wears where it wears no gear: a sleeveless linen shirt with a cord, wool trousers, wrapped shins.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_clothes.py --
    B drape <work folder> [<Sex>_<which> ...] [fine=2]      all ten bodies when none is named

HOW: each garment is CUT from the measures of the body it is for (`Cut`: rings and rows with constant counts, so its points and their
order are the same on all bodies), then DRAPED by Blender's cloth simulation: gathered at the cord and at the shins, hanging from the
shoulders. Every body has a cut of its own size, bunched at the same places, and falls from standing loosely round it, so its folds are its
own and still mix. (Tried and left, 2026-12-31: the ends begun from the middle's drape carried along with the skin. The trousers then
kept to the skin behind like paint, and one shirt's hem was caught in the trousers.) The net that falls is `fine` times finer than the game's: the game's net is every
`fine`-th row and column of it, and what lies between goes into the normal picture. The wraps are laid, not draped (`wraps`).

Nothing here is a point of the body's skin pushed outward. Lengths are centimetres, front -Y, left +X. What is written lies in the
work folder outside git (`clothes_<Sex>_<which>.npz`).
"""

from __future__ import annotations

import pathlib
import sys
import time

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_clothes_body as pb  # noqa: E402

try:
    import bpy
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree

    import player_clothes_laid as laid
except ImportError:
    bpy = None

# ------------------------------------------------------------------ the game's nets: counts that never depend on a body
ROUND, UNDER, OVER = 72, 24, 14         # shirt: columns round, rows from hem to armhole, rows from armhole to shoulder
QUARTER, GAP, NECK = ROUND // 4, 2, 7   # columns of a quarter, of half the armhole's floor, of half the neck
WAIST_ROW = {"Man": 9, "Woman": 12}     # the shirt's row under the cord
SIDE_SLIT = {"Man": 0, "Woman": 3}      # rows of the slit in the skirt at each side
HIPS, RISE, BRIDGE, LEG = 64, 9, 8, 26  # trousers: columns round the hips, rows to the crotch, columns between the legs, rows of a leg
CORD_AT = {"Man": 107.5, "Woman": None}  # hers lies at the narrowest place of each body's own trunk (`Measure`)
HEM_AT = {"Man": 87.0, "Woman": 92.0}
TROUSERS_AT = {"Man": 108.3, "Woman": 109.5}     # where the trousers are tied; hers end under her waist, so that nothing thickens it
SHIN_AT, SHIN_END = 42.6, 39.5          # where the trousers go into the wraps, and where they end
SLIT = 12                               # rows of the slit at the neck, down to the breastbone


def smooth(x, low=0.0, high=1.0):
    t = np.clip((np.asarray(x, float) - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def oval(a, b, power=2.35, count=720):
    """A quarter-symmetric outline, from the front's middle over the left side: points, and the way run to each."""
    t = np.linspace(0, 2 * np.pi, count + 1)
    s, c = np.sin(t), np.cos(t)
    p = np.stack([a * np.sign(s) * np.abs(s) ** (2 / power), -b * np.sign(c) * np.abs(c) ** (2 / power)], 1)
    return p, np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])


def along(line, way, at):
    """Points of a polyline at the ways `at` (shares of its length)."""
    at = np.asarray(at) * way[-1]
    return np.stack([np.interp(at, way, line[:, k]) for k in range(line.shape[1])], -1)


def outline_from_front(points):
    """A tape's outline round `points`, opened at the front's middle, going over the left side; with the way run."""
    h = pb.hull(points)
    h = np.vstack([h, h[:1]])
    fine = np.vstack([np.linspace(h[i], h[i + 1], 12, endpoint=False) for i in range(len(h) - 1)])
    mid = 0.5 * (fine.min(0) + fine.max(0))
    turn = np.arctan2(fine[:, 0], -(fine[:, 1] - mid[1])) % (2 * np.pi)
    order = np.argsort(turn)
    fine = fine[order]
    first = np.array([[0.0, np.interp(0, [fine[-1, 0], fine[0, 0]], [fine[-1, 1], fine[0, 1]])]])
    fine = np.vstack([first, fine, first])
    return fine, np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(fine, axis=0), axis=1))])


def waves(seed, count, orders, closed=True):
    """A quiet random line over `count` places, between about -1 and 1."""
    r = np.random.default_rng(seed)
    t = np.arange(count) / count * (2 * np.pi if closed else np.pi)
    line = sum(r.normal() / k ** 0.5 * np.sin(k * t + r.uniform(0, 7)) for k in orders)
    return line / max(np.abs(line).max(), 1e-9)


class Measure:
    """What a tailor measures on one body."""

    def __init__(self, body: pb.Body):
        self.b = b = body
        t = b.trunk
        zs = np.arange(60.0, 150.0, 1.0)
        self.zs = zs
        box = []
        for z in zs:
            c = b.cut(z, t)
            c = c if len(c) > 4 else np.array([[0, 0], [1, 1.0]])
            box.append([np.abs(c[:, 0]).max(), c[:, 1].min(), c[:, 1].max()])
        self.box = np.array(box)
        a, e = b.edges()
        across = (b.arm[a] >= 0.5) != (b.arm[e] >= 0.5)
        left = b.corners[a, 0] > 0
        self.armpit = float(b.corners[a[across & left], 2].min())
        near = (np.abs(b.corners[:, 0]) < 1.0) & (b.corners[:, 2] > 60)
        self.crotch = float(np.clip(b.corners[near, 2].min(), 77.0, 85.0))
        waist = (zs >= 109) & (zs <= 122)
        even = np.convolve(self.box[:, 0], np.ones(3) / 3, "same")
        self.cord = CORD_AT[b.sex] or float(zs[waist][even[waist].argmin()])
        self.tree = BVHTree.FromPolygons(b.corners.tolist(), b.faces.tolist()) if bpy else None

    def at(self, z):
        return np.array([np.interp(z, self.zs, self.box[:, k]) for k in range(3)])

    def ray(self, place, way):
        hit = self.tree.ray_cast(Vector(place), Vector(way).normalized())
        return np.array(hit[0]) if hit[0] is not None else np.array(place, float)


def pushed(p, tree, least, far=6.0):
    """Points moved out of a skin until they lie `least` before it."""
    p = np.array(p, float)
    least = np.broadcast_to(least, len(p))
    for i, q in enumerate(p):
        at, n, _, d = tree.find_nearest(Vector(q), far)
        if at is None:
            continue
        side = (Vector(q) - at).dot(n)
        if side < least[i]:
            p[i] = np.array(at + n * least[i])
    return p


# ------------------------------------------------------------------ the cuts


class Net:
    """Points with a number for each place (row, column), and faces turned outward."""

    def __init__(self):
        self.points, self.faces, self.uv = [], [], {}

    def add(self, p):
        self.points.append(np.asarray(p, float))
        return len(self.points) - 1

    def done(self):
        self.points = np.array(self.points)
        self.faces = np.array(self.faces, int)
        return self


def shirt_cut(m: Measure, f: int):
    """The shirt as it is sewn, standing loosely round the body: `Net`, the row numbers and which points the cord holds."""
    b, sex = m.b, m.b.sex
    woman = sex == "Woman"
    n, g, k = QUARTER * f, GAP * f, NECK * f
    under_z, waist_z = m.armpit - (4.0 if not woman else 2.6), m.cord
    loose = 3.0 if not woman else 1.0                                  # how much longer than the way it is from armhole to cord: it blouses over
    ease = 2.2
    whole = m.box[(m.zs > HEM_AT[sex]) & (m.zs < under_z + 1)]
    wide = np.array([whole[:, 0].max(), whole[:, 1].min(), whole[:, 2].max()])
    net = Net()
    ring = np.zeros((UNDER * f + 1, ROUND * f), int)
    rows = np.zeros(UNDER * f + 1)
    w = WAIST_ROW[sex] * f
    rows[: w + 1] = np.linspace(HEM_AT[sex], waist_z - loose, w + 1)
    rows[w:] = np.linspace(waist_z - loose, under_z, UNDER * f + 1 - w)
    for j, z in enumerate(rows):
        own = m.at(z)
        share = 0.5                                 # 1: straight as a barrel, 0: cut to the body's own line
        a, y0, y1 = own * (1 - share) + wide * share + np.array([ease, -ease, ease])
        if woman and j >= w:                        # taken in at the sides under the bust; in front it falls from the bust and lies off
            share = np.array([0.12, 0.45, 0.25])
            a, y0, y1 = own * (1 - share) + wide * share + np.array([1.0, -0.8, 1.0])
        if j < w:                                   # under the cord it is no wider than the hips ask: it falls, it does not stand off
            fall = smooth(j / w)
            a, y0, y1 = np.array([a, y0, y1]) * fall + (1 - fall) * (own + np.array([1, -0.8, 1]) * (3.2 if not woman else 2.8))
        line, way = oval(a, 0.5 * (y1 - y0))
        p = along(line, way, np.arange(ROUND * f) / (ROUND * f))
        uneven = 1.3 * waves(17, ROUND * f, (1, 2, 3, 5)) * (1 - smooth(j / w))
        # the armhole's floor hangs in a bow, so its corners do not stand out: `off` counts places from the side's middle
        off = np.minimum(np.abs(np.arange(ROUND * f) - n), np.abs(np.arange(ROUND * f) - 3 * n))
        floor = 1.7 * np.cos(np.pi / 2 * np.minimum(off / (1.6 * g), 1)) ** 2 * smooth(z, under_z - 7, under_z)
        for i in range(ROUND * f):
            ring[j, i] = net.add((p[i, 0], p[i, 1] + 0.5 * (y0 + y1), z + uneven[i] - floor[i]))
    # THE UPPER PART: front and back, each a patch between armhole ring, armholes, neck and shoulder seam.
    joint = b.at["upperarm_l"]
    tip = m.ray((joint[0] - (3.0 if not woman else 4.5), joint[1], 158), (0, 0, -1)) + (0, 0, 0.5)
    neck = min(np.abs(b.cut(z, b.trunk)[:, 0]).max() for z in np.arange(152.0, 160.0, 0.5))
    side_x = neck + (1.8 if not woman else 2.8)
    side = m.ray((side_x, b.at["neck_01"][1] - 0.5, 160), (0, 0, -1)) + (0, 0, 0.5)
    front_z = b.at["clavicle_l"][2] - (3.5 if not woman else 4.0)
    back_z = b.at["neck_01"][2] - 5.0
    front = m.ray((0, -60, front_z), (0, 1, 0)) + (0, -0.5, 0)
    back = m.ray((0, 60, back_z), (0, -1, 0)) + (0, 0.5, 0)
    print(f"## {sex} {b.which}: armpit {m.armpit:.1f}, neck {neck:.1f}, seam from {side.round(1)} to {tip.round(1)}, front {front.round(1)}, back {back.round(1)}, crotch {m.crotch:.1f}")
    seam = np.linspace(side, tip, n - g - k + 1)
    up = OVER * f
    tops = {}
    for which, middle in (("front", front), ("back", back)):
        t = np.linspace(0, np.pi / 2, k + 1)
        curve = np.stack([side[0] * np.sin(t) ** 0.9, middle[1] + (side[1] - middle[1]) * (1 - np.cos(t)) ** 1.0, middle[2] + (side[2] - middle[2]) * (1 - np.cos(t))], 1)
        top = np.vstack([curve, seam[1:]])
        low = net_points(net, ring[-1, : n - g + 1]) if which == "front" else net_points(net, ring[-1, [2 * n - i for i in range(n - g + 1)]])
        v = np.linspace(0, 1, up + 1)
        # the armhole's edge: up from its floor, a little inward, then out to the shoulder's tip
        edge = low[-1] + (tip - low[-1]) * v[:, None]
        edge[:, 0] -= (3.6 if not woman else 2.0) * np.sin(np.pi * v) ** 0.8
        edge[:, 1] += (-1.0 if which == "front" else 1.0) * 0.8 * np.sin(np.pi * v)
        centre = low[0] + (top[0] - low[0]) * v[:, None]
        u = np.linspace(0, 1, n - g + 1)
        patch = np.zeros((up + 1, n - g + 1, 3))
        for j in range(up + 1):
            across = (1 - v[j]) * low + v[j] * top
            straight = (1 - u)[:, None] * across[0] + u[:, None] * across[-1]
            sides = (1 - u)[:, None] * centre[j] + u[:, None] * edge[j]
            patch[j] = across + sides - straight
        way = -1.0 if which == "front" else 1.0
        for j in range(1, up):                      # first onto the breast or the back as it is seen from there, never onto the arm's side
            for i in range(n - g + 1):
                x, y, z = patch[j, i]
                hit = m.ray((x, 60 * way, z), (0, -way, 0))
                patch[j, i, 1] = way * max(y * way, hit[1] * way + 0.55) if abs(hit[1]) < 40 else y
        for turn in range(26 * f):                  # laid on the shoulder and drawn even: no place of the cut is crumpled
            even = patch.copy()
            even[1:-1, 1:-1] = 0.25 * (patch[:-2, 1:-1] + patch[2:, 1:-1] + patch[1:-1, :-2] + patch[1:-1, 2:])
            patch = even
            if turn % 4 == 3 or turn == 26 * f - 1:
                patch[1:] = pushed(patch[1:].reshape(-1, 3), m.tree, 0.55).reshape(patch[1:].shape)
            patch[-1] = top
        tops[which] = patch
    half = n - g
    grid = {}
    for which in ("front", "back"):
        cols = np.arange(-half, half + 1)
        own = np.zeros((up + 1, len(cols)), int)
        for c, i in enumerate(cols):
            own[0, c] = ring[-1, i % (ROUND * f)] if which == "front" else ring[-1, (2 * n - i) % (ROUND * f)]
            for j in range(1, up + 1):
                if j == up and abs(i) >= k and which == "back":
                    own[j, c] = grid["front"][up, c]      # the shoulder's seam is one line of points
                    continue
                x, y, z = tops[which][j, abs(i)]
                own[j, c] = net.add((x if i >= 0 else -x, y, z))
        grid[which] = own
    for j in range(UNDER * f):
        for i in range(ROUND * f):
            o = (i + 1) % (ROUND * f)
            net.faces.append((ring[j, i], ring[j, o], ring[j + 1, o], ring[j + 1, i]))
    for which in ("front", "back"):
        q = grid[which]
        for j in range(up):
            for c in range(q.shape[1] - 1):
                quad = (q[j, c], q[j, c + 1], q[j + 1, c + 1], q[j + 1, c])
                net.faces.append(quad if which == "front" else quad[::-1])
    net.done()
    held = ring[w - f // 2: w + f // 2 + 1]
    seam_row = grid["front"][up]
    pinned = np.concatenate([seam_row[half + k: half + k + 5 * f], seam_row[half - k - 5 * f + 1: half - k + 1]])
    return net, {"ring": ring, "front": grid["front"], "back": grid["back"], "held": held, "rows": rows, "seam": pinned}


def net_points(net, numbers):
    return np.array([net.points[i] for i in numbers])


def tied(m: Measure, points, rows, middle_z, room, seed, mask=None, bunch=0.45, tilt=0.0, pleat=0.0):
    """Where a cord holds rows of points: on the outline it is drawn round, bunched unevenly."""
    count = rows.shape[1]
    out = {}
    tight = 1 + bunch * waves(seed, count, (6, 7, 9, 11, 14))        # above 1 the cloth is drawn apart, under 1 it is bunched
    warp = np.concatenate([[0], np.cumsum(tight)[:-1]]) / tight.sum()
    warp = np.maximum.accumulate(warp - warp[0])
    for j, row in enumerate(rows):
        lift = (j - (len(rows) - 1) / 2) * 0.55
        line, way = outline_from_front(m.b.cut(middle_z + lift, mask))
        p = along(line, way, np.clip(warp, 0, 1))
        mid = 0.5 * (line.min(0) + line.max(0))
        out_way = p - mid
        out_way /= np.linalg.norm(out_way, axis=1, keepdims=True)
        fold = pleat * np.maximum(waves(seed + 1, count, (11, 14, 17, 19)), -0.3)
        if m.b.sex == "Woman":                      # at her sides the cord draws the cloth flat
            fold *= out_way[:, 1] ** 2
        p = p + out_way * (room + fold)[:, None]
        z = middle_z + lift - tilt * smooth(-(p[:, 1] - mid[1]) / 12.0, -1, 1)
        for i, at in zip(row, np.column_stack([p, z]), strict=True):
            out[int(i)] = at
    return out


def trousers_cut(m: Measure, f: int):
    b, sex = m.b, m.b.sex
    woman = sex == "Woman"
    top_z, crotch = TROUSERS_AT[sex] + 0.8, m.crotch - (4.6 if not woman else 1.6)
    net = Net()
    around, h = HIPS * f, HIPS * f // 2
    ring = np.zeros((RISE * f + 1, around), int)
    whole = m.box[(m.zs > crotch + 2) & (m.zs < top_z)].copy()
    wide = np.array([whole[:, 0].max(), whole[:, 1].min(), whole[:, 2].max()])
    for j, z in enumerate(np.linspace(top_z, crotch, RISE * f + 1)):
        own = m.at(max(z, crotch + 3))
        s = np.array([0.35, 0.35, 0.8])              # behind it falls straight from the seat's furthest place, it does not follow it in
        a, y0, y1 = own * (1 - s) + wide * s + np.array([1.2, -0.9, 1.8]) * (1 + smooth(j / (RISE * f)))
        line, way = oval(a, 0.5 * (y1 - y0), 2.2)
        p = along(line, way, np.arange(around) / around)
        for i in range(around):
            ring[j, i] = net.add((p[i, 0], p[i, 1] + 0.5 * (y0 + y1), z))
    k = BRIDGE * f
    ends = net.points[ring[-1, 0]], net.points[ring[-1, h]]
    bridge = [ring[-1, h]] + [net.add(ends[1] + (ends[0] - ends[1]) * t - np.array([0, 0, 1.2 * np.sin(np.pi * t)])) for t in np.arange(1, k) / k] + [ring[-1, 0]]
    for j in range(RISE * f):
        for i in range(around):
            o = (i + 1) % around
            net.faces.append((ring[j + 1, i], ring[j + 1, o], ring[j, o], ring[j, i]))
    legs = {}
    count = h + k
    bag = 6.5
    zs = np.concatenate([np.linspace(crotch, SHIN_AT - bag, (LEG - 2) * f + 1), np.linspace(SHIN_AT - bag, SHIN_END - bag, 2 * f + 1)[1:]])
    for side in (1, -1):
        first = [ring[-1, i] for i in range(h + 1)] if side > 0 else [ring[-1, (-i) % around] for i in range(h + 1)]
        first = np.array(first + bridge[1:-1])
        grid = np.zeros((len(zs), count), int)
        grid[0] = first
        d = net_points(net, first)
        d[:, 0] *= side
        run = np.linalg.norm(np.diff(np.vstack([d, d[:1]]), axis=0), axis=1)
        share_d = np.concatenate([[0], np.cumsum(run)[:-1]]) / run.sum()
        mask = b.trunk & (b.corners[:, 0] * side > 0)
        for j, z in enumerate(zs[1:], 1):
            body_z = max(z, SHIN_END) if z < 50 else z
            cut = b.cut(min(body_z, crotch - 1.0), mask)
            cut[:, 0] *= side
            lo, hi = cut.min(0), cut.max(0)
            ease = np.interp(z, [30, 40, 50, 65, 80], [2.0, 2.4, 2.6, 2.7, 1.6] if not woman else [1.4, 1.5, 0.7, 0.8, 0.8])
            hi[1] += max(0.0, wide[2] + 1.0 - hi[1]) * (0.75 if not woman else 0.4) * smooth(z, crotch - 28, crotch)
            mid, half = 0.5 * (lo + hi), 0.5 * (hi - lo) + ease
            mid[0] += 0.4
            line, way = oval(half[0], half[1], 2.1)
            line = line + mid
            line[:, 0] = np.maximum(line[:, 0], 0.35)
            way = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
            start = way[np.argmin(np.where(line[:, 0] < mid[0], np.abs(np.arctan2(line[:, 0] - mid[0], -(line[:, 1] - mid[1])) + 0.75), 9))] / way[-1]
            even = np.arange(count) / count
            blend = smooth(j / (9 * f))
            q = along(line, way, (start + share_d * (1 - blend) + even * blend) % 1.0)
            keep = 1 - smooth(j / (6 * f))
            straight = d[:, :2] * keep + q * (1 - keep)
            for i in range(count):
                grid[j, i] = net.add((side * straight[i, 0], straight[i, 1], z + keep * (d[i, 2] - crotch)))
        for j in range(len(zs) - 1):
            for i in range(count):
                o = (i + 1) % count
                quad = (grid[j + 1, i], grid[j + 1, o], grid[j, o], grid[j, i])
                net.faces.append(quad if side > 0 else quad[::-1])
        legs[side] = grid
    net.done()
    return net, {"ring": ring, "left": legs[1], "right": legs[-1], "zs": zs}


def tied_leg(m, grid, side, f, room):
    """The leg's last rows on the shin, bunched: where the wraps hold them."""
    b, out = m.b, {}
    mask = b.trunk & (b.corners[:, 0] * side > 0)
    rows = grid[(LEG - 2) * f:]
    count = rows.shape[1]
    warp = np.arange(count) / count + waves(3 + side, count, (4, 6, 7, 11)) * 0.45 / count * 6 / 6
    warp = np.clip(np.maximum.accumulate(warp - warp[0]), 0, 1)
    for j, row in enumerate(rows):
        z = SHIN_AT + (SHIN_END - SHIN_AT) * j / (len(rows) - 1)
        cut = b.cut(z, mask)
        cut[:, 0] *= side
        h = pb.hull(cut)
        mid = 0.5 * (h.min(0) + h.max(0))
        line, way = outline_from_front(cut - [mid[0], 0])
        start = 1 - 0.75 / (2 * np.pi)
        p = along(line, way, (start + warp) % 1.0)
        away = p - (0, mid[1])
        p = p + away / np.linalg.norm(away, axis=1, keepdims=True) * room + [mid[0], 0]
        for i, at in zip(row, p, strict=True):
            out[int(i)] = np.array([side * at[0], at[1], z])
    return out


# ------------------------------------------------------------------ the fall


def drape(name, start, faces, rest, held, colliders, frames, gather=26, **cloth):
    """Blender's cloth: `start` falls in the cut `rest`; the points `held` {number: place} are drawn to their places first."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = 1, frames
    for i, (c, fs, thick) in enumerate(colliders):
        mesh = bpy.data.meshes.new(f"under{i}")
        mesh.from_pydata((np.asarray(c) * 0.01).tolist(), [], np.asarray(fs).tolist())
        thing = bpy.data.objects.new(f"under{i}", mesh)
        scene.collection.objects.link(thing)
        thing.modifiers.new("hit", "COLLISION")
        thing.collision.thickness_outer = thick * 0.01
        thing.collision.thickness_inner = 0.02
        thing.collision.cloth_friction = 12
        thing.collision.damping = 0.6
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata((start * 0.01).tolist(), [], faces.tolist())
    thing = bpy.data.objects.new(name, mesh)
    scene.collection.objects.link(thing)
    thing.shape_key_add(name="Basis")
    to = thing.shape_key_add(name="to")
    goal = start.copy()
    for i, at in held.items():
        goal[i] = at
    to.data.foreach_set("co", (goal * 0.01).ravel())
    cut = thing.shape_key_add(name="cut")
    cut.value = 0.0                     # the cut only says how long each thread is; it moves nothing
    cut.data.foreach_set("co", (rest * 0.01).ravel())
    to.value = 0.0
    to.keyframe_insert("value", frame=1)
    to.value = 1.0
    to.keyframe_insert("value", frame=gather)
    group = thing.vertex_groups.new(name="held")
    group.add(list(held), 1.0, "REPLACE")
    mod = thing.modifiers.new("cloth", "CLOTH")
    s, hit = mod.settings, mod.collision_settings
    # with another `fine` the folds change: at 3 the same numbers gave cloth crumpled like bark (seen 2026-12-31)
    s.quality = cloth.get("quality", 7)
    s.mass = cloth.get("mass", 0.15)
    s.bending_model = "ANGULAR"
    s.tension_stiffness = s.compression_stiffness = cloth.get("stiff", 15)
    s.shear_stiffness = cloth.get("shear", 3)
    s.bending_stiffness = cloth.get("bend", 0.15)
    s.tension_damping = s.compression_damping = 8
    s.shear_damping, s.bending_damping = 5, 0.5
    s.air_damping = 2.5
    s.vertex_group_mass = "held"
    s.pin_stiffness = 5
    s.rest_shape_key = cut
    hit.collision_quality = 3
    hit.distance_min = cloth.get("gap", 0.003)
    hit.use_self_collision = True
    hit.self_distance_min = cloth.get("self", 0.0025)
    hit.self_friction = 5
    mod.point_cache.frame_start, mod.point_cache.frame_end = 1, frames
    began = time.time()
    for frame in range(1, frames + 1):
        scene.frame_set(frame)
    seen = thing.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
    p = np.zeros(len(start) * 3)
    seen.vertices.foreach_get("co", p)
    p = p.reshape(-1, 3) * 100.0
    print(f"## {name}: {len(p)} points, {frames} frames, {time.time() - began:.0f} s, moved {np.abs(p - start).max():.1f}, nan {np.isnan(p).sum()}", flush=True)
    return p


def under_skin(body):
    """The skin the cloth falls on: the arms stay, thighs that touch are kept a little apart so that cloth finds a way between."""
    c = body.corners.copy()
    leg = (c[:, 2] < 90) & body.trunk
    side = np.where(body.held(("thigh", "calf"), "_l") >= body.held(("thigh", "calf"), "_r"), 1, -1)
    x = c[:, 0] * side
    room = 1.1 * smooth(90 - c[:, 2], 0, 8)
    c[:, 0] = np.where(leg & (np.abs(c[:, 1]) < 40), side * np.maximum(x, room), c[:, 0])
    return c


def evened(p, faces, where, rounds):
    """Points drawn towards the middle of their neighbours, each as far as `where` says (0 to 1)."""
    e = np.unique(np.sort(np.vstack([faces[:, [k, (k + 1) % 4]] for k in range(4)]), 1), axis=0)
    many = np.bincount(e.ravel(), minlength=len(p))[:, None]
    for _ in range(rounds):
        more = np.zeros_like(p)
        np.add.at(more, e[:, 0], p[e[:, 1]])
        np.add.at(more, e[:, 1], p[e[:, 0]])
        p = p + 0.5 * where[:, None] * (more / many - p)
    return p


def near_edges(points, faces, first, far=4.0):
    """How far each point lies from the points `first`, along the net, up to `far`."""
    e = np.unique(np.sort(np.vstack([faces[:, [k, (k + 1) % 4]] for k in range(4)]), 1), axis=0)
    long = np.linalg.norm(points[e[:, 0]] - points[e[:, 1]], axis=1)
    d = np.full(len(points), 99.0)
    d[first] = 0
    for _ in range(60):
        old = d.copy()
        np.minimum.at(d, e[:, 0], old[e[:, 1]] + long)
        np.minimum.at(d, e[:, 1], old[e[:, 0]] + long)
        if np.allclose(np.minimum(d, far), np.minimum(old, far)):
            break
    return d


def slit(p, faces, front, f, wide):
    """The shirt cut open at the front's middle from the neck down: points, faces, the two edges from below upward."""
    half = front.shape[1] // 2
    low = front.shape[0] - 1 - SLIT * f
    p, faces = p.copy(), faces.copy()
    normals = pb.normals_of(p, faces)
    left = front[low + 1:, half]
    right = np.arange(len(p), len(p) + len(left))
    p = np.vstack([p, p[left]])
    normals = np.vstack([normals, normals[left]])
    to = {int(a): int(b) for a, b in zip(left, right, strict=True)}
    beside = set(front[low:, half - 1].tolist())
    for i, face in enumerate(faces):
        if any(int(k) in to for k in face) and any(int(k) in beside for k in face):
            faces[i] = [to.get(int(k), int(k)) for k in face]
    for r in range(low + 1, front.shape[0]):
        v = (r - low) / (front.shape[0] - 1 - low)
        open_by = wide * v ** 0.8
        for side in (1, -1):
            for d in range(0, 5 * f):
                i = front[r, half + side * d] if d or side > 0 else to[int(front[r, half])]
                fade = np.exp(-d / (1.8 * f))
                p[i, 0] += side * open_by * fade
                p[i] += normals[i] * 0.22 * v * np.exp(-d / (0.8 * f))
    return p, faces, front[low:, half], np.concatenate([[front[low, half]], right])


def side_slits(p, faces, ring, f, rows, wide=1.5):
    """The skirt cut open at both sides from the hem up: the back's edge gets points of its own (after all others)."""
    p, faces = p.copy(), faces.copy()
    n = ring.shape[1] // 4
    for col, step in ((n, 1), (3 * n, -1)):         # `step` leads from the slit to the back
        old = ring[: rows * f, col]
        new = np.arange(len(p), len(p) + len(old))
        p = np.vstack([p, p[old]])
        to = {int(a): int(b) for a, b in zip(old, new, strict=True)}
        behind = set(ring[: rows * f + 1, col + step].tolist())
        for i, face in enumerate(faces):
            if any(int(k) in to for k in face) and any(int(k) in behind for k in face):
                faces[i] = [to.get(int(k), int(k)) for k in face]
        for r in range(rows * f):
            part = wide * (1 - r / (rows * f)) ** 0.8
            for d in range(5 * f):
                fade = part * np.exp(-d / (2.0 * f))
                p[ring[r, col - step * d], 1] -= fade
                p[ring[r, col + step * d] if d else new[r], 1] += fade
    return p, faces


def lace(p, left, right, front, f, drawn):
    """A thin cord drawn through both edges of the slit, crossing four times, its ends hanging."""
    half = front.shape[1] // 2
    low = front.shape[0] - len(left)
    normals = p[front[low:, half + f]] - p[front[low:, half + f]]
    tree = None
    rows = np.linspace(0.12, 0.93, 5) * (len(left) - 1)
    holes = {}
    for side in (1, -1):
        holes[side] = [p[front[low + int(round(r)), half + side * int(1.6 * f)]] + (0, -0.28, 0) for r in rows]
    del normals, tree
    parts = []
    radius, sides = 0.19, 4 if f == 1 else 8
    for way in (1, -1):
        line = []
        for k in range(5):
            line.append(holes[way * (1 if k % 2 else -1)][k])
            if k < 4:
                here, there = holes[way * (1 if k % 2 else -1)][k], holes[way * (-1 if k % 2 else 1)][k + 1]
                line.append(0.5 * (here + there) + (0, -0.25 - 0.12 * way, 0))
        last = line[-1]
        out = np.sign(last[0])
        line += [last + (out * 0.5, -0.5, -0.6), last + (out * 0.9, -0.5, -3.0), last + (out * 0.6, -0.5, -6.0), last + (out * (1.1 if way > 0 else 0.7), -0.5, -8.5 if way > 0 else -10.5)]
        parts.append((laid.eased_line(line, 20 * f + 1), radius, sides))
    return parts


def finished(body, told, f):
    """The draped shirt cut open at the neck, its edges turned and stitched; cord and lace on it; nothing inside the skin."""
    m = Measure(body)
    front = told["shirt_front"]
    p, faces, left, right = slit(told["shirt"], told["shirt_faces"], front, f, 1.25 if body.sex == "Man" else 0.35)
    if SIDE_SLIT[body.sex]:
        p, faces = side_slits(p, faces, told["shirt_ring"], f, SIDE_SLIT[body.sex])
    p = pushed(p, m.tree, 0.22)
    back = told["shirt_back"]
    neck = np.concatenate([front[-1], back[-1]])
    neck = neck[np.abs(p[neck, 0]) <= np.abs(p[front[-1, front.shape[1] // 2 + NECK * f], 0]) + 0.01]
    holes = np.concatenate([front[:, 0], front[:, -1], back[:, 0], back[:, -1], told["shirt_ring"][-1, QUARTER * f - GAP * f: QUARTER * f + GAP * f + 1], told["shirt_ring"][-1, 3 * QUARTER * f - GAP * f: 3 * QUARTER * f + GAP * f + 1]])
    d = np.minimum(near_edges(p, faces, np.concatenate([neck, left, right])), near_edges(p, faces, holes))
    p += pb.normals_of(p, faces) * (0.10 * (1 - smooth(d, 1.05, 1.35)))[:, None]
    tree = BVHTree.FromPolygons(p.tolist(), faces.tolist())
    parts = []
    for line, radius, sides in lace(p, left, right, front, f, body.sex == "Woman"):
        n = len(line)
        line[int(n * 0.55):] = laid.fallen(line[int(n * 0.55):], tree, radius * 1.2)
        parts.append(laid.rope(line, radius, sides, 2.5, deep=0.1 if f > 1 else 0))
    rope, rope_faces = laid.cord(p[told["shirt_held"]], tree, f, 1.0 if body.sex == "Man" else 0.8)
    parts.append((rope, rope_faces))
    told["cord"], told["cord_faces"] = laid.joined(parts)
    told["shirt_done"], told["shirt_done_faces"] = p, faces
    t = told["trousers"]                            # where the four seams meet between the legs the fall leaves a pinched hole
    between = np.exp(-(t[:, 0] / 4.0) ** 2) * np.exp(-((t[:, 2] - m.crotch + 1.5) / 6.0) ** 2)
    t = evened(t, told["trousers_faces"], between, 14 * f)
    told["trousers_done"] = pushed(t, BVHTree.FromPolygons(under_skin(body).tolist(), body.faces.tolist()), 0.2)


def light_faces(told, f, sex="Man"):
    """The game's nets: {piece: faces}, numbers of the fine net's points: every `f`-th row and column of it. Edges are not yet turned in."""
    def closed(grid):
        q = np.column_stack([grid[::f, ::f], grid[::f, 0]])
        return np.stack([q[:-1, :-1], q[:-1, 1:], q[1:, 1:], q[1:, :-1]], -1).reshape(-1, 4)

    def opened(grid):
        q = grid[::f, ::f]
        return np.stack([q[:-1, :-1], q[:-1, 1:], q[1:, 1:], q[1:, :-1]], -1).reshape(-1, 4)

    out = {"trousers": np.vstack([closed(told["trousers_ring"]), closed(told["trousers_left"]), closed(told["trousers_right"])])}
    front, back = told["shirt_front"], told["shirt_back"]
    half, low = front.shape[1] // 2, front.shape[0] - 1 - SLIT * f
    right = front[:, : half + 1].copy()
    right[low + 1:, half] = np.arange(len(told["shirt"]), len(told["shirt"]) + SLIT * f)
    ring, slits = told["shirt_ring"], SIDE_SLIT[sex] * f
    n, first = ring.shape[1] // 4, len(told["shirt"]) + SLIT * f
    behind = ring[:, n: 3 * n + 1].copy()
    behind[:slits, 0], behind[:slits, -1] = np.arange(first, first + slits), np.arange(first + slits, first + 2 * slits)
    before = np.column_stack([ring[:, 3 * n:], ring[:, : n + 1]])
    out["shirt"] = np.vstack([opened(before), opened(behind), opened(right), opened(front[:, half:]), opened(back)])
    return out


def hip_tube(told, f):
    """The dressed hips as her shirt feels them: a smooth tube round the trousers, without their folds and the seam behind, in which
    its hem was caught. Points row by row, faces, and the grid of their numbers."""
    p, ring = told["trousers"], told["trousers_ring"]
    turn = np.linspace(0, 2 * np.pi, 96, endpoint=False)
    rows = []
    for row in ring:
        line, _ = outline_from_front(p[row, :2])
        mid = 0.5 * (line.min(0) + line.max(0))
        at = np.arctan2(line[:, 0] - mid[0], -(line[:, 1] - mid[1])) % (2 * np.pi)
        order = np.argsort(at)
        far = np.interp(turn, at[order], np.linalg.norm(line - mid, axis=1)[order], period=2 * np.pi) + 0.1
        rows.append(np.column_stack([mid[0] + far * np.sin(turn), mid[1] - far * np.cos(turn), np.full(96, p[row, 2].mean())]))
    tube = np.array(rows)
    for _ in range(4):
        tube[1:-1] = 0.25 * tube[:-2] + 0.5 * tube[1:-1] + 0.25 * tube[2:]
    grid = np.arange(tube.shape[0] * 96).reshape(-1, 96)
    q = np.column_stack([grid, grid[:, 0]])
    faces = np.stack([q[1:, :-1], q[1:, 1:], q[:-1, 1:], q[:-1, :-1]], -1).reshape(-1, 4)
    return tube, faces


def outside(points, tube, room):
    """Points moved level outward until they lie `room` before the tube."""
    out = points.copy()
    heights = tube[::-1, 0, 2]
    for i, (x, y, z) in enumerate(points):
        if z > heights[-1]:
            continue
        line = np.stack([[np.interp(z, heights, tube[::-1, a, k]) for k in (0, 1)] for a in range(tube.shape[1])])
        mid = line.mean(0)
        turn = np.arctan2(line[:, 0] - mid[0], -(line[:, 1] - mid[1])) % (2 * np.pi)
        order = np.argsort(turn)
        way = np.array([x, y]) - mid
        far = np.linalg.norm(way)
        wanted = np.interp(np.arctan2(way[0], -way[1]) % (2 * np.pi), turn[order], np.linalg.norm(line - mid, axis=1)[order], period=2 * np.pi) + room
        out[i, :2] = mid + way / far * max(far, wanted)
    return out


def dress(folder, sex, which, f, only=()):
    folder = pathlib.Path(folder)
    body = pb.Body(folder, sex, which)
    m = Measure(body)
    skin = under_skin(body)
    file = folder / f"clothes_{sex}_{which}.npz"
    told = dict(np.load(file)) if file.is_file() else {}
    frames = 110
    if not only or "wraps" in only or "trousers" in only:
        told["wraps"], told["wraps_faces"] = laid.wraps(body, m.tree, f)
    if not only or "trousers" in only:
        net, places = trousers_cut(m, f)
        waist = tied(m, net.points, places["ring"][: f + 1][::-1], TROUSERS_AT[sex], 0.45, 11, body.trunk)
        held = waist | tied_leg(m, places["left"], 1, f, 0.55) | tied_leg(m, places["right"], -1, f, 0.55)
        p = drape("trousers", net.points, net.faces, net.points, held, [(skin, body.faces, 0.25), (told["wraps"], told["wraps_faces"], 0.15)], frames, bend=0.3, mass=0.25 * 4 / f ** 2, stiff=20)
        told |= {"trousers": p, "trousers_faces": net.faces, "trousers_cut": net.points} | {f"trousers_{k}": v for k, v in places.items()}
    if not only or "shirt" in only:
        net, places = shirt_cut(m, f)
        woman = sex == "Woman"
        held = tied(m, net.points, places["held"], m.cord, 0.35 if woman else 1.15, 5, body.trunk, tilt=0.8, bunch=0.75, pleat=0.5)
        held |= {int(i): net.points[i] for i in places["seam"]}
        start, under = net.points, [(skin, body.faces, 0.25), (told["trousers"], told["trousers_faces"], 0.2)]
        if woman:
            tube, tube_faces = hip_tube(told, f)
            start = start.copy()
            skirt = places["ring"][: WAIST_ROW[sex] * f].ravel()
            start[skirt] = outside(start[skirt], tube, 0.8)
            above = body.faces[(skin[body.faces][:, :, 2] > TROUSERS_AT[sex] - 3).any(1)]
            under = [(skin, above, 0.25), (tube.reshape(-1, 3), tube_faces, 0.2)]
        p = drape("shirt", start, net.faces, net.points, held, under, frames, bend=0.07, mass=0.3 * 4 / f ** 2)
        told |= {"shirt": p, "shirt_faces": net.faces, "shirt_cut": net.points} | {f"shirt_{k}": v for k, v in places.items()}
    told["fine"], told["cord_at"], told["hem_at"] = f, m.cord, HEM_AT[sex]
    finished(body, told, f)
    np.savez_compressed(file, **told)


if __name__ == "__main__" and "--" in sys.argv:
    words = sys.argv[sys.argv.index("--") + 1:]
    fine = next((int(w[5:]) for w in words if w.startswith("fine=")), 2)
    only = next((w[5:].split(",") for w in words if w.startswith("only=")), ())
    names = [w for w in words[2:] if "=" not in w] or [f"{s}_{w}" for s in pb.SEXES for w in (pb.MIDDLE, *pb.ENDS)]
    for name in names:
        sex, which = name.split("_", 1)
        if not (pathlib.Path(words[1]) / f"body_{name}.npz").is_file():
            pb.read(sex, which, pathlib.Path(words[1]))
        dress(words[1], sex, which, fine, only)
