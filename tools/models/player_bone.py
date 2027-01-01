"""Bone and grave linen ("the grave keeper"), look 6 of the worn gear: the bones, what ties them on, and the torn linen, as fine models.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_bone.py --
    B linen <work folder> Man_Middle [tag=_b1]        lets the torn linen of a shoulder fall on the coat: linen_<name><tag>.npz
    B build <work folder> Man_Middle [tag=_b1]        cuts the bones and ties them on: bone_<name><tag>.npz, which `player_bone_real.py` photographs

Runs inside Blender. Lengths are centimetres, front -Y, left +X. The man is fitted on `player_clothes_body.NEW_MAN`; the coat is the
leather jacket of `player_leather.py` fallen on him (`leather_<name><tag>.npz`).

A BONE IS CARVED IN A BLOCK (`Block`): a field of distances on a net of half a millimetre, so that a drilled hole is a hole, a broken end is
ragged and a pore is a pit. A rib is carved straight (`rib`: along, across, outward) and then bent along its way over the back; a vertebra
(`vertebra`) is carved as it stands. Dents, scraped places, lengthwise cracks, the spongy ends are in the block; grain finer than half a
millimetre is the surface's (`player_bone_real.bone`), which reads each point's `place` in the straight block and its `MARKS`:
`cavity` how deep it lies in a dent, pore, crack or hole, `end` how near a spongy end, `raw` a broken face.

NOTHING IS GLUED. Every rib hangs on three ties: two drilled holes side by side, twisted sinew between them with a knot on top, and from each
hole over the rib's edge down into the leather (`taut`: a string drawn tight over whatever lies between its two ends). The leather has a
dimple where a string goes in. Rib heads lie under the vertebra's side processes and are bound down with them.

NO TWO ARE COPIES: every bone has its own seed, width, bend and breaks, left and right too.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_clothes_laid as cl  # noqa: E402

try:                                    # Blender's own; what needs neither can be read without it
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
except ImportError:
    Vector = BVHTree = None

MARKS = ("cavity", "end", "raw")
STEP = 0.042                        # the block's net
CLEAR = 0.30                        # a rib's underside lies this far off the leather
UP = np.array([0.0, 0.0, 1.0])


def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def eased(x, low, high):
    t = np.clip((np.asarray(x, float) - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def bump(x, wide):
    return np.exp(-((np.asarray(x, float) / wide) ** 2))


def quiet(u, v, seed):
    """Slow uneven numbers, -1 to 1, that change over a length of 1: random values on a lattice, joined smoothly."""
    u, v = np.broadcast_arrays(np.asarray(u, float), np.asarray(v, float))
    rng = np.random.default_rng(seed)
    own = rng.uniform(-1, 1, (64, 64))
    u, v = u + rng.uniform(0, 64), v + rng.uniform(0, 64)
    i, j = np.floor(u).astype(int), np.floor(v).astype(int)
    a, b = u - i, v - j
    a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
    return (own[i % 64, j % 64] * (1 - a) + own[(i + 1) % 64, j % 64] * a) * (1 - b) + (own[i % 64, (j + 1) % 64] * (1 - a) + own[(i + 1) % 64, (j + 1) % 64] * a) * b


def quiet3(p, seed):
    """The same in space: `p` is (..., 3), already divided by the length it changes over."""
    rng = np.random.default_rng(seed)
    own = rng.uniform(-1, 1, (32, 32, 32)).astype(np.float32)
    p = np.asarray(p, np.float32) + rng.uniform(0, 32, 3).astype(np.float32)
    i = np.floor(p).astype(int)
    a = p - i
    a = a * a * (3 - 2 * a)
    out = 0.0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                share = (a[..., 0] if dx else 1 - a[..., 0]) * (a[..., 1] if dy else 1 - a[..., 1]) * (a[..., 2] if dz else 1 - a[..., 2])
                out = out + own[(i[..., 0] + dx) % 32, (i[..., 1] + dy) % 32, (i[..., 2] + dz) % 32] * share
    return out


def joined_softly(a, b, k):
    """The nearer of two shapes, melted together over `k`."""
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b * (1 - h) + a * h - k * h * (1 - h)


def cut_softly(a, b, k):
    return -joined_softly(-a, -b, k)


class Block:
    """A block of distances (below 0: inside) on a net of `STEP`, out of which a bone is carved."""

    def __init__(self, low, high, step=STEP):
        self.low, self.step = np.asarray(low, float), step
        self.shape = tuple(np.ceil((np.asarray(high, float) - self.low) / step).astype(int) + 1)
        self.axes = [self.low[k] + step * np.arange(self.shape[k]) for k in range(3)]
        self.d, self.cavity = None, np.zeros(self.shape, np.float32)

    def places(self):
        return np.stack(np.meshgrid(*self.axes, indexing="ij"), 3)

    def deeper(self, by):
        """Takes `by` centimetres off the surface, and remembers that a dent is there."""
        by = np.broadcast_to(by, self.shape)
        self.d = self.d + by
        self.cavity = self.cavity + np.maximum(by, 0)

    def bored(self, at, radius, deep=1.0):
        """A round pit at each place of `at`."""
        for centre, r in zip(np.asarray(at, float), np.broadcast_to(radius, len(at)), strict=True):
            lo = np.maximum(np.floor((centre - r * 1.8 - self.low) / self.step).astype(int), 0)
            hi = np.minimum(np.ceil((centre + r * 1.8 - self.low) / self.step).astype(int) + 1, self.shape)
            if (hi <= lo).any():
                continue
            part = tuple(slice(a, b) for a, b in zip(lo, hi, strict=True))
            away = np.sqrt(sum((ax[s].reshape([-1 if k == m else 1 for m in range(3)]) - centre[k]) ** 2 for k, (ax, s) in enumerate(zip(self.axes, part, strict=True))))
            self.d[part] = np.maximum(self.d[part], r - away)
            self.cavity[part] = np.maximum(self.cavity[part], deep * 0.14 * np.clip(1.6 - away / r, 0, 1))

    def skin_near(self, weight, count, rng):
        """`count` places on the surface, more of them where `weight` is high."""
        near = np.argwhere(np.abs(self.d) < self.step)
        w = np.maximum(weight[tuple(near.T)], 0)
        pick = near[rng.choice(len(near), count, p=w / w.sum())]
        return self.low + self.step * (pick + rng.uniform(-0.5, 0.5, pick.shape))

    def read(self, grid, p):
        q = (p - self.low) / self.step
        i = np.clip(np.floor(q).astype(int), 0, np.array(self.shape) - 2)
        a = np.clip(q - i, 0, 1)
        out = 0.0
        for c in np.ndindex(2, 2, 2):
            out = out + grid[i[:, 0] + c[0], i[:, 1] + c[1], i[:, 2] + c[2]] * np.prod([a[:, k] if c[k] else 1 - a[:, k] for k in range(3)], axis=0)
        return out

    def mesh(self):
        """(points, four-sided faces), and nothing of what has come loose from the bone."""
        import openvdb

        for k in range(3):                         # closed at the block's own walls
            for end in (0, -1):
                wall = [slice(None)] * 3
                wall[k] = end
                self.d[tuple(wall)] = np.maximum(self.d[tuple(wall)], self.step)
        grid = openvdb.FloatGrid(1.0)
        grid.copyFromArray(np.clip(self.d, -1, 1).astype(np.float32))
        p, faces = grid.convertToQuads(0.0)
        return p * self.step + self.low, faces.astype(int)


def outward(p, faces):
    """A closed net's faces turned so that they look outward."""
    a, b, c, d = (p[faces[:, k]] for k in range(4))
    middle = p.mean(0)
    full = (np.cross(c - a, d - b) * ((a + b + c + d) / 4 - middle)).sum()
    return faces if full > 0 else faces[:, ::-1]


