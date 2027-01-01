"""The pieces laid on the fallen robes: Amice (mantle with seven rays), Sash, Handwraps, Slippers, Circlet, and the star on the breast.

    pieces(told, body, f)   {name: (points, faces, kind, gold)}; `gold` says at each point how much of it is gold thread (0 to 1), and
                            which thread it is (`THREAD`): a number that grows by one from each thread to the next, so that a picture can
                            draw the single threads, far finer than the net

Each is a grid with constant counts laid on what lies beneath it: the fallen coat, or the skin. All embroidery is relief of the net itself
(`stitched`), so it catches light as thread does; the game's light nets get it as pictures later. Runs inside Blender only (rays and
nearest places). Lengths are centimetres, front -Y, left +X.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_clothes_body as pb  # noqa: E402
from player_robes_laid import eased, grid_faces, unit  # noqa: E402

try:
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
except ImportError:
    Vector = BVHTree = None

SASH_AT = {"Man": 103.0, "Woman": 107.0}        # as in `player_robes`
RAYS = np.radians([0.0, 47.0, -47.0, 92.0, -92.0, 133.0, -133.0])      # the mantle's seven, from the back's middle
THREAD = 0.12                                   # cm from one gold thread to the next
KNOT = np.radians(66.0)                         # where the sash is tied: on the left hip, from the front's middle


# ------------------------------------------------------------------ small tools


def hit(tree, place, way, far=60.0):
    at, _, _, d = tree.ray_cast(Vector(place), Vector(way), far)
    return (np.array(at), d) if at is not None else (None, None)


def quiet(seed, x, y, size):
    """Quiet noise between about -1 and 1 over places (cm)."""
    r, out = np.random.default_rng(seed), 0.0
    for _ in range(7):
        a = r.uniform(0, 2 * np.pi)
        out = out + np.sin(2 * np.pi * (x * np.cos(a) + y * np.sin(a)) / (size * r.uniform(0.7, 1.6)) + r.uniform(0, 7))
    return out / 3.2


def even(p, rounds, closed=False, hold=0):
    """A grid of points drawn towards its neighbours; `hold` first rows stay."""
    for _ in range(rounds):
        q = p.copy()
        if closed:
            q[1:-1] = 0.25 * (p[:-2] + p[2:] + np.roll(p, 1, 1)[1:-1] + np.roll(p, -1, 1)[1:-1])
        else:
            q[1:-1, 1:-1] = 0.25 * (p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:])
        q[:hold] = p[:hold]
        p = q
    return p


def grid_normals(p, closed=False):
    du = np.roll(p, -1, 1) - np.roll(p, 1, 1) if closed else np.gradient(p, axis=1)
    return unit(np.cross(du, np.gradient(p, axis=0)))


def outward(p, n, middle):
    return n if ((p - middle) * n).sum() > 0 else -n


def part(grid, kind, gold=None, closed=False, middle=None):
    """A finished part from a grid of points, its faces turned away from `middle` (a point inside)."""
    middle = grid.reshape(-1, 3).mean(0) if middle is None else np.asarray(middle, float)
    n = grid_normals(grid, closed)
    turned = ((grid - middle) * n).sum() < 0
    return grid.reshape(-1, 3), grid_faces(*grid.shape[:2], closed=closed, turned=turned), kind, None if gold is None else flat(gold)


def flat(gold):
    """A grid of gold, or of gold and thread, point by point."""
    gold = np.asarray(gold, float)
    return gold.ravel() if gold.ndim == 2 else gold.reshape(-1, 2)


def rimmed(gold, wide):
    """`gold` with an empty edge (as `np.pad` lays it), its threads running on."""
    if gold.ndim == 2:
        return np.pad(gold, wide)
    return np.stack([np.pad(gold[..., 0], wide), np.pad(gold[..., 1], wide, mode="edge")], -1)


# ------------------------------------------------------------------ embroidery: heights and gold over places (s along, u across, cm)


def thread(d, wide, high):
    """A cord of gold laid on the cloth: round, `wide` half its breadth."""
    return high * np.sqrt(np.clip(1 - (d / wide) ** 2, 0, 1))


def star_reach(angle, points, long, short, sharp=1.0):
    """How far a star reaches at an angle: straight lines from the tips to the hollows between them."""
    step = np.pi / points
    a = np.abs((angle + step) % (2 * step) - step)                              # 0 on a ray, `step` in a hollow
    x1, y1, x2, y2 = long, 0.0, short * np.cos(step), short * np.sin(step)
    return (x1 * y2 - x2 * y1) / np.maximum((y2 - y1) * np.cos(a) - (x2 - x1) * np.sin(a), 1e-6) * sharp


def star(x, y, points, long, short, high, turn=0.0):
    """A star in satin stitch: each ray two slopes that meet on its ridge, stitches running from the ridge to the edge."""
    r, a = np.hypot(x, y), np.arctan2(x, y) + turn
    reach = star_reach(a, points, long, short)
    inside = np.clip((reach - r) / 0.14, 0, 1)
    step = np.pi / points
    off = np.abs((a + step) % (2 * step) - step)
    slope = np.clip(1 - off / step, 0, 1)
    run = r * np.cos(off) + 0.6 * r * np.sin(off)
    stitch = 1 + 0.10 * np.sin(2 * np.pi * run / 0.24)
    return high * inside * (0.45 + 0.55 * slope) * stitch, inside, run / THREAD + 40 * np.floor((a + step) / (2 * step))


def border(s, u, wide, seed):
    """The border's pattern, our own: two cords, and between them stars with moons that wane and dots. Worn: threads are gone in places."""
    h, gold, which = np.zeros_like(s), np.zeros_like(s), v_of(s, u)

    def add(more, where=None, run=None):
        nonlocal h, gold, which
        which = np.where((more > h) & (more > 0.01), run, which) if run is not None else which
        h = np.maximum(h, more)
        gold = np.maximum(gold, np.clip(more / 0.05, 0, 1) if where is None else where)
    for at, w in ((0.42, 0.33), (wide - 0.42, 0.33), (1.02, 0.13), (wide - 1.02, 0.13)):
        d = u - at - 0.05 * quiet(seed + 1, s, 0 * s, 9.0)
        add(thread(d, w, 0.24 if w > 0.2 else 0.12) * (1 + 0.22 * np.sin(2 * np.pi * (s / 0.62 + np.sign(at - wide / 2) * d / 0.9))), None, (s + np.sign(at - wide / 2) * d * 0.7) / THREAD)
    pitch = 5.6
    k = np.round(s / pitch)
    x, y = s - k * pitch, u - wide / 2
    add(*star(y, x, 4, 1.32, 0.42, 0.22))
    add(*star(y, x, 4, 0.78, 0.36, 0.17, np.pi / 4))
    x = s - (np.floor(s / pitch) + 0.5) * pitch
    moon = np.minimum(0.72 - np.hypot(x, y), np.hypot(x - 0.38, y) - 0.58)
    add(0.2 * np.sqrt(np.clip(moon / 0.2, 0, 1)), np.clip(moon / 0.1, 0, 1), (y + 0.4 * x) / THREAD)
    dot = np.minimum(np.hypot(np.abs(x) - 1.42, y), 9)
    add(thread(dot, 0.22, 0.17), None, (y - 0.5 * x) / THREAD)
    worn = eased(quiet(seed, s, u, 3.2) + 0.55 * quiet(seed + 5, s, u, 0.9), 0.80, 1.05)
    return h * (1 - 0.85 * worn), np.stack([gold * (1 - worn), which], -1)