# the bones -------------------------------------------------------------------------------------------------------------------------------


def capsule(p, a, b, ra, rb, flat=(1.0, 1.0, 1.0)):
    """The distance to a round bar from `a` (radius `ra`) to `b` (`rb`); `flat` squeezes it along the axes (2: half as wide)."""
    flat = np.asarray(flat, np.float32)
    a, b = np.asarray(a, np.float32), np.asarray(b, np.float32)
    way = b - a
    t = np.clip(((p - a) @ way) / max(float(way @ way), 1e-9), 0, 1)
    off = (p - a - t[..., None] * way) * flat
    return (np.sqrt((off**2).sum(-1)) - (ra + (rb - ra) * t)) / flat.max() ** 0.5


def rib(long, wide, thick, seed, holes=(), tip="sawn", taper=0.15, head=0.30, mended=None, step=STEP, cracks=0, slat=False):
    """A flat rib carved straight: x along it from its head, y across (up on the body), z outward. `holes`: where along it a pair is
    drilled. `tip`: "sawn", "round", "point" or "broken". `mended`: where it has broken through and was bound again. `cracks`: how many long
    cracks. `slat`: cut out of a rib's middle, without the head's knob.
    Answers points, faces, marks, the half width and half thickness along it as functions, and the heights of a pair of holes.

    AFTER REAL RIBS (photographs, 2026-12-31): smooth and silky, hardly uneven in width; a knob at the head, a narrower neck behind it, then the
    low bump where it touched the vertebra's wing; the upper edge round, the lower one sharper with a shallow furrow along it; pores at both ends only."""
    rng = np.random.default_rng(seed)
    b = Block((-0.6, -wide * 0.86, -thick * 0.95), (long + 0.8, wide * 0.86, thick * 0.95), step)
    s, w, h = b.axes[0][:, None, None], b.axes[1][None, :, None], b.axes[2][None, None, :]
    t = np.clip(b.axes[0] / long, 0, 1)
    head = 0.0 if slat else head
    knob, neck, low = bump(b.axes[0] - 0.35, 0.75), bump(b.axes[0] - 1.9, 0.8), bump(b.axes[0] - 3.3, 0.9)
    shape = 1 + head * (0.55 * knob - 0.75 * neck + 0.15 * low)
    half = 0.5 * wide * (1 + 0.035 * quiet(b.axes[0] / 6.0, 0, seed + 1)) * (1 - taper * t**1.6) * shape
    deep = 0.5 * thick * (1 + 0.05 * quiet(b.axes[0] / 5.0, 0, seed + 3)) * (1 - 0.6 * taper * t**1.4) * (1 + head * (0.9 * knob - 0.1 * neck + 0.6 * low))
    side = 0.02 * wide * quiet(b.axes[0] / 7.0, 0, seed + 4)
    a_, d_, c_ = (v[:, None, None] for v in (half, deep, side))
    x = (w - c_) / a_
    y = h / (d_ * (1 + 0.34 * np.clip(x, -1, 1)))                                     # the upper edge is the thick one, the lower is sharp
    power = 2.3
    ax, ay = np.abs(x) + 1e-4, np.abs(y) + 1e-4
    q = (ax**power + ay**power) ** (1 / power)
    b.d = ((q - 1) / np.sqrt((ax ** (power - 1) / a_) ** 2 + (ay ** (power - 1) / d_) ** 2) * q ** (power - 1)).astype(np.float32)
    sw, ww = np.meshgrid(b.axes[0], b.axes[1], indexing="ij")
    # its two ends
    start = -(s + 0.15 * (w / wide) + 0.05 * quiet(w / 0.5, h / 0.5, seed + 5))
    b.d = cut_softly(b.d, np.broadcast_to(start, b.shape), 0.14 if slat else 0.45)
    if tip == "broken":
        ragged = 0.55 * quiet(w / 0.30, h / 0.5, seed + 6) + 0.30 * quiet(w / 0.12, h / 0.16, seed + 7) + 1.1 * (w / wide)
        b.d = np.maximum(b.d, (s - long - ragged) * 0.6)
    elif tip == "point":
        slim = np.sqrt(np.clip((long - b.axes[0]) / (0.42 * long), 0.0, 1.0))[:, None, None]
        b.d = np.maximum(b.d, np.sqrt((w - c_ + 0.2 * (1 - slim)) ** 2 + (h * 1.2) ** 2) - a_ * (0.09 + 0.96 * slim))
        b.d = cut_softly(b.d, np.broadcast_to(s - long, b.shape), 0.12)
    else:
        b.d = cut_softly(b.d, np.broadcast_to(s - long - 0.25 * (w / wide) * (1 if seed % 2 else -1), b.shape), 0.13 if tip == "sawn" else 0.5)
    # worn by hands and years: hardly a dent; the furrow beside the lower edge; one or two cracks that run far with the grain
    dent = 0.014 * (quiet(sw / 3.5, ww / 1.1, seed + 10) + 0.3)
    furrow = 0.045 * bump(ww / (0.5 * wide) + 0.52, 0.17) * eased(t, 0.06, 0.2)[:, None] * (1 - eased(t, 0.75, 0.95))[:, None]
    lines = np.zeros_like(sw)
    for k in range(cracks):
        at, first = (0.24 - 0.5 * k) * wide * 0.5 + 0.10 * quiet(sw / 5.0, 0, seed + 14 + k) + 0.02 * quiet(sw / 0.5, 0, seed + 24 + k), rng.uniform(0.15, 0.4) * long
        lines += 0.11 * bump(ww - at, 0.040) * eased(sw, first, first + 1.5) * (1 - eased(sw, first + 0.3 * long, first + 0.42 * long))
    outer = eased(b.axes[2], -0.1 * thick, 0.15 * thick)[None, None, :]
    b.deeper((dent[:, :, None] + furrow[:, :, None] + lines[:, :, None] * outer).astype(np.float32))
    # the spongy ends
    far = long if tip != "point" else 99.0
    end = np.maximum(bump(b.axes[0] + 0.1, 1.1), 0.9 * bump(b.axes[0] - far, 1.0 if tip == "broken" else 0.8))[:, None, None] * np.ones(b.shape, np.float32)
    count = int(300 * wide / 2)
    b.bored(b.skin_near(end**2, count, rng), 0.024 + 0.040 * rng.uniform(0, 1, count) ** 2.5)
    if tip == "broken":                                        # the broken face: a hard shell round a sponge
        face = np.broadcast_to((s > long - 1.2) & (q < 0.72), b.shape) & (np.abs(b.d) < 0.06)
        b.bored(b.skin_near(face + 1e-6, 130, rng), rng.uniform(0.05, 0.11, 130))
    if mended is not None:                                     # broken through, the two halves a little out of line
        line = s - mended - 0.45 * quiet(w / 0.4, h / 0.8, seed + 20) - 0.5 * w / wide
        b.deeper(np.broadcast_to(0.5 * bump(line, 0.045), b.shape).astype(np.float32))
        b.d = b.d + (0.05 * eased(line, 0, 0.05)).astype(np.float32)
    across = 0.21 * wide
    for at in holes:                                           # drilled by hand: not quite round, a worn lip
        for way in (-1, 1):
            r = np.sqrt((s - at - way * 0.07 * rng.uniform(-1, 1)) ** 2 + (w - float(np.interp(at, b.axes[0], side)) - way * across) ** 2)
            lip = 0.155 + 0.07 * eased(h, 0.28 * thick, 0.55 * thick)
            b.d = np.maximum(b.d, np.broadcast_to(lip - r, b.shape))
            b.cavity = np.maximum(b.cavity, np.broadcast_to(0.20 * np.clip(1.9 - r / 0.17, 0, 1), b.shape).astype(np.float32))
    p, faces = b.mesh()
    raw = eased(p[:, 0], long - 1.0, long - 0.3) if tip == "broken" else np.zeros(len(p))
    marks = {"cavity": np.clip(b.read(b.cavity, p) / 0.14, 0, 1), "end": b.read(end, p), "raw": raw}
    return p, faces, marks, lambda u: np.interp(u, b.axes[0], half), lambda u: np.interp(u, b.axes[0], deep), lambda u: np.interp(u, b.axes[0], side), across


def vertebra(seed, wide=6.0, blade=4.4, broken="", step=STEP):
    """A vertebra of the back: x to the side, y outward, z up; its foot goes 0.5 below y 0, into the leather. ONE long narrow blade that points
    down and lies over the next one like a roof tile; TWO wings outward and a little up, each with one smooth knob; smooth plates between them.
    `wide` over both wings; `broken`: "spine", "left" or "right": what has broken off."""
    rng = np.random.default_rng(seed)
    half = wide / 2
    b = Block((-half - 0.5, -0.55, -blade - 0.2), (half + 0.5, 2.9, 1.7), step)
    p = b.places().astype(np.float32)
    off = lambda far: rng.uniform(-far, far, 3)  # noqa: E731
    lean = rng.uniform(-0.10, 0.10)
    d = np.sqrt((np.maximum(np.abs(p - np.float32((0, 0.05, -0.05))) - np.float32((0.62, 0.55, 0.55)), 0) ** 2).sum(-1)) - 0.25
    tip = np.array((lean, 2.08, -blade + 0.55)) + off(0.05)
    crest = lambda a, c, ra, rc: capsule(p, a, c, ra, rc, (2.0, 1, 1))  # noqa: E731
    d = joined_softly(d, crest((0, 0.95, 0.35), (0.4 * lean, 1.60, -1.3), 0.72, 0.62), 0.35)                       # the blade: high and thin, a ridge on top
    d = joined_softly(d, crest((0.4 * lean, 1.60, -1.3), tip, 0.62, 0.40), 0.25)
    for way, name in ((1, "left"), (-1, "right")):
        d = joined_softly(d, capsule(p, (way * 0.15, 0.82, 0.05), (way * 1.05, 0.72, 0.22), 0.44, 0.40, (1, 1.15, 0.75)), 0.35)                    # the smooth plate
        root, end = np.array((way * 0.95, 0.72, 0.25)), np.array((way * (half - 0.40), 1.16, 0.74)) + off(0.10)
        if broken == name:
            end = root + 0.50 * (end - root)
        d = joined_softly(d, capsule(p, root, end, 0.38, 0.30, (1, 1.1, 1)), 0.28)
        if broken != name:
            d = joined_softly(d, capsule(p, end - (way * 0.05, 0, 0.05), end + (way * 0.05, 0, 0.05), 0.40, 0.41, (1, 1.1, 1)), 0.30)
        else:
            d = np.maximum(d, np.where(p[..., 0] * way > 0.7, (p - end) @ unit(end - root) + 0.12 * quiet3(p / 0.16, seed + 5) + 0.15 * quiet3(p / 0.45, seed + 6), -9.0) * 0.7)
        d = cut_softly(d, 0.30 - np.sqrt(((p - np.float32((way * 0.95, 0.75, -0.62))) ** 2).sum(-1)), 0.2)                                    # the notch the nerve ran through
    if broken == "spine":
        stop = np.float32((0.5 * lean, 1.75, -2.1))
        d = np.maximum(d, np.where(p[..., 2] < -1.0, (p - stop) @ unit((0, 0.25, -1.0)) + 0.12 * quiet3(p / 0.16, seed + 5) + 0.2 * quiet3(p / 0.5, seed + 6), -9.0) * 0.7)
    b.d = d.astype(np.float32)
    b.deeper(0.020 * (quiet3(p / 1.3, seed + 1) + 0.25) + 0.008 * quiet3(p / 0.5, seed + 2))
    knobs = np.array([(way * (half - 0.35), 1.18, 0.76) for way in (1, -1)] + [tip])
    near = np.exp(-(np.min([((p - k) ** 2).sum(-1) for k in np.float32(knobs)], axis=0) / 0.50**2))
    count = 210
    b.bored(b.skin_near(near**1.5 + 0.004, count, rng), 0.022 + 0.034 * rng.uniform(0, 1, count) ** 2.5)
    points, faces = b.mesh()
    marks = {"cavity": np.clip(b.read(b.cavity, points) / 0.14, 0, 1), "end": np.clip(b.read(near, points), 0, 1), "raw": np.zeros(len(points))}
    return points, faces, marks


# what lies on what -----------------------------------------------------------------------------------------------------------------------


def tree_of(p, faces):
    return BVHTree.FromPolygons(np.asarray(p).tolist(), np.asarray(faces).tolist())


class Ground:
    """Several nets as one thing to lie on."""

    def __init__(self, *trees):
        self.trees = list(trees)

    def height(self, at, out, above=4.0, below=3.0):
        """How far over `at`, in the direction `out`, the topmost surface lies; `-below` where there is none."""
        best = -below
        start = Vector(np.asarray(at, float) + np.asarray(out) * above)
        for tree in self.trees:
            hit = tree.ray_cast(start, Vector(-np.asarray(out, float)), above + below)
            if hit[0] is not None:
                best = max(best, above - hit[3])
        return best