def v_of(s, u):
    """Threads that run across a border: the ones of its ground."""
    return (s + 0.15 * u) / THREAD


# ------------------------------------------------------------------ the pieces


class Under:
    """What the pieces lie on: skin, coat and trousers, as trees for rays and nearest places."""

    def __init__(self, told, body, f):
        self.told, self.body, self.f = told, body, f
        skin = (body.corners, body.faces)
        coat, trousers = ((told[k], told[f"{k}_faces"]) for k in ("coat", "trousers"))
        self.skin, self.coat = self.tree(skin), self.tree(coat)
        self.dressed, self.legs = self.tree(skin, coat), self.tree(skin, trousers)

    @staticmethod
    def tree(*meshes):
        points, faces, n = [], [], 0
        for p, fs in meshes:
            points += p.tolist()
            faces += (fs + n).tolist()
            n += len(p)
        return BVHTree.FromPolygons(points, faces)

    def march(self, tree, start, way, long, count, lift):
        """A line that runs down over what lies beneath, from `start` in the upright plane of `way`, `long` cm in `count` places."""
        across = unit(np.array([way[1], -way[0], 0.0]))
        q, d = np.array(start, float), unit(np.array([way[0], way[1], -0.05]))
        fine = max(int(np.ceil(long / 0.5)), 2)
        line = [q]
        for _ in range(fine):
            q = q + d * long / fine
            at, n, _, _ = tree.find_nearest(Vector(q), 12.0)
            at, n = np.array(at), np.array(n)
            if (q - at) @ n < 0 or np.linalg.norm(q - at) < 1e-4:
                away = n
            else:
                away = unit(q - at)
            q = at + away * lift
            step = unit(q - line[-1])
            step -= across * (step @ across)
            d = unit(0.6 * d + 0.4 * unit(step) + (0, 0, -0.06))
            line.append(q)
        line = np.array(line)
        w = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
        t = np.linspace(0, w[-1], count)
        return np.stack([np.interp(t, w, line[:, k]) for k in range(3)], 1)