def taut(ground, a, b, out, radius, count=44, ends=(None, None), slack=0.0):
    """A string drawn tight from `a` to `b` over whatever stands between them on the side `out`: a line of points, its middle `radius`
    over what it touches. `ends`: how high each end is (None: on the ground there, and a little into it)."""
    a, b, out = np.asarray(a, float), np.asarray(b, float), unit(out)
    t = np.linspace(0, 1, count)
    base = a + np.outer(t, b - a)
    h = np.array([ground.height(p, out) for p in base]) + radius
    h[0] = ends[0] if ends[0] is not None else h[0] - radius - 0.15
    h[-1] = ends[1] if ends[1] is not None else h[-1] - radius - 0.15
    x = t * np.linalg.norm(b - a)
    keep = []                                       # the upper hull: where a tight string touches
    for i in range(count):
        while len(keep) > 1 and (h[keep[-1]] - h[keep[-2]]) * (x[i] - x[keep[-2]]) <= (h[i] - h[keep[-2]]) * (x[keep[-1]] - x[keep[-2]]):
            keep.pop()
        keep.append(i)
    y = np.interp(x, x[keep], h[keep])
    y = y - slack * np.sin(np.pi * t)
    line = base + np.outer(y, out)
    line = line[np.concatenate([[True], np.linalg.norm(np.diff(line, axis=0), axis=1) > 1e-4])]
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
    even = np.linspace(0, run[-1], max(int(run[-1] / 0.055), 8))
    line = np.stack([np.interp(even, run, line[:, k]) for k in range(3)], 1)
    for _ in range(2):                              # a string bends round an edge, it has no corner
        line[1:-1] = 0.25 * line[:-2] + 0.5 * line[1:-1] + 0.25 * line[2:]
    return line


SINEW, WIRE = 0.080, 0.050


def sinew(line, radius=SINEW, seed=0):
    """Two strands twisted together, a little uneven."""
    rng = np.random.default_rng(seed)
    thick = radius * (1 + 0.10 * np.interp(np.arange(len(line)), np.arange(0, len(line) + 9, 9), rng.uniform(-1, 1, len(np.arange(0, len(line) + 9, 9)))))
    return cl.rope(line, thick, 12, twist=2 * np.pi / 0.85, strands=2, deep=0.20, start=rng.uniform(0, 3))


def knot(at, out, along, size, radius, seed):
    """A real overhand knot drawn together, lying on `at`."""
    rng = np.random.default_rng(seed)
    a = np.linspace(0, 2 * np.pi, 84)
    out, along = unit(out), unit(along - unit(out) * float(np.dot(along, unit(out))))
    beside = np.cross(out, along)
    x, y, z = np.sin(a) + 2 * np.sin(2 * a), np.cos(a) - 2 * np.cos(2 * a), -np.sin(3 * a)
    k = size / 3.0
    line = at + np.outer(x * k * rng.uniform(0.95, 1.2), along) + np.outer(y * k * rng.uniform(0.7, 0.85), beside) + np.outer(z * radius * 1.05 + radius * 1.7, out)
    return cl.rope(line, radius, 10, twist=2 * np.pi / 0.85, strands=2, deep=0.20)


def tail(ground, at, way, out, long, radius, seed):
    """The loose end of a tie: it lies on what is under it, lifts a little and ends in three or four loose fibres."""
    rng = np.random.default_rng(seed)
    out = unit(out)
    way = unit(way - out * float(np.dot(way, out)))
    beside = np.cross(out, way)
    s = np.linspace(0, long, max(int(long / 0.07), 6))
    bow = rng.uniform(-0.5, 0.5)
    line = at + np.outer(s, way) + np.outer(bow * s**2 / long, beside)
    h = np.array([ground.height(p, out) for p in line])
    h = np.where(h < -1.5, np.nan, h)
    h = np.interp(s, s[~np.isnan(h)], h[~np.isnan(h)]) if (~np.isnan(h)).any() else 0 * s
    h = np.maximum(h, h[0] - 0.5 * s)
    lift = h + radius * 1.1 + rng.uniform(0.05, 0.22) * (s / long) ** 2 + 0.22 * np.exp(-s / 0.15)
    line = line + np.outer(lift, out)
    made = [cl.rope(line, radius * (1 - 0.25 * s / long), 10, twist=2 * np.pi / 0.85, strands=2, deep=0.20)]
    for _ in range(4):
        d = unit(line[-1] - line[-3] + rng.normal(0, 0.06, 3))
        u = np.linspace(0, rng.uniform(0.25, 0.6), 6)
        made.append(cl.rope(line[-1] - d * 0.05 + np.outer(u, d) + np.outer(u**2, rng.normal(0, 0.6, 3)), radius * 0.32 * (1 - 0.6 * u / u[-1]), 4))
    return cl.joined(made)


class Way:
    """A line over the body with its directions: along it, across (up) and outward; a straight block is bent along it."""

    def __init__(self, p, out, across_up=None):
        self.p = np.asarray(p, float)
        self.run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(self.p, axis=0), axis=1))])
        self.along = unit(np.gradient(self.p, axis=0))
        self.out = unit(out - self.along * (out * self.along).sum(1, keepdims=True))
        self.up = np.cross(self.out, self.along)
        if across_up is not None and (self.up @ across_up).mean() < 0:
            self.up = -self.up

    def at(self, s, what="p"):
        v = getattr(self, what)
        q = np.stack([np.interp(s, self.run, v[:, k]) for k in range(3)], -1)
        if what == "p":                             # straight on before its beginning and after its end
            q = q + np.minimum(s, 0)[..., None] * self.along[0] + np.maximum(s - self.run[-1], 0)[..., None] * self.along[-1]
            return q
        return unit(q)

    def bent(self, q):
        q = np.asarray(q, float)
        return self.at(q[:, 0]) + self.at(q[:, 0], "up") * q[:, 1:2] + self.at(q[:, 0], "out") * q[:, 2:3]

    def turned(self, degrees):
        """Turned about itself: above 0 the upper edge goes in and the face looks upward."""
        a = np.radians(np.broadcast_to(degrees, len(self.p)))[:, None]
        self.out, self.up = unit(self.out * np.cos(a) + self.up * np.sin(a)), unit(self.up * np.cos(a) - self.out * np.sin(a))
        return self


def calm(v, turns):
    v = np.array(v, float)
    for _ in range(turns):
        v[1:-1] = 0.25 * v[:-2] + 0.5 * v[1:-1] + 0.25 * v[2:]
    return v


class Back:
    """The coat's trunk as the bones see it: its leather (`tree`) without the sleeves; `middle` its axis by height (`zs`)."""

    def __init__(self, tree, sleeves, zs, middle):
        self.tree, self.sleeves, self.zs, self.middle = tree, sleeves, zs, middle

    def point(self, turn, z):
        """Where the leather lies `turn` (radians) from the spine round to the left, at the height z."""
        mid = np.array((0, np.interp(z, self.zs, self.middle), z))
        way = np.array((np.sin(turn), np.cos(turn), 0))
        hit = self.tree.ray_cast(Vector(mid + way * 60), Vector(-way), 60)
        return np.array(hit[0]) if hit[0] is not None else None

    def spine(self, top, low):
        """The way down the spine: `p` from the top, out of the back."""
        zs = np.array([z for z in np.arange(top, low, -0.5) if all(self.point(a, z) is not None for a in (-0.16, 0, 0.16))])
        p = np.array([self.point(0.0, z) for z in zs])
        wide = np.array([np.mean([self.point(a, z)[1] for a in (-0.16, -0.08, 0, 0.08, 0.16)]) for z in zs])      # the furrow of the back is bridged
        p[:, 0], p[:, 1] = 0.0, calm(np.maximum(wide, p[:, 1]), 30)
        out = np.stack([0 * zs, np.gradient(p[:, 2]), -np.gradient(p[:, 1])], 1)
        return Way(p, out * np.sign(out[:, 1:2].mean()))

    def rib_way(self, side, z, start, reach, drop, rise=0.55):
        """A rib's way, one sickle: from `start` cm beside the spine at the height z a little up, its highest point close to the spine, then falling
        steadily, in all by `drop`, round to `reach` degrees."""
        turns = np.linspace(np.arcsin(start / 14.0), np.radians(reach), 70)
        t, top = np.linspace(0, 1, 70), 0.13
        high = np.where(t < top, rise * (1 - ((t - top) / top) ** 2), rise - (drop + rise) * np.clip((t - top) / (1 - top), 0, 1) ** 1.45)
        return self.way(side, turns, z + high)

    def way(self, side, turns, high):
        """A stiff flat thing's way round the trunk at the angles `turns` (from the spine, radians) and heights `high`: it bridges hollows."""
        count, t = len(turns), np.linspace(0, 1, len(turns))
        p = np.array([q if (q := self.point(side * a, h)) is not None else (np.nan,) * 3 for a, h in zip(turns, high, strict=True)])
        good = ~np.isnan(p[:, 0])
        p = np.stack([np.interp(t, t[good], p[good, k]) for k in range(3)], 1)
        mid = np.stack([0 * high, np.interp(high, self.zs, self.middle), high], 1)
        r = np.linalg.norm((p - mid)[:, :2], axis=1)
        flat = np.stack([np.sin(turns) * r, np.cos(turns) * r], 1)
        keep, sense = [], np.sign(turns[-1] - turns[0])                    # seen from above: the outline a tape would take
        for i in range(count):
            while len(keep) > 1:
                a, b = flat[keep[-1]] - flat[keep[-2]], flat[i] - flat[keep[-2]]
                if (a[0] * b[1] - a[1] * b[0]) * sense < 0:
                    break
                keep.pop()
            keep.append(i)
        q = np.stack([np.interp(t, t[keep], flat[keep, k]) for k in range(2)], 1)
        q = calm(0.75 * q + 0.25 * flat, 25)
        line = np.stack([side * q[:, 0], q[:, 1] + mid[:, 1], high], 1)
        way = unit(np.stack([side * np.sin(turns), np.cos(turns), 0 * turns], 1))
        under, over = (np.array([v if (v := self.point(side * a, h)) is not None else (np.nan,) * 3 for a, h in zip(turns, high + dz, strict=True)]) for dz in (-2.5, 2.5))
        slope = ((over - under) * way).sum(1) / 5.0                     # how the body leans at this height
        slope = calm(np.interp(t, t[~np.isnan(slope)], slope[~np.isnan(slope)]), 40)
        return Way(line, unit(way - slope[:, None] * UP), UP)


# the whole -------------------------------------------------------------------------------------------------------------------------------

#: THE SEVEN PAIRS OF RIBS. Three reach round the flank and are seen from before, each ending at its own height, none near the lacing: how far round (left, right, degrees from the spine), fall, width, thickness, tip (left, right).
RIBS = (((47, 49), 6.0, 1.75, 0.66, ("sawn", "round")), ((67, 70), 9.5, 2.00, 0.72, ("round", "sawn")), ((139, 84), (12.5, 11.0), 2.15, 0.74, ("round", "broken")), ((88, 127), (11.5, 14.5), 2.20, 0.74, ("sawn", "broken")),
        ((125, 91), (11.5, 9.5), 2.15, 0.72, ("sawn", "round")), ((79, 86), 7.5, 2.00, 0.70, ("broken", "sawn")), ((62, 60), 3.6, 1.80, 0.64, ("round", "sawn")))
WINGS = (5.0, 7.0)                  # a vertebra from wing to wing, the uppermost and the lowest
#: THE FAN ON A SHOULDER: where along the cross bone (cm, back is above 0), direction (degrees from the side to the back), length, width, rise, tip
FAN = ((-3.4, 20, 12.5, 1.55, 0.30, "point"), (-0.9, 36, 17.0, 1.75, 0.34, "point"), (1.6, 53, 15.0, 1.65, 0.27, "broken"), (4.1, 71, 11.5, 1.5, 0.18, "point"))


class Kit:
    """All parts as they come: {name: points, faces, kind, marks, place}."""

    def __init__(self):
        self.parts, self.holes = {}, []             # `holes`: where a string goes into the leather

    def add(self, name, kind, points, faces, marks=None, place=None, closed=False):
        assert name not in self.parts, name
        faces = np.asarray(faces, int)
        self.parts[name] = {"kind": kind, "points": np.asarray(points, float), "faces": outward(np.asarray(points), faces) if closed else faces, "marks": marks, "place": place}


def tie(kit, name, ground, way, s, across, seed, side_off=0.0, half=1.0):
    """A rib tied down at `s`: three strands between its two holes with a knot on them, two from each hole over the edge into the leather."""
    rng = np.random.default_rng(seed)
    made = []
    out, up, along = (way.at(np.array([s]), k)[0] for k in ("out", "up", "along"))
    place = lambda ds, w: way.at(np.array([s + ds]))[0] + up * (w + side_off)  # noqa: E731
    for k, ds in enumerate((-0.085, 0.085, 0.0)):
        line = taut(ground, place(ds, -across), place(ds + rng.uniform(-0.05, 0.05), across), out, SINEW * (1.0 if k < 2 else 2.4), ends=(-0.1, -0.1))
        made.append(sinew(line, seed=seed + k))
    for edge in (-1, 1):
        for k, ds in enumerate((-0.09, 0.09)):
            hole = place(ds * 0.6, edge * across)
            far = place(ds * 2.2 + rng.uniform(-0.12, 0.12), edge * (half + 0.28 + 0.1 * rng.uniform()))
            line = taut(ground, hole, far, out, SINEW, ends=(-0.1, None))
            made.append(sinew(line, seed=seed + 5 + k))
            kit.holes.append((line[-1], out))
    at = place(0.0, 0.10 * rng.uniform(-1, 1))
    at = at + out * (ground.height(at, out) + SINEW * 2.6)
    made.append(knot(at, out, up + along * rng.uniform(-0.6, 0.6), 0.27, SINEW * 0.95, seed + 11))
    for k, turn in enumerate(rng.uniform(-0.6, 0.6, 2)):
        d = (1 if k else -1) * (along * np.cos(turn) + up * np.sin(turn)) - 0.35 * UP
        made.append(tail(ground, at - out * (SINEW * 2.2 + ground.height(at, out)) * 0 - out * SINEW * 2.0, d, out, rng.uniform(0.5, 1.3), SINEW * 0.9, seed + 12 + k))
    kit.add(name, "sinew", *cl.joined(made))