def mantle(u: Under, neck_at):
    """The Amice: a quilted mantle from the collar over the shoulders, its edge drawn out where a ray ends; open in a V in front."""
    f, p = u.f, u.told["coat"]
    front, back = u.told["coat_front"][-1], u.told["coat_back"][-1]
    half, k = len(front) // 2, 7 * f
    ring = p[np.concatenate([back[half - k: half + k], front[half + k: half - k: -1]])]           # once round the neck
    mid = np.array([0.0, 0.5 * (ring[:, 1].min() + ring[:, 1].max())])
    angle = np.arctan2(ring[:, 0], ring[:, 1] - mid[1])                                             # 0 behind, + over the left
    order = np.argsort(angle)
    angle, ring = angle[order], ring[order]
    columns, rows = 241, 90
    phi = np.radians(np.linspace(-157, 157, columns))
    foot = np.stack([np.interp(phi, angle, ring[:, i], period=2 * np.pi) for i in range(3)], 1)
    heading = phi * (1 - 0.10 * (np.abs(phi) / np.pi) ** 2)
    ways = np.column_stack([np.sin(heading), np.cos(heading)])
    foot[:, :2] += ways * 0.55
    man = u.body.sex == "Man"
    long = np.interp(np.abs(np.degrees(phi)), [0, 25, 47, 70, 92, 115, 133, 157], [23, 21, 20.5, 18.5, 16.5, 17, 17.5, 14.5]) * (1.0 if man else 0.93)
    near = np.min(np.abs(heading[:, None] - RAYS * (1 - 0.10 * (np.abs(RAYS) / np.pi) ** 2)), axis=1)
    long = long - 2.6 * eased(near, 0.02, 0.36)                                                     # drawn out where a ray ends
    lines = np.stack([u.march(u.dressed, foot[i] + (0, 0, 0.5), ways[i], long[i], rows, 0.75) for i in range(columns)], 1)
    lines = even(lines, 60, hold=1)
    for _ in range(2):                                                                              # back out of the coat, then calm again
        flat = lines.reshape(-1, 3)
        for i, q in enumerate(flat):
            at, n, _, _ = u.dressed.find_nearest(Vector(q), 6.0)
            if at is not None and (Vector(q) - at).dot(n) < 0.55:
                flat[i] = np.array(at + n * 0.55)
        lines = even(flat.reshape(lines.shape), 12, hold=1)
    fine_r, fine_c = np.linspace(0, rows - 1, 2 * rows - 1), np.linspace(0, columns - 1, 4 * columns - 3)      # finer places for the needlework
    lines = np.stack([np.stack([np.interp(fine_c, np.arange(columns), q) for q in lines[..., k]]) for k in range(3)], -1)
    lines = np.stack([np.stack([np.interp(fine_r, np.arange(rows), q) for q in lines[..., k].T], 1) for k in range(3)], -1)
    lines = even(lines, 12, hold=1)
    phi, heading, long, near = (np.interp(fine_c, np.arange(columns), q) for q in (phi, heading, long, near))
    rows, columns = lines.shape[:2]
    n = outward(lines, grid_normals(lines), lines.reshape(-1, 3).mean(0) - (0, 0, 14))
    s = np.linspace(0, 1, rows)[:, None] * long[None]                                               # cm from the collar
    wide_at = np.linalg.norm(np.gradient(lines, axis=1), axis=2)                                    # cm between columns
    reach = np.broadcast_to(np.linspace(0, 1, rows)[:, None], s.shape)
    h, gold, which = np.zeros_like(s), np.zeros_like(s), np.zeros_like(s)
    edge = np.minimum(np.minimum(s + 0.6, long[None] - s), np.minimum(np.cumsum(wide_at, 1), np.cumsum(wide_at[:, ::-1], 1)[:, ::-1]))
    pad = 0.75 * np.sqrt(np.clip(edge / 1.1, 0, 1) * (2 - np.clip(edge / 1.1, 0, 1)))               # the padding, round at its edges
    rays, covered = np.zeros_like(s), np.full(s.shape, 9.0)
    for j, ray in enumerate(RAYS):
        c = int(np.abs(phi - ray).argmin())
        off = (np.arange(columns) - c)[None] * np.linalg.norm(lines[:, min(c + 12, columns - 1)] - lines[:, max(c - 12, 0)], axis=1)[:, None] / 24.0
        v = reach
        half_wide = 2.5 * np.clip(1 - v / 0.93, 0, 1) ** 0.72                                         # five cm at the collar, a point at the end
        inside = np.clip((half_wide - np.abs(off)) / 0.16, 0, 1)
        ridge = np.clip(1 - np.abs(off) / np.maximum(half_wide, 0.05), 0, 1)
        stitch = 1 + 0.08 * np.sin(2 * np.pi * (s + 0.7 * np.abs(off)) / 0.34)
        rays = np.maximum(rays, inside * (0.20 + 0.30 * ridge) * stitch)
        line = np.abs(np.abs(off) - half_wide - 0.62)
        beside = thread(line, 0.17, 0.16) * (v < 0.95)                                              # a thin cord follows the ray's edge
        worn = eased(quiet(70 + j, off, s, 2.8) + 0.5 * quiet(90 + j, off, s, 0.8), 1.0, 1.25)
        rays = rays * (1 - 0.5 * worn * inside)
        which = np.where(inside > 0, (s + 0.7 * np.abs(off)) / THREAD + 300 * (off > 0) + 700 * j, np.where(beside > 0.01, (s + 0.6 * off) / THREAD, which))
        covered = np.minimum(covered, np.where(v < 0.95, np.abs(off) - half_wide - 0.8, 9.0))
        gold = np.maximum(gold, np.maximum(inside, np.clip(beside / 0.06, 0, 1)) * (1 - worn))
        h = np.maximum(h, beside)
    h = np.maximum(h, rays)
    seam = np.zeros_like(s)
    for way in (1, -1):                                                                             # quilting: lozenges between the rays
        q = (phi[None] * 15.0 + way * s) / 5.0
        seam = np.maximum(seam, 0.35 * np.exp(-((q - np.round(q)) * 5.0 * 0.72 / 0.75) ** 2) + 0.65 * np.exp(-((q - np.round(q)) * 5.0 * 0.72 / 0.13) ** 2) * (0.5 + 0.5 * np.sin(2 * np.pi * (s - way * phi[None] * 15.0) / 0.8)))
    clear = np.clip((covered - 0.25) / 0.5, 0, 1)                                                   # none where a ray and its cord lie
    h = h - clear * 0.17 * seam * np.clip(edge / 1.6, 0, 1)
    hem = np.abs(edge - 0.55)
    # the cord round the edge is the mantle's own wool and gold only where a ray ends: gold round every edge looks drawn
    by_a_ray = (1 - eased(near, 0.10, 0.16)) * (s > 0.7 * long[None])
    cord = thread(hem, 0.36, 0.24) * (s > 0.8) * (1 + 0.2 * np.sin(2 * np.pi * (phi[None] * (s + 7)) / 0.7))
    h, gold = np.where(cord > 0, np.maximum(h, cord), h), np.maximum(gold, np.clip(cord / 0.08, 0, 1) * by_a_ray)
    which = np.where(cord > 0.01, (phi[None] * (s + 7) + 0.7 * hem) / THREAD, which)
    top = lines + n * (pad + h)[..., None]
    under = lines[-1] - n[-1] * 0.35
    top = np.concatenate([lines[:1] - n[:1] * 0.4, top, under[None]], 0)
    left, right = top[:, :1] - np.concatenate([n[:1], n, n[-1:]], 0)[:, :1] * 0.9, top[:, -1:] - np.concatenate([n[:1], n, n[-1:]], 0)[:, -1:] * 0.9
    top = np.concatenate([left, top, right], 1)
    gold = rimmed(np.stack([gold, which], -1), 1)
    return {"amice": part(top, "coat", gold, middle=lines.reshape(-1, 3).mean(0) - (0, 0, 14))}