def laid_down(way, leather, half, deep):
    """A flat bone's way moved in or out: nowhere nearer the leather than the gap it should have, and on the whole just that far off."""
    long = float(way.run[-1])
    probe, gap = np.linspace(0.3, long - 0.3, 40), []
    for s in probe:
        base, o, u = (way.at(np.array([s]), k)[0] for k in ("p", "out", "up"))
        gap.append(min(-deep(s) * 0.9 - Ground(leather).height(base + u * w * half(s), o) for w in (-0.8, -0.4, 0, 0.4, 0.8)))
    gap = np.array(gap)
    move = calm(CLEAR - gap, 60)
    move = move + calm(np.maximum(0.16 - (gap + move), 0) * 1.4, 6)
    return Way(way.p + way.out * np.interp(way.run, probe, move)[:, None], way.out, UP)


def spine_and_ribs(kit, back, first, pitch, seed=600):
    """The vertebrae, the seven pairs and their ties. `first`: the first pair's height at the spine, `pitch` from pair to pair."""
    down = back.spine(first + 3.0, first - 6.0 * pitch - 6.0)
    bones, trees = {}, {}
    count = 2 * len(RIBS) - 1                       # every second one carries a pair of ribs
    broken = {5: "right", 8: "spine"}
    for k in range(count):
        z = first - 0.5 * k * pitch
        carries = k % 2 == 0
        rng = np.random.default_rng(seed + 40 * k)
        wide = (WINGS[0] + (WINGS[1] - WINGS[0]) * k / (count - 1)) * (1.0 if carries else 0.90) * rng.uniform(0.97, 1.04)
        p, faces, marks = vertebra(seed + 40 * k, wide, rng.uniform(4.1, 4.9) * pitch / 6.6, broken.get(k, ""))
        s = np.interp(-z, -down.p[:, 2], down.run)
        at, out, along = down.at(np.array([s]))[0], down.at(np.array([s]), "out")[0], down.at(np.array([s]), "along")[0]
        roll = np.radians(rng.uniform(-4, 4))
        x = np.array((1.0, 0, 0))
        up = -along
        x, up = x * np.cos(roll) + up * np.sin(roll), up * np.cos(roll) - x * np.sin(roll)
        world = at + (0.10 * rng.uniform(-1, 1), 0, 0) + np.outer(p[:, 0], x) + np.outer(p[:, 1] + 0.42, out) + np.outer(p[:, 2], up)
        bones[k] = (at, out, up, x, wide / 2)
        kit.add(f"vertebra_{k}", "bone", world, faces, marks, np.stack([p[:, 2] + 31.0 * k, p[:, 0], p[:, 1]], 1), closed=True)
        trees[f"vertebra_{k}"] = tree_of(world, faces)
    leather = back.tree
    for n, (reach, drop, wide, thick, tips) in enumerate(RIBS):
        for side, name in ((1, "left"), (-1, "right")):
            s_ = seed + 1000 + 50 * n + (0 if side > 0 else 25)
            rng = np.random.default_rng(s_)
            wide_ = wide * rng.uniform(0.95, 1.05)
            k = 2 * n
            at, out, up, x, half_wing = bones[k]
            way = back.rib_way(side, first - n * pitch + rng.uniform(-0.15, 0.25), half_wing - 1.25, reach[side < 0], np.broadcast_to(drop, 2)[int(side < 0)] + rng.uniform(-0.5, 0.5))
            way = way.turned(np.linspace(0, 9 + rng.uniform(-3, 3), len(way.p)))
            long = float(way.run[-1])
            holes = [long * v + rng.uniform(-0.4, 0.4) for v in ((0.27, 0.58, 0.91) if reach[side < 0] < 100 else (0.18, 0.42, 0.68, 0.93))]
            mended = long * 0.40 if (n, name) == (1, "left") else None
            p, faces, marks, half, deep, off, across = rib(long, wide_, thick, s_, holes, tips[side < 0], mended=mended, cracks=(1, 0, 2)[n % 3] * ((n + (side < 0)) % 2 == 0))
            way = laid_down(way, leather, half, deep)
            world = way.bent(p)
            kit.add(f"rib_{n}_{name}", "bone", world, faces, marks, p + (17.3 * s_ % 97, 0, 0), closed=True)
            own = tree_of(world, faces)
            ground = Ground(leather, back.sleeves, own)
            for i, s in enumerate(holes):
                tie(kit, f"tie_{n}_{name}_{i}", ground, way, s, across, s_ + 300 + 20 * i, float(off(s)), float(half(s)))
            if mended is not None:                  # old silver wire wound round the break, in the straight block, then bent with it
                turns = np.linspace(0, 2 * np.pi * 9, 9 * 40)
                s = mended - 0.62 + 1.24 * turns / turns[-1] + 0.03 * np.sin(turns * 0.37)
                line = np.stack([s, off(s) + np.cos(turns) * (half(s) + WIRE), np.sin(turns) * (deep(s) + WIRE)], 1)
                shape = 0.5 * 2.5
                line[:, 1] = off(s) + np.sign(np.cos(turns)) * np.abs(np.cos(turns)) ** (1 / shape) * (half(s) + 0.5 * WIRE)
                line[:, 2] = np.sign(np.sin(turns)) * np.abs(np.sin(turns)) ** (1 / shape) * (deep(s) + 0.5 * WIRE) + 0.03 * (np.sin(turns) > 0)
                kit.add(f"wire_{n}_{name}", "silver", *cl.rope(way.bent(line), WIRE, 8))
            # its head under the vertebra's wing, both bound down
            both = Ground(leather, own, trees[f"vertebra_{k}"])
            made, mid = [], half_wing - 0.95
            for j, dx in enumerate((-0.16, 0.0, 0.15, 0.03)):
                a = at + x * side * (mid + dx) + up * (1.55 + rng.uniform(-0.08, 0.08)) + x * (0.22 if j == 3 else 0)
                b = at + x * side * (mid + 0.03 + dx * (1 if j < 3 else -2)) - up * (1.25 + rng.uniform(-0.08, 0.08)) + x * (-0.25 if j == 3 else 0)
                line = taut(both, a, b, out, SINEW * (1 if j < 3 else 2.5), count=60)
                made.append(sinew(line, seed=s_ + 700 + j))
                kit.holes += [(line[0], out), (line[-1], out)]
            kit.add(f"head_tie_{n}_{name}", "sinew", *cl.joined(made))
    for k in range(1, count, 2):                    # the vertebrae between are bound by their own wings
        at, out, up, x, half_wing = bones[k]
        rng, made = np.random.default_rng(seed + 40 * k + 9), []
        for side in (1, -1):
            for dx in (-0.1, 0.09):
                a, b = at + x * side * (half_wing - 1.0 + dx) + up * 1.35, at + x * side * (half_wing - 0.95 + dx + rng.uniform(-0.1, 0.1)) - up * 0.45
                line = taut(Ground(leather, trees[f"vertebra_{k}"]), a, b, out, SINEW, count=50)
                made.append(sinew(line, seed=seed + 40 * k + 11))
                kit.holes += [(line[0], out), (line[-1], out)]
        kit.add(f"bound_{k}", "sinew", *cl.joined(made))