def breast_star(u: Under):
    """The star on the breast, sixteen cm: seven long rays and seven short ones round a ring, sewn on the coat."""
    size, cell = 8.0, 0.085
    b = u.body
    z0 = b.at["clavicle_l"][2] - (24.0 if b.sex == "Man" else 22.0)
    line = np.arange(-size - 0.3, size + 0.3, cell)
    x, y = np.meshgrid(line, line)
    place = np.full((*x.shape, 3), np.nan)
    for i in range(x.shape[0]):
        for j in range(x.shape[1]):
            at, _ = hit(u.coat, (x[i, j] - 4.6, -60, z0 + y[i, j]), (0, 1, 0), 90)
            if at is not None:
                place[i, j] = at
    place = np.where(np.isnan(place), np.nanmean(place, (0, 1)), place)
    place = even(place, 60)
    n = outward(place, grid_normals(place), place.reshape(-1, 3).mean(0) + (0, 30, 0))
    big, one, run = star(x, y, 7, 8.0, 1.9, 0.30)
    low, two, run_low = star(x, y, 7, 4.9, 1.9, 0.22, np.pi / 7)
    run = np.where(low > big, run_low, run)
    r = np.hypot(x, y)
    h, gold = np.maximum(big, low), np.maximum(one, two)
    ring = np.maximum(thread(r - 1.75, 0.27, 0.40), thread(r, 0.85, 0.42))
    dark = (r < 1.5) & (r > 0.9)
    h, gold = np.where(r < 2.05, np.maximum(ring, 0.12), h), np.where(dark, 0.0, np.where(r < 2.05, 1.0, gold))
    a = np.arctan2(x, y)
    halo = np.minimum(np.abs(r - 5.6), 9)                                                           # a thin broken circle through the long rays, dots before the short ones
    circle = thread(halo, 0.13, 0.14) * (np.abs((a / (2 * np.pi) * 7) % 1.0 - 0.5) < 0.33)
    near = (np.round((a - np.pi / 7) / (2 * np.pi / 7)) * 2 * np.pi / 7) + np.pi / 7
    dots = thread(np.hypot(x - 6.7 * np.sin(near), y - 6.7 * np.cos(near)), 0.32, 0.24)
    h, gold = np.maximum(h, np.maximum(circle, dots)), np.maximum(gold, np.clip(np.maximum(circle, dots) / 0.05, 0, 1))
    worn = eased(quiet(21, x, y, 3.0) + 0.5 * quiet(22, x, y, 0.8), 0.95, 1.2)
    run = np.where(r < 2.05, a * 1.75 / THREAD, np.where(np.maximum(circle, dots) > 0.01, (x + y) / THREAD, run))
    h, gold = h * (1 - 0.8 * worn), np.stack([gold * (1 - worn), run], -1)
    points, faces, kind, gold = part(place + n * (0.33 + h)[..., None], "coat", gold, middle=place.reshape(-1, 3).mean(0) + (0, 30, 0))
    seen = (h.ravel() > 0.02)[faces].any(1)
    points = np.where((h.ravel() > 0.02)[:, None], points, (place + n * 0.15).reshape(-1, 3))
    return {"star": (points, faces[seen], kind, gold)}


def waist(u: Under, z, away=0.0, count=240):
    """The outline of the dressed waist at the height `z`, evened: places by the angle from the front's middle over the left side."""
    p = u.told["coat"][np.unique(np.concatenate([u.told["coat_ring"][: 4 * u.f].ravel(), *(u.told[f"coat_{k}"][: 7 * u.f].ravel() for k in ("front_left", "back_left", "back_right", "front_right"))]))]
    own = p[np.abs(p[:, 2] - z) < 1.8][:, :2]
    h = pb.hull(own)
    h = np.vstack([np.linspace(h[i], h[(i + 1) % len(h)], 12, endpoint=False) for i in range(len(h))])
    mid = np.array([0.0, 0.5 * (h[:, 1].min() + h[:, 1].max())])
    a = np.arctan2(h[:, 0], -(h[:, 1] - mid[1])) % (2 * np.pi)
    order = np.argsort(a)
    turn = np.linspace(0, 2 * np.pi, count, endpoint=False)
    far = np.interp(turn, a[order], np.linalg.norm(h - mid, axis=1)[order], period=2 * np.pi)
    for _ in range(20):
        far = 0.25 * np.roll(far, 1) + 0.5 * far + 0.25 * np.roll(far, -1)
    return mid, turn, far + away


def sash(u: Under):
    """The Sash: worn cloth wound twice, a flat knot on the left hip with a clasp, two ends to the middle of the thigh."""
    z0 = SASH_AT[u.body.sex]
    parts, rows = {}, 44
    for turn_, (tilt, up, room, seed) in enumerate(((1.6, -1.6, 0.62, 3), (-1.5, 1.9, 1.00, 4))):
        v = np.linspace(-1, 1, rows)
        grid = np.zeros((rows, 240, 3))
        for r in range(rows):
            z = z0 + up + v[r] * 3.1
            mid, turn, far = waist(u, z)
            level = z + tilt * np.cos(turn - KNOT) * 0.9 + 0.35 * np.sin(3 * turn + seed)
            x, y = 15.0 * np.cos(turn), 15.0 * np.sin(turn)                                          # places on the ring, so that the folds close
            gather = 0.55 + 0.45 * np.cos((turn - KNOT) / 2) ** 8                                    # gathered at the knot, broader behind
            slant = 1.15 * np.sin(turn - KNOT) * np.sin((turn - KNOT) / 2) ** 2           # the folds run together at the knot and spread behind
            fold = 0.36 * np.sin(2 * np.pi * (v[r] * (0.8 + 0.6 * gather) + slant * 0.32 + 0.50 * quiet(seed, x, y, 38.0)) + seed)
            fold += 0.15 * np.sin(2 * np.pi * (v[r] * 1.9 - 0.3 * slant + 0.7 * quiet(seed + 7, x, y, 24.0))) * (0.5 + 0.5 * quiet(seed + 11, x, y, 22.0))
            fold += 0.05 * np.sin(2 * np.pi * (v[r] * 4.3 + 0.9 * quiet(seed + 13, x, y, 15.0)))
            high = room + 0.60 * (1 - np.abs(v[r]) ** 5) + fold * (1 - np.abs(v[r]) ** 6) - 0.9 * np.abs(v[r]) ** 12      # its edges lie down on the coat
            level = z0 + up + (level - z0 - up) * (1 - 0.30 * gather * (np.cos(turn - KNOT) > 0.6) * np.cos(turn - KNOT))
            grid[r] = np.column_stack([np.sin(turn) * (far + high), mid[1] - np.cos(turn) * (far + high), level])
        parts[f"sash{turn_}"] = part(grid, "linen", closed=True, middle=(0, grid[..., 1].mean(), z0))
    mid, turn, far = waist(u, z0)
    out = np.array([np.sin(KNOT), -np.cos(KNOT), 0.0])
    here = np.array([0.0, mid[1], z0]) + out * (np.interp(KNOT, turn, far) + 1.5)
    side = np.array([-out[1], out[0], 0.0])
    a, b = np.meshgrid(np.linspace(0, 2 * np.pi, 72, endpoint=False), np.linspace(0.02, np.pi - 0.02, 40))
    lump = np.stack([np.sin(b) * np.cos(a), np.cos(b), np.sin(b) * np.sin(a)], -1)                   # side, up, out
    lump = np.sign(lump) * np.abs(lump) ** 0.85
    fold = 1 + 0.13 * np.sin(5 * lump[..., 0] * 2.2 + 2.5 * lump[..., 1]) + 0.05 * np.sin(11 * lump[..., 0] - 4 * lump[..., 1])
    knot = here + (lump[..., :1] * 3.5 * side + lump[..., 1:2] * np.array([0, 0, 4.0]) + lump[..., 2:] * 1.7 * out) * fold[..., None]
    parts["knot"] = part(knot, "linen", closed=True)
    a, b = np.meshgrid(np.linspace(0, 2 * np.pi, 64, endpoint=False), np.linspace(0, 1, 14))
    ring = 2.1 * b
    high = 0.28 * np.sqrt(np.clip(1 - ((b - 0.82) / 0.2) ** 2, 0, 1)) + 0.22 * (b < 0.62) + 0.35 * np.sqrt(np.clip(1 - (b / 0.5) ** 2, 0, 1))
    clasp = here + out * 1.7 + ring[..., None] * (np.cos(a)[..., None] * side * 1.15 + np.sin(a)[..., None] * np.array([0, 0, 1.0])) + high[..., None] * out
    parts["clasp"] = part(clasp, "gold", closed=True, middle=here)
    for k, (shift, long, seed) in enumerate(((-1.6, 32.0, 5), (2.3, 26.0, 9))):
        begin = here + side * shift * 0.5 - (0, 0, 3.0) + out * (0.2 if k else -0.3)
        lines = []
        for v in np.linspace(-1, 1, 33):
            spread = np.linspace(0.32, 1.0, 60) ** 0.8
            line = u.march(u.dressed, begin + side * v * 0.8, out[:2] + side[:2] * (0.05 * v + 0.10 * (k - 0.5)), long - 0.8 * np.sin(5 * v + seed), 60, 0.75 + 0.35 * (1 - k))
            line = line + side * (v * 3.5 * spread + shift * 0.55 * np.linspace(0.3, 1, 60))[:, None]
            fold = (0.75 * np.sin(2.3 * np.pi * v + seed + 0.9 * spread) + 0.24 * np.sin(8 * v + 2 * seed - 2.4 * spread)) * (0.45 + 0.55 * spread)
            lines.append(line + out * fold[:, None])
        parts[f"end{k}"] = part(even(np.stack(lines, 1), 8, hold=1), "strip", middle=here - out * 40)
    return parts