def fan(kit, body, ground, side=1, seed=3100):
    """Four short ribs on a cross bone over the linen of the shoulder, wired on; they point outward and back."""
    joint, mirror = body.at["upperarm_l"], np.array((side, 1.0, 1.0))
    name, own = ("left", 0) if side > 0 else ("right", 500)
    seed += own
    world = lambda p: np.asarray(p) * mirror  # noqa: E731
    high = lambda x, y: ground.height(world((x, y, joint[2] + 6.0)), UP, 12.0, 20.0) + joint[2] + 6.0  # noqa: E731
    # the cross bone lies from front to back over the shoulder, a little slanting
    ys = np.linspace(-5.0, 6.4, 24)
    bar = np.array([(joint[0] - 1.6 - 0.10 * y, joint[1] + 0.3 + y, 0.0) for y in ys])
    top = np.array([high(x, y) for x, y, _ in bar])
    hull = []
    for i in range(len(ys)):
        while len(hull) > 1 and (top[hull[-1]] - top[hull[-2]]) * (ys[i] - ys[hull[-2]]) <= (top[i] - top[hull[-2]]) * (ys[hull[-1]] - ys[hull[-2]]):
            hull.pop()
        hull.append(i)
    bar[:, 2] = calm(0.6 * np.interp(ys, ys[hull], top[hull]) + 0.4 * top, 6) + 0.33
    way = Way(world(bar), np.tile(UP, (len(ys), 1)))
    p, faces, marks, half, deep, off, _ = rib(float(way.run[-1]), 1.5, 0.72, seed, (), "sawn", taper=0.05, slat=True)
    kit.add(f"fan_bar_{name}", "bone", way.bent(p), faces, marks, p + (211.0 + own, 0, 0), closed=True)
    trees = [tree_of(way.bent(p), faces)]
    for j, (along, turn, long, wide, rise, tip) in enumerate(FAN):
        rng = np.random.default_rng(seed + 60 + 31 * j)
        turn, long = turn + rng.uniform(-5, 5), long * rng.uniform(0.92, 1.02)
        a = np.radians(turn)
        d, beside = np.array((np.cos(a), np.sin(a), 0)), np.array((-np.sin(a), np.cos(a), 0))
        foot = np.array([np.interp(along, ys, bar[:, k]) for k in range(3)])
        s = np.linspace(-2.1, long - 2.1, 40)
        line = foot + np.outer(s, d) + np.outer(0.016 * np.maximum(s, 0) ** 2 * (1 if j else 0.6), beside)
        line[:, 2] = foot[2] + 0.36 + 0.34 + rise * s - 0.016 * np.maximum(s, 0) ** 2
        low = np.array([high(x, y) for x, y, _ in line]) + 0.45
        line[:, 2] = calm(np.maximum(line[:, 2], np.where(s < 1.0, low, low - 0.1)), 12)
        fan_way = Way(world(line), np.tile(UP + 0.25 * world(d), (40, 1))).turned(rng.uniform(-10, 10))
        p, faces, marks, *_ = rib(float(fan_way.run[-1]), wide, 0.80, seed + 60 + 31 * j, (), tip, taper=0.40, head=0.22)
        q = fan_way.bent(p)
        kit.add(f"fan_{j}_{name}", "bone", q, faces, marks, p + (233.0 + 19 * j + own, 0, 0), closed=True)
        trees.append(tree_of(q, faces))
        # wired crosswise over the cross bone
        both = Ground(*ground.trees, trees[0], trees[-1])
        across = unit(np.array([np.interp(along + 0.5, ys, bar[:, k]) - np.interp(along - 0.5, ys, bar[:, k]) for k in range(3)]))
        made = []
        for way_ in (1, -1):
            for step in (-0.125, 0.0, 0.12):
                e = d * 0.72 + way_ * across * 1.12
                shift = unit(d - way_ * across) * step
                at = foot + (0, 0, 0.6)
                made.append(cl.rope(taut(both, world(at + e + shift + rng.normal(0, 0.03, 3)), world(at - e + shift + rng.normal(0, 0.03, 3)), UP, WIRE * (1 if way_ > 0 else 3.0), count=60), WIRE, 8))
        end = foot + d * 0.5 + across * 0.9                                  # the two ends twisted together and bent over
        end[2] = both.height(world(end), UP, 6, 6) + end[2] + 0.05
        u = np.linspace(0, 1, 26)[:, None]
        pig = end + u * (0.15, 0.35, 0.75) + np.sin(u * 2.4) * np.array((0.28, 0.1, -0.15)) - (0, 0, 0.1)
        made.append(cl.rope(world(pig), WIRE * 1.7, 12, twist=2 * np.pi / 0.45, strands=2, deep=0.28))
        kit.add(f"fan_wire_{j}_{name}", "silver", *cl.joined(made))
    both = Ground(*ground.trees, trees[0])
    made = []                                       # the cross bone itself is sewn through the linen to the leather
    for along in (-4.3, 0.45, 5.6):
        foot = np.array([np.interp(along, ys, bar[:, k]) for k in range(3)])
        for step in (-0.16, 0.0, 0.16):
            line = taut(both, world(foot + (-1.25, step * 1.4, 0)), world(foot + (1.25, step, 0)), UP, SINEW, count=50)
            made.append(sinew(line, seed=seed + 900 + int(10 * along) + int(20 * step)))
        made.append(knot(world(foot + (0.1, 0, 0.36 + SINEW * 1.6)), UP, world((1, 0.4, 0)), 0.26, SINEW * 0.95, seed + 950 + int(along)))
    kit.add(f"fan_ties_{name}", "sinew", *cl.joined(made))


# the linen -------------------------------------------------------------------------------------------------------------------------------