class Limb:
    """An arm or a leg as strips are wound round it: a middle line, and how far its outermost cloth lies from that line at each angle."""

    def __init__(self, tree, line, most, side_way=(0, 0, 1.0), side=1):
        mirror = np.array([side, 1, 1])                             # the right limb's own cloth, measured as if it were the left
        line = line.copy()
        for _ in range(25):
            line[1:-1] = 0.25 * line[:-2] + 0.5 * line[1:-1] + 0.25 * line[2:]
        self.line, self.way = line, np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
        axis = unit(np.gradient(line, axis=0))
        self.e1 = unit(np.cross(axis, side_way))
        self.e2 = np.cross(axis, self.e1)
        self.long = self.way[-1]
        self.count = int(self.long / 0.4) + 1
        self.sg = np.linspace(0, self.long, self.count)
        far = np.zeros((self.count, 48))
        for i, s in enumerate(self.sg):
            m, a, c = self.at(self.line, s), self.at(self.e1, s), self.at(self.e2, s)
            reach = float(np.interp(s, *zip(*most, strict=True)))
            for j, g in enumerate(np.linspace(0, 2 * np.pi, 48, endpoint=False)):
                w = np.cos(g) * a + np.sin(g) * c
                _, d = hit(tree, (m + w * reach) * mirror, -w * mirror, reach)          # from outside inward: the first thing met is the outermost cloth
                far[i, j] = reach - d if d is not None else np.nan
        far = np.where(np.isnan(far), np.nanmedian(far, 1)[:, None], far)
        for _ in range(3):                                          # wound cloth bridges hollows and presses single folds down
            far = np.maximum(far, 0.5 * (np.roll(far, 1, 1) + np.roll(far, -1, 1)))
        for _ in range(4):
            far[1:-1] = np.maximum(far[1:-1], 0.5 * (far[:-2] + far[2:]))
        self.close = far.copy()
        for _ in range(6):
            far[1:-1] = 0.25 * far[:-2] + 0.5 * far[1:-1] + 0.25 * far[2:]
            far = 0.25 * np.roll(far, 1, 1) + 0.5 * far + 0.25 * np.roll(far, -1, 1)
        self.far = np.maximum(far, self.close) + 0.06

    def at(self, q, s):
        return np.stack([np.interp(s, self.way, q[:, k]) for k in range(3)], -1)

    def strip(self, first, last, pitch, wide, lift, phase, hand, thick=0.16):
        """A strip wound from `first` to `last` (cm along the line): its grid of points on the left side, and the line's place at each row."""
        turns, across = (last - first) / pitch, 9
        count = int(turns * 64)
        g = np.linspace(0, turns * 2 * np.pi, count)
        s0, v = first + pitch * g / (2 * np.pi), np.linspace(-1, 1, across)
        grid = np.zeros((count, across + 2, 3))
        for k, w in enumerate([-1, *v, 1]):
            s = np.clip(s0 + w * wide / 2 + 0.16 * quiet(int(phase * 7) + k // 5, g * 4, 0 * g, 9.0), 0, self.long)
            a = (hand * g + phase) % (2 * np.pi)
            i, j = np.interp(s, self.sg, np.arange(self.count)), a / (2 * np.pi) * 48
            i0, j0 = np.minimum(i.astype(int), self.count - 2), j.astype(int) % 48
            p, q = i - i0, j - j.astype(int)
            r = (self.far[i0, j0] * (1 - q) + self.far[i0, (j0 + 1) % 48] * q) * (1 - p) + (self.far[i0 + 1, j0] * (1 - q) + self.far[i0 + 1, (j0 + 1) % 48] * q) * p
            crease = 0.08 * np.sin(2 * np.pi * (w * 1.2 + 0.5 * quiet(5, g * 4, 0 * g, 16.0)))
            r = r + (-0.05 if k in (0, across + 1) else lift + thick * (0.7 if abs(w) == 1 else 1.0) + 0.17 * (w + 1) / 2 + crease)
            grid[:, k] = self.at(self.line, s) + (np.cos(a) * r)[:, None] * self.at(self.e1, s) + (np.sin(a) * r)[:, None] * self.at(self.e2, s)
        return grid, self.at(self.line, s0)


def wound(parts, name, side, grid, middle, kind):
    """A strip that `Limb.strip` made, put on its side, faces outward."""
    own, inner = grid * (side, 1, 1), middle[:, None] * (side, 1, 1)
    n = np.cross(own[1:, 1:] - own[:-1, :-1], own[1:, :-1] - own[:-1, 1:])
    parts[f"{name}{side}"] = (own.reshape(-1, 3), grid_faces(*own.shape[:2], turned=(n * (own[1:, 1:] - inner[1:])).sum() < 0), kind, None)


def handwraps(u: Under, long=False):
    """The Handwraps: strips of linen wound from the knuckles to below the elbow over the sleeve, a second strip across, one of leather.
    `long` is the pair for bare forearms: under the coat the linen ends inside the cuff."""
    b, parts, tree = u.body, {}, u.skin if long else u.dressed
    elbow, wrist, palm, knuckle = b.at["lowerarm_l"], b.at["hand_l"], b.at["middle_metacarpal_l"], b.at["middle_01_l"]
    low = 0.5 * (b.at["index_01_l"] + b.at["pinky_01_l"])
    line = np.vstack([np.linspace(low * 0.95 + palm * 0.05, 0.5 * (palm + wrist), 20, endpoint=False), np.linspace(0.5 * (palm + wrist), elbow * 0.84 + wrist * 0.16, 50)])
    hand = np.linalg.norm(wrist - knuckle)
    end = hand + 5.0 if not long else hand + 19.0                                                # the linen goes in under the turned-back cuff; without the coat it reaches the elbow
    for side in (1, -1):
        arm = Limb(tree, line, ((0, 5.2), (hand, 5.4), (hand + 6, 8.0), (40, 9.0)), side=side)
        wound(parts, "wrap_hand", side, *arm.strip(1.7, end, 3.1, 4.7, 0.14, 0.4, 1), "linen")
        wound(parts, "wrap_cross", side, *arm.strip(hand - 5.0, end - 1.6, 7.0, 3.0, 0.42, 2.0, -1), "linen")
        wound(parts, "wrap_leather", side, *arm.strip(hand - 1.2, hand + 2.4, 1.9, 1.5, 0.68, 1.0, -1, 0.2), "leather")
    return parts


def shafts(u: Under):
    """The slippers' shaft: linen wound from the ankle to below the knee over the trousers, held by a strip of leather."""
    b, parts = u.body, {}
    line = []
    for z in np.linspace(5.5, 41.0, 40):
        c = b.cut(z, b.trunk & (b.corners[:, 0] > 0))
        c = c[c[:, 1] > -7.5] if z < 9 else c
        line.append((*(0.5 * (c.min(0) + c.max(0))), z))
    for side in (1, -1):
        leg = Limb(u.legs, np.array(line), ((0, 8.5), (8, 9.0), (40, 11.0)), (0, 1.0, 0), side)
        wound(parts, "shaft", side, *leg.strip(4.2, leg.long - 2.2, 3.7, 5.4, 0.30, 5.48, 1), "linen")
        wound(parts, "shaft_ankle", side, *leg.strip(1.4, 4.9, 1.7, 2.3, 0.75, 2.6, 1, 0.22), "leather")
        wound(parts, "shaft_cross", side, *leg.strip(4.0, leg.long - 1.0, 12.5, 1.5, 0.64, 0.3, -1, 0.2), "leather")
    return parts


def slippers(u: Under):
    """The Slippers: soft leather round the foot, a little pointed, gold on toe and instep; the shaft is wound cloth to below the knee."""
    b, parts = u.body, {}
    foot = b.corners[(b.corners[:, 2] < 10.5) & (b.corners[:, 0] > 0)]
    heel, toe = foot[:, 1].max(), foot[:, 1].min()
    ys = np.concatenate([[heel + 0.55, heel + 0.45], np.linspace(heel - 0.1, toe + 1.5, 46), [toe + 0.6, toe - 0.2, toe - 0.9, toe - 1.4, toe - 1.6]])
    around, rows = 72, []
    turn = np.linspace(0, 2 * np.pi, around, endpoint=False)
    for y in ys:
        near = np.clip(y, toe + 1.5, heel - 0.7)
        own = foot[np.abs(foot[:, 1] - near) < 0.8][:, [0, 2]]
        h = pb.hull(own)
        h = np.vstack([np.linspace(h[i], h[(i + 1) % len(h)], 10, endpoint=False) for i in range(len(h))])
        mid = 0.5 * (h.min(0) + h.max(0))
        a = np.arctan2(h[:, 0] - mid[0], h[:, 1] - mid[1]) % (2 * np.pi)
        order = np.argsort(a)
        far = np.interp(turn, a[order], np.linalg.norm(h - mid, axis=1)[order], period=2 * np.pi) + 0.32
        shrink = 1.0
        if y < toe + 1.5:
            t = (toe + 1.5 - y) / 3.1
            shrink = np.sqrt(max(1 - t ** 1.5, 0.0004))
            mid = mid + np.array([(17.0 - mid[0]) * 0.35 * t, 0.9 * t ** 1.5 - (1 - shrink) * (mid[1] - 1.3)])
        if y > heel:
            shrink = 0.03 if y > heel + 0.5 else 0.6
        rows.append(np.column_stack([mid[0] + np.sin(turn) * far * shrink, np.full(around, y), mid[1] + np.cos(turn) * far * shrink]))
    grid = np.array(rows)
    grid[:, :, 1] = ys[:, None]
    for _ in range(5):
        grid[1:-1] = 0.25 * grid[:-2] + 0.5 * grid[1:-1] + 0.25 * grid[2:]
        grid[:, :, [0, 2]] = 0.25 * np.roll(grid, 1, 1)[:, :, [0, 2]] + 0.5 * grid[:, :, [0, 2]] + 0.25 * np.roll(grid, -1, 1)[:, :, [0, 2]]
    fine = np.linspace(0, len(ys) - 1, 180)
    low = np.minimum(fine.astype(int), len(ys) - 2)
    grid = grid[low] * (1 - (fine - low))[:, None, None] + grid[low + 1] * (fine - low)[:, None, None]
    grid = np.stack([np.interp(np.linspace(0, around, 200, endpoint=False), np.arange(around + 1), np.append(grid[i, :, k], grid[i, 0, k])) for i in range(180) for k in range(3)]).reshape(180, 3, 200).transpose(0, 2, 1)
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(grid.mean(1), axis=0), axis=1))])[:, None] * np.ones(200)
    ridge = np.take_along_axis(grid[..., 0], grid[..., 2].argmax(1)[:, None], 1)[:, 0]              # the instep's line
    ridge = np.convolve(np.pad(ridge, 20, mode="edge"), np.ones(41) / 41, "valid")
    wide = grid[..., 0] - ridge[:, None]
    n = outward(grid, grid_normals(grid, True), grid.reshape(-1, 3).mean(0))
    high = grid[..., 2].max(1, keepdims=True)
    upper = (grid[..., 2] > 0.45 * high) & (n[..., 2] > 0.05)
    end = s.max() - s
    h, gold, run = np.zeros_like(s), np.zeros_like(s), wide / THREAD
    cap = (end + 0.10 * wide ** 2) - 4.6
    for d, w in ((cap, 0.28), (cap - 0.75, 0.13)):
        cord = thread(d, w, 0.2) * upper
        h, gold = np.maximum(h, cord), np.maximum(gold, cord > 0.04)
    big, where, own = star(wide, end - 9.5, 7, 2.6, 0.9, 0.24)
    big, where = big * upper, where * upper
    run = np.where(where > 0, own, run)
    h, gold = np.maximum(h, big), np.maximum(gold, where)
    sole = thread(grid[..., 2] - 1.1, 0.35, 0.22) * (grid[..., 2] < 2.5)                            # the seam where the upper meets the sole
    h = np.maximum(h, sole)
    grid = grid + n * h[..., None]
    grid[..., 2] = np.maximum(grid[..., 2], -0.25)
    for side in (1, -1):
        parts[f"slipper{side}"] = part(grid * (side, 1, 1), "leather", np.stack([gold, run], -1), closed=True)
    return parts | shafts(u)