#: THE THREE LAYERS of a shoulder's linen, the lowest first: length from the neck outward, breadth from front to back, how far it is moved to the
#: back, turned (degrees), how many times narrower it is drawn together at the neck, and the tears from its outer edge: (place 0 to 1, how deep, cm).
LAYERS = ((31.0, 41.0, -2.2, 4.0, 1.75, ((0.07, 15), (0.16, 20), (0.25, 17), (0.35, 21), (0.44, 18), (0.53, 21), (0.63, 19), (0.73, 17), (0.82, 20), (0.92, 14))),
          (22.0, 36.0, -1.4, -7.0, 1.75, ((0.11, 9), (0.24, 14), (0.38, 11), (0.52, 15), (0.66, 11), (0.79, 13), (0.90, 9))),
          (13.5, 31.0, -1.8, 8.0, 1.80, ((0.20, 6), (0.38, 9), (0.60, 7), (0.82, 8))))
NET = 0.48


def torn(u, v, layer, seed, rough=1.0, table=None):
    """Which places of a layer are still there: `u` cm from front to back, `v` cm from the neck outward. Tears run with the threads and gape towards
    the edge; every strip ends at its own length."""
    long, broad, _, _, _, tears = (table or LAYERS)[layer]
    rng = np.random.default_rng(seed + layer)
    at = np.array([a for a, _ in tears]) * broad
    ends = rng.uniform(0.0, 0.36, len(at) + 1) * long
    strip = np.searchsorted(at, u)
    limit = long - ends[strip] - rough * (0.35 * quiet(u / 0.9, v / 9, seed + 20 + layer) + 0.15 * quiet(u / 0.25, v / 9, seed + 30 + layer)) - 0.35
    limit = limit * (1 - (0.42, 0.42, 0.25)[layer] * eased(u / broad, 0.80, 0.93) - 0.16 * (1 - eased(u / broad, 0.04, 0.18)))          # short beside the spine and before the throat
    here = v < limit
    for k, (place, (_, deep)) in enumerate(zip(at, tears, strict=True)):
        open_ = np.maximum(v - (long - deep), 0) / deep
        wide = (0.10 + 1.05 * open_**1.3 * rng.uniform(0.5, 1.4)) * (1.0 if rough else 0.6)
        middle = place + 0.25 * quiet(v / 4.0, 0, seed + 40 + 9 * layer + k)
        here &= ~((v > long - deep) & (np.abs(u - middle) < wide * (1 + 0.3 * rough * quiet(v / 0.5, 0, seed + 60 + k))))
    for edge, far in ((0, u), (1, broad - u)):      # front and back edge, ragged too, with two short tears
        here &= far > 0.3 + rough * (0.5 * quiet(v / 1.6, 0, seed + 70 + edge + 5 * layer) + 0.25 * quiet(v / 0.35, 0, seed + 80 + edge))
        for k in range(2):
            z = (0.35 + 0.33 * k + 0.1 * rng.uniform(-1, 1)) * long
            deep = rng.uniform(2.5, 5.5)
            here &= ~((far < deep) & (np.abs(v - z) < 0.1 + 0.35 * np.maximum(1 - far / deep, 0)))
    for _ in range(4 if rough else 0):              # moth holes, and where a thread was caught: only in the fine net, the coarse one would make them square
        a, b, r = rng.uniform(0.15, 0.85) * broad, rng.uniform(0.3, 0.8) * long, rng.uniform(0.15, 0.50)
        here &= np.hypot((u - a) * 1.5, (v - b) * 0.7) > r * (1 + 0.7 * quiet(u / 0.35, v / 0.5, seed + 90) + 0.4 * quiet(u / 0.12, v / 0.15, seed + 91))
    return here


def in_one_piece(faces, count):
    """Of a torn sheet's faces only those of its largest piece: what a tear has cut off has fallen off."""
    label = np.arange(count)
    while True:                                     # every point takes the lowest number it is joined to
        low = label[faces].min(1)
        new = label.copy()
        for k in range(4):
            np.minimum.at(new, faces[:, k], low)
        new = new[new]
        if (new == label).all():
            break
        label = new
    piece = label[faces[:, 0]]
    return faces[piece == np.bincount(piece).argmax()]


def finer(p, faces, flat, levels=2):
    """A fallen sheet divided again and again, its places in the cloth with it (Blender's subdivision)."""
    import bpy

    mesh = bpy.data.meshes.new("sheet")
    mesh.from_pydata(np.asarray(p).tolist(), [], np.asarray(faces).tolist())
    thing = bpy.data.objects.new("sheet", mesh)
    bpy.context.scene.collection.objects.link(thing)
    for k in range(2):
        mesh.attributes.new(f"flat{k}", "FLOAT", "POINT").data.foreach_set("value", flat[:, k].astype(np.float32))
    mod = thing.modifiers.new("fine", "SUBSURF")
    mod.levels = mod.render_levels = levels
    seen = thing.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    q = np.zeros(len(seen.vertices) * 3)
    seen.vertices.foreach_get("co", q)
    f = np.zeros(len(seen.polygons) * 4, int)
    seen.polygons.foreach_get("vertices", f)
    got = []
    for k in range(2):
        v = np.zeros(len(seen.vertices))
        seen.attributes[f"flat{k}"].data.foreach_get("value", v)
        got.append(v)
    bpy.data.objects.remove(thing)
    return q.reshape(-1, 3), f.reshape(-1, 4), np.stack(got, 1)


def threads(kit, name, p, faces, normals, seed, often=2.6, most=0.6):
    """The loose threads along every edge of torn linen: short, few, and hanging."""
    e = np.sort(np.vstack([faces[:, [i, (i + 1) % 4]] for i in range(4)]), 1)
    e, which, times = np.unique(e, axis=0, return_index=True, return_counts=True)
    rim = times == 1
    owner = faces[which[rim] % len(faces)]
    a = p[e[rim]].mean(1)
    normal, off = normals[e[rim][:, 0]], unit(a - p[owner].mean(1))
    long_ = np.linalg.norm(p[e[rim][:, 0]] - p[e[rim][:, 1]], axis=1)
    rng = np.random.default_rng(seed)
    pick = rng.choice(len(a), int(often * long_.sum()), p=long_ / long_.sum())
    made, count, points, u = [], 0, [], np.linspace(0, 1, 6)
    for i in pick:
        far = min(rng.exponential(0.16) + 0.08, most)
        d = unit(off[i] + rng.normal(0, 0.25, 3) + (0, 0, -0.5))
        bend = rng.normal(0, 0.35, 3) * far + np.array((0, 0, -0.7)) * far
        line = a[i] - d * 0.05 + np.outer(u * far, d) + np.outer(u**2, bend) + np.outer(np.sin(u * 7 + i) * 0.06 * far * u, normal[i])
        q, f = cl.rope(line, 0.020 * (1 - 0.35 * u), 4)
        points.append(q)
        made.append(f + count)
        count += len(q)
    if points:
        kit.add(name, "thread", np.vstack(points), np.vstack(made))