def circlet(u: Under):
    """The Circlet: a narrow band of old gold round the brow, seven low uneven points, a small cut stone in the middle one. (Points of
    three to five centimetres made it a king's crown: coordinator, 2026-12-31.)"""
    b = u.body
    z0 = b.at["head"][2] + (9.6 if b.sex == "Man" else 8.6)
    count, rows = 360, 26
    turn = np.linspace(0, 2 * np.pi, count, endpoint=False)                                        # 0 in front, over the left
    mid = np.array([0.0, -1.2])
    tips = np.radians([0, 38, 80, 128, 180 + 52, 180 + 100, 180 + 142])
    highs = np.array([1.30, 1.50, 1.32, 1.20, 1.24, 1.28, 1.42])                                    # above the band; the middle one begins on the broader brow
    r = np.random.default_rng(4)
    tall = np.zeros(count)
    for t, k in zip(tips + r.normal(0, 0.03, 7) * (tips > 0), highs, strict=True):
        off = np.abs((turn - t + np.pi) % (2 * np.pi) - np.pi) * 9.8
        tall = np.maximum(tall, k * np.clip(1 - off / (1.05 if t == 0 else 0.80), 0, 1) ** 1.1)
    brow = np.exp(-((turn + np.pi) % (2 * np.pi) - np.pi) ** 2 / 0.09)                              # in front the band widens downward to a point on the brow
    band = 1.2 * (1 + 0.05 * np.sin(3 * turn + 1.0)) + 0.35 * brow
    grid = np.zeros((rows, count, 3))
    level = z0 + 0.35 - 1.1 * (1 - np.cos(turn)) / 2 - 0.3 * brow
    far = np.zeros((9, count))
    for i, up in enumerate(np.linspace(-0.5, 7.5, 9)):
        for j, a in enumerate(turn):
            _, d = hit(u.skin, (*mid, level[j] + up), (np.sin(a), -np.cos(a), 0), 20)
            far[i, j] = d or 8.0
    far = np.maximum.accumulate(far[::-1], 0)[::-1]                                                 # the points stand upright, they do not follow the skull in
    for _ in range(14):
        far = 0.25 * np.roll(far, 1, 1) + 0.5 * far + 0.25 * np.roll(far, -1, 1)
    v = np.concatenate([np.linspace(0, 1, 14), 1 + np.linspace(0, 1, rows - 14)])
    h = np.zeros((rows, count))
    for k in range(rows):
        up = np.where(v[k] <= 1, v[k] * band, band + (v[k] - 1) * tall)
        i = np.clip((up + 0.5), 0, 7.99)
        lo = i.astype(int)
        base = far[lo, np.arange(count)] * (1 - i + lo) + far[lo + 1, np.arange(count)] * (i - lo)
        w = min(v[k], 1.0) * band
        rim = np.maximum(thread(w - 0.14, 0.15, 0.08), thread(w - band + 0.14, 0.15, 0.08))
        beads = 0.05 * np.sqrt(np.clip(1 - ((w - band / 2) / 0.22) ** 2 - (np.sin(turn * 34) / 0.9) ** 2 * 0.9, 0, 1))
        h[k] = 0.24 + (rim + beads if v[k] <= 1 else 0.10 * (1 - (v[k] - 1)))
        off = base + h[k] + 0.10 * np.maximum(up - band, 0)
        grid[k] = np.column_stack([np.sin(turn) * off, mid[1] - np.cos(turn) * off, level + up])
    inner = grid[::-1] - unit(grid[::-1] - np.array([0, mid[1], 0]) * 1.0 - grid[::-1] * (0, 0, 1)) * 0.16
    full = np.concatenate([inner, grid, inner[:1]], 0)
    parts = {"circlet": part(full, "gold", closed=True, middle=(0, mid[1], z0))}
    parts["circlet"] = (parts["circlet"][0], parts["circlet"][1], "gold", None)
    at = np.array([0.0, mid[1] - far[2, 0] - 0.38, level[0] + 1.12])
    a = np.linspace(0, 2 * np.pi, 8, endpoint=False) + np.pi / 8
    rings = [(0.52, 0.0), (0.52, 0.18), (0.34, 0.36), (0.01, 0.37)]
    stone = np.stack([np.column_stack([np.cos(a) * w * 0.85, np.full(8, -d), np.sin(a) * w * 1.15]) for w, d in rings]) + at
    parts["stone"] = part(stone, "stone", closed=True, middle=at + (0, 1, 0))
    a = np.linspace(0, 2 * np.pi, 48, endpoint=False)
    tube = np.linspace(0, 2 * np.pi, 12)
    ring = np.stack([np.column_stack([np.cos(a) * (0.55 + 0.09 * np.cos(t)) * 0.9, 0 * a - 0.09 * np.sin(t) - 0.07, np.sin(a) * (0.55 + 0.09 * np.cos(t)) * 1.18]) for t in tube]) + at
    parts["setting"] = part(ring, "gold", closed=True, middle=at)
    return parts


def pieces(told, body, f, only=()):
    from player_robes_laid import neck_of

    u, out = Under(told, body, f), {}
    makers = {"amice": lambda: mantle(u, neck_of(body)), "star": lambda: breast_star(u), "sash": lambda: sash(u), "hands": lambda: handwraps(u), "feet": lambda: slippers(u), "head": lambda: circlet(u)}
    for name, make in makers.items():
        if not only or name in only:
            out |= make()
    return out


def still_above(weights, high, sash, legs, pelvis):
    """Above the sash nothing goes with the legs: their share is the pelvis's there, all of it from 1 cm over the sash's middle, none 4 cm under.
    A raised thigh left steps and lumps in the breast of a runner, where the four strongest bones of neighbouring points were not the same."""
    out = weights.copy()
    share = out[:, legs] * eased(high, sash - 4.0, sash + 1.0)[:, None]
    out[:, legs] -= share
    out[:, pelvis] += share.sum(1)
    return out


SHIN = 0.75                      # the back tails' share of the shin: see `held_by`


def shins_share(heights, knee):
    """How much of a back tail's leg part is the shin's: nothing from 25 cm above the knee joint, growing evenly over 45 cm downwards."""
    return SHIN * eased(knee + 25 - heights, 0, 45.0)


def held_by(body, told, parts):
    """{piece: weights}: the body's own skin for what lies close. The tails go with the trousers under them, pelvis and their own side's
    thigh; the front ones wholly, or the thigh of a runner comes through them, the back ones a little less. `SHIN` is the share of the
    back tails' hem that goes with the shin instead: a bent leg lifts the cloth behind it, where the thigh alone let the shin come out
    through it at every step. It begins 25 cm above the knee: begun below the joint the tail kinks there, and most of the gain is gone."""
    import player_clothes_worn as pw

    bone = {b: i for i, b in enumerate(body.bones)}
    every = np.ones(len(body.corners), bool)
    coat = pw.skin_weights(body, told["coat"], told["coat_faces"], every, 6)
    legs = pw.skin_weights(body, told["trousers"], told["trousers_faces"], every, 6)
    p = told["coat"]
    tails = {k: np.unique(told[f"coat_{k}"][1:]) for k in ("front_left", "back_left", "back_right", "front_right")}
    joint = body.at["thigh_l"][2]
    own = np.zeros_like(coat)
    for name, tail in tails.items():
        side = name.split("_")[1][0]
        lies = eased(joint + 6 - p[tail, 2], 0, 16.0) * (1.0 if "front" in name else 0.9)
        near = eased(np.abs(p[tail, 0]), 0.0, 4.0)                            # above the slits left and right are one cloth
        thigh = lies * (0.5 + 0.5 * near)
        shin = 0 * lies if "front" in name else shins_share(p[tail, 2], body.at["calf_l"][2])
        own[tail, bone[f"calf_{side}"]] = thigh * shin
        own[tail, bone[f"thigh_{side}"]] = thigh * (1 - shin)
        own[tail, bone["thigh_r" if side == "l" else "thigh_l"]] = lies - thigh
        own[tail, bone["pelvis"]] = 1 - lies
    tail = np.unique(np.concatenate(list(tails.values())))
    blend = eased(SASH_AT[body.sex] - p[tail, 2], 0.0, 9.0)[:, None]
    coat[tail] = coat[tail] * (1 - blend) + own[tail] * blend
    coat = pw.evened(coat, told["coat_faces"], 8)
    coat = still_above(coat, p[:, 2], SASH_AT[body.sex], [i for b, i in bone.items() if b.startswith(("thigh", "calf"))], bone["pelvis"])
    out = {"coat": coat, "trousers": legs}
    near = {"coat": KD(p, coat), "trousers": KD(told["trousers"], legs), "skin": KD(body.corners, body.weights)}
    for name, (points, *_) in parts.items():
        if name in ("circlet", "stone", "setting"):
            out[name] = np.eye(len(body.bones))[np.full(len(points), bone["head"])]
        elif name in ("knot", "clasp"):
            out[name] = np.repeat(near["coat"](points).mean(0)[None], len(points), 0)
        else:
            out[name] = near["skin" if name.startswith(("slipper", "wrap_")) else "trousers" if name.startswith(("shaft", "stitch")) else "coat"](points)
    return out


def KD(points, told, many=6):
    """What `told` says at the places asked: the mean of the `many` nearest of `points`, the nearer the more."""
    from mathutils.kdtree import KDTree

    tree = KDTree(len(points))
    for i, p in enumerate(points):
        tree.insert(p, i)
    tree.balance()

    def at(asked):
        out = np.zeros((len(asked), told.shape[1]))
        for i, q in enumerate(asked):
            found = tree.find_n(q, many)
            w = 1.0 / (np.array([d for _, _, d in found]) + 0.3) ** 2
            out[i] = (told[[k for _, k, _ in found]] * w[:, None]).sum(0) / w.sum()
        return out
    return at
