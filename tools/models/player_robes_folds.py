"""The folds of the worn coat: the net that fell is made twice as fine, and folds are laid into it where a heavy coat has them.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_robes_folds.py --
    B <work folder> <bodies' folder> <Sex>_<which> [from=_k] [tag=_m]

WHY: the net that falls has a point every 0.7 to 1.2 cm, and wool of its stiffness makes no fold smaller than five centimetres in it: the
coat looked like felt. A worn coat shows where it is drawn: short lines from the armpit towards the breast, creases in the bend of the
elbow, slack that stands on the sash, and gathers that begin under the sash and die away before the hem.

HOW: `finer` splits every face in four (Catmull and Clark's rule) and keeps every grid a grid, so all that is laid on the coat by rows and
columns still fits. `creases` lays each fold as a ridge with a hollow on its lee side along a line of (row, column), its length, height and
breadth set by a seed, no two alike. (Letting the finer net settle for 36 more frames of cloth was tried, 2026-12-31: 200 s a body, and
the heavy folds broke up into the crumples of thin linen. The folds as they are laid look like wool.) Lengths are centimetres, front -Y, left +X.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_clothes as pc  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_robes as pr  # noqa: E402
from player_robes_laid import Sheet, eased, trunk, back_of, unit  # noqa: E402

CLOSED = {"trousers": ("ring", "left", "right"), "coat": ("ring", "sleeve_left", "sleeve_right")}
OPEN = {"trousers": (), "coat": ("front", "back", *pr.TAILS)}


# ------------------------------------------------------------------ a finer net


def finer(points, faces, grids, closed, values=None):
    """Every quad in four: (points, faces, grids, values). `grids` are arrays of point numbers, `closed` the names of those that run round."""
    points, faces = np.asarray(points, float), np.asarray(faces)
    n = len(points)
    sides = np.stack([faces, np.roll(faces, -1, 1)], -1).reshape(-1, 2)
    edges, back = np.unique(np.sort(sides, 1), axis=0, return_inverse=True)
    back = back.reshape(-1, 4)
    middle = points[faces].mean(1)
    many = np.bincount(back.ravel(), minlength=len(edges))
    both = np.zeros((len(edges), 3))
    np.add.at(both, back.ravel(), np.repeat(middle, 4, 0))
    half = points[edges].mean(1)
    rim = many < 2
    place = np.where(rim[:, None], half, 0.5 * half + 0.5 * both / np.maximum(many, 1)[:, None])
    around = np.zeros((n, 3))
    count = np.bincount(faces.ravel(), minlength=n)
    np.add.at(around, faces.ravel(), np.repeat(middle, 4, 0))
    mids, times = np.zeros((n, 3)), np.bincount(edges.ravel(), minlength=n)
    np.add.at(mids, edges.ravel(), np.repeat(half, 2, 0))
    k = np.maximum(count, 1)[:, None]
    new = (around / k + 2 * mids / np.maximum(times, 1)[:, None] + (k - 3) * points) / k
    at_rim, ends = np.zeros((n, 3)), np.zeros(n)
    np.add.at(at_rim, edges[rim].ravel(), np.repeat(half[rim], 2, 0))
    np.add.at(ends, edges[rim].ravel(), 1)
    new = np.where((ends > 0)[:, None], 0.5 * points + 0.5 * at_rim / np.maximum(ends, 1)[:, None], new)
    whole = np.vstack([new, place, middle])
    e, m = back + n, np.arange(len(faces)) + n + len(edges)
    split = np.concatenate([np.stack([faces[:, i], e[:, i], m, e[:, i - 1]], 1) for i in range(4)])
    number = {tuple(p): n + i for i, p in enumerate(edges.tolist())}
    centre = {tuple(sorted(q)): int(m[i]) for i, q in enumerate(faces.tolist())}
    out = {}
    for name, g in grids.items():
        g = np.asarray(g)
        if name in closed:
            g = np.column_stack([g, g[:, 0]])
        big = np.zeros((2 * g.shape[0] - 1, 2 * g.shape[1] - 1), int)
        big[::2, ::2] = g
        for (a, b), where in (((g[:, :-1], g[:, 1:]), (slice(None, None, 2), slice(1, None, 2))), ((g[:-1], g[1:]), (slice(1, None, 2), slice(None, None, 2)))):
            big[where] = np.array([number[tuple(sorted(q))] for q in zip(a.ravel().tolist(), b.ravel().tolist(), strict=True)]).reshape(a.shape)
        corners = np.stack([g[:-1, :-1], g[:-1, 1:], g[1:, 1:], g[1:, :-1]], -1)
        big[1::2, 1::2] = np.array([centre[tuple(sorted(q))] for q in corners.reshape(-1, 4).tolist()]).reshape(corners.shape[:2])
        out[name] = big[:, :-1] if name in closed else big
    if values is not None:
        values = np.concatenate([values, values[edges].mean(1), values[faces].mean(1)])
    return whole, split, out, values


def twice(told, piece):
    """A piece of what fell, twice as fine, under the same names."""
    grids = {k: told[f"{piece}_{k}"] for k in CLOSED[piece] + OPEN[piece]}
    p, faces, grids, grow = finer(told[piece], told[f"{piece}_faces"], grids, CLOSED[piece], told[f"{piece}_grow"])
    out = {piece: p, f"{piece}_faces": faces, f"{piece}_grow": grow} | {f"{piece}_{k}": g for k, g in grids.items()}
    for k in ("zs", "rows"):
        if f"{piece}_{k}" in told:
            old = told[f"{piece}_{k}"]
            out[f"{piece}_{k}"] = np.interp(np.arange(2 * len(old) - 1) / 2, np.arange(len(old)), old)
    if f"{piece}_tie" in told:
        out[f"{piece}_tie"] = 2 * told[f"{piece}_tie"]
    if f"{piece}_waist" in told:
        out[f"{piece}_waist"] = told[f"{piece}_waist"]
    return out


# ------------------------------------------------------------------ folds


def profile(x, lean):
    """A fold across: round on top, steeper on its lee side, with a hollow there."""
    x = np.where(x * lean > 0, x * 1.45, x * 0.85)
    return np.exp(-x ** 2) - 0.42 * np.exp(-((x * np.sign(lean) - 1.75) / 0.85) ** 2) - 0.12 * np.exp(-((x * np.sign(lean) + 2.2) / 1.1) ** 2)


class Creases:
    """Folds laid one after another on a surface; `out` is how far each point has been moved along its way outward."""

    def __init__(self, points, normals, seed):
        self.p, self.n, self.r = points, normals, np.random.default_rng(seed)
        self.out = np.zeros(len(points))
        self.count = 0

    def lay(self, sheet, path, high, wide, begin=0.25, end=0.45):
        """One fold along `path` (row, column of `sheet`), `high` cm at its highest and `wide` cm broad (from, to). It rises over the first
        `begin` of its length and dies away over the last `end`."""
        path, r = np.asarray(path, float), self.r
        t = np.linspace(0, 1, 60)
        rc = np.column_stack([np.interp(t, np.linspace(0, 1, len(path)), path[:, k]) for k in (0, 1)])
        for _ in range(6):
            rc[1:-1] = 0.25 * rc[:-2] + 0.5 * rc[1:-1] + 0.25 * rc[2:]
        line, out = sheet.at(rc[:, 0], rc[:, 1])
        ahead = unit(np.gradient(line, axis=0))
        side = unit(np.cross(ahead, out))
        bend = r.uniform(-0.5, 0.5) * np.sin(np.pi * t) + 0.25 * np.sin(2 * np.pi * (t * r.uniform(0.8, 1.6) + r.uniform()))
        line = line + side * bend[:, None]
        near = np.nonzero(((self.p > line.min(0) - 6) & (self.p < line.max(0) + 6)).all(1))[0]
        far = np.linalg.norm(self.p[near][:, None] - line[None], axis=2)
        k = far.argmin(1)
        off = ((self.p[near] - line[k]) * side[k]).sum(1)
        past = np.abs(((self.p[near] - line[k]) * ahead[k]).sum(1)) * ((k == 0) | (k == 59))
        w = np.interp(t, (0, 1), wide)[k] * (1 + 0.18 * np.sin(2 * np.pi * (t[k] * 1.7 + r.uniform())))
        h = high * eased(t, 0, begin) * (1 - eased(t, 1 - end, 1.0)) * (1 + 0.22 * np.sin(2 * np.pi * (t * 1.3 + r.uniform())))
        same = np.clip((self.n[near] * out[k]).sum(1) * 1.6 - 0.3, 0, 1)            # not on the sleeve beside the trunk
        self.out[near] += h[k] * profile(off / w, r.choice((-1, 1)) * 1.0) * same * np.exp(-(past / 0.6) ** 2)
        self.count += 1


def round_sheet(p, n, grid):
    """A grid that runs round, laid three times side by side, so that a path may cross its seam: the middle one begins at column `count`."""
    return Sheet(p, n, np.column_stack([grid, grid, grid]))


def creases(told, body, f, seed=1):
    """How far each point of the coat moves outward, and which way outward is there."""
    p = told["coat"]
    n = pb.normals_of(p, told["coat_faces"])
    c = Creases(p, n, seed)
    r = c.r
    jig = lambda a: r.uniform(-a, a)  # noqa: E731
    front, back, ring = Sheet(p, n, trunk(told)), Sheet(p, n, back_of(told)), round_sheet(p, n, told["coat_ring"])
    half, around = told["coat_front"].shape[1] // 2, told["coat_ring"].shape[1]
    for side in (1, -1):
        def at(*places, half=half, side=side):
            return [(f * (a + jig(0.35)), half + side * f * (b + jig(0.35))) for a, b in places]

        # drawn from the armpit towards the breast and the shoulder blade
        for a, high in ((((12.8, 15.3), (14.0, 12.4), (15.6, 9.2)), 0.46), (((14.8, 15.4), (17.0, 13.0), (19.4, 10.6)), 0.42), (((11.2, 15.6), (10.8, 12.8), (11.3, 10.4)), 0.36),
                           (((9.4, 15.2), (8.0, 12.6), (7.4, 9.8)), 0.30), (((17.5, 15.0), (20.0, 13.4), (22.0, 12.2)), 0.30)):
            c.lay(front, at(*a), 2.3 * high * r.uniform(0.75, 1.2), (1.05 * r.uniform(0.8, 1.25), 1.65 * r.uniform(0.8, 1.2)), 0.12, 0.65)
        for a, high in ((((12.9, 15.2), (14.6, 11.8), (16.8, 7.6)), 0.48), (((15.2, 15.4), (18.4, 12.2), (20.6, 9.6)), 0.42), (((11.0, 15.4), (9.4, 11.6), (8.6, 7.4)), 0.44), (((9.0, 14.6), (6.4, 11.8), (4.6, 8.0)), 0.36)):
            c.lay(back, at(*a), 2.1 * high * r.uniform(0.75, 1.2), (1.05 * r.uniform(0.8, 1.25), 1.70 * r.uniform(0.8, 1.2)), 0.12, 0.60)
    # slack that stands on the sash: gathers that rise from it, and soft creases that lie over it
    turn = r.uniform(0, 3)
    while turn < 71:
        if r.uniform() < 0.8:
            long = r.uniform(3.0, 9.5)
            c.lay(ring, [(0.2 * f, around + f * turn), (0.55 * long * f, around + f * (turn + jig(0.7))), (long * f, around + f * (turn + jig(1.6)))], r.uniform(0.45, 0.85), (0.80, r.uniform(1.3, 2.1)), 0.10, 0.70)
        turn += r.uniform(2.6, 6.0)
    for turn, low, long in ((12.0, 3.0, 9.0), (20.0, 4.6, 8.0), (27.0, 2.4, 7.0), (44.0, 3.0, 8.5), (51.5, 4.9, 7.5), (57.0, 2.6, 9.0), (5.0, 2.2, 6.0), (66.0, 2.5, 6.0), (34.0, 4.0, 7.0)):
        lean = r.choice((-1, 1)) * r.uniform(0.5, 1.5)
        c.lay(ring, [(f * (low + jig(0.5)), around + f * (turn - long / 2)), (f * (low + 0.35 * lean + jig(0.3)), around + f * turn), (f * (low + lean), around + f * (turn + long / 2))], r.uniform(0.55, 0.90), (1.2, 1.6), 0.35, 0.40)
    # sleeves: a fan in the bend of the elbow, long slanting pulls above and below it
    for side, word in ((1, "left"), (-1, "right")):
        grid = told[f"coat_sleeve_{word}"]
        rows, count = grid.shape
        sheet, middle = round_sheet(p, n, grid), p[grid].mean(1)
        joints = [body.at[k] * (side, 1, 1) for k in ("upperarm_l", "lowerarm_l", "hand_l")]
        elbow = int(np.linalg.norm(middle - joints[1], axis=1).argmin())
        inward = unit(0.5 * (joints[0] + joints[2]) - joints[1])
        inner = count + int(((p[grid[elbow]] - middle[elbow]) @ inward).argmax())
        for k in np.array((-3.4, -2.0, -0.8, 0.5, 1.9, 3.2)) + r.uniform(-0.35, 0.35, 6):
            reach, fan = count * r.uniform(0.17, 0.30), 0.55 * k + jig(0.5)
            path = [(elbow + f * (k + fan) + jig(1), inner - reach), (elbow + f * k, inner + jig(2)), (elbow + f * (k + fan) + jig(1), inner + reach * r.uniform(0.7, 1.1))]
            c.lay(sheet, path, r.uniform(0.34, 0.58), (0.65, 0.8), 0.40, 0.42)
        for start, end, turn, wind in ((3.5, 11.0, 0.42, 0.20), (5.0, 12.5, 0.75, -0.17), (2.5, 9.0, 0.10, 0.16), (17.5, 23.5, 0.30, -0.18), (18.5, 24.5, 0.62, 0.16), (16.5, 22.0, 0.90, 0.13)):
            a = count * (1 + turn + jig(0.06))
            c.lay(sheet, [(f * (start + jig(0.6)), a), (f * 0.5 * (start + end), a + 0.5 * wind * count + jig(2)), (f * (end + jig(0.8)), a + wind * count)], r.uniform(0.26, 0.46), (0.8, 1.1), 0.30, 0.50)
    # tails: three to five gathers that begin under the sash and die away before the hem
    for name, starts in (("front_left", (3.2, 7.4, 10.1, 15.0)), ("back_left", (2.6, 5.6, 10.4, 13.2, 16.2)), ("back_right", (1.9, 6.8, 9.2, 14.6)), ("front_right", (4.1, 8.8, 14.2))):
        sheet, down = Sheet(p, n, told[f"coat_{name}"]), 26 * f
        for a in starts:
            long, drift = r.uniform(0.42, 0.84), jig(1.3)
            c.lay(sheet, [(0.15 * f, f * a), (0.3 * long * down, f * (a + 0.4 * drift + jig(0.3))), (0.65 * long * down, f * (a + 0.8 * drift + jig(0.4))), (long * down, f * (a + drift))], r.uniform(0.42, 0.80), (0.75, r.uniform(1.5, 2.3)), 0.10, 0.65)
    out = c.out
    print(f"## {c.count} folds, out from {out.min():.2f} to {out.max():.2f} cm", flush=True)
    return out, n


def calm(values, faces, rounds):
    """Values at the points of a net, each drawn halfway to the mean of its neighbours."""
    sides = np.unique(np.sort(np.vstack([faces[:, [k, (k + 1) % 4]] for k in range(4)]), 1), axis=0)
    many = np.maximum(np.bincount(sides.ravel(), minlength=len(values)), 1)[:, None]
    for _ in range(rounds):
        more = np.zeros_like(values)
        np.add.at(more, sides[:, 0], values[sides[:, 1]])
        np.add.at(more, sides[:, 1], values[sides[:, 0]])
        values = 0.5 * values + 0.5 * more / many
    return values


def unsnagged(p, faces, far=0.6, times=2.5):
    """The fallen net with every single stray point back between its neighbours: one that lies `far` from their middle, and `times` as far as any of
    them lies from its own. The fall leaves a few that caught on the skin; twice as fine, each is a pit a finger wide."""
    p, count = p.copy(), 0
    sides = np.unique(np.sort(np.vstack([faces[:, [k, (k + 1) % 4]] for k in range(4)]), 1), axis=0)
    both = np.vstack([sides, sides[:, ::-1]])
    many = np.maximum(np.bincount(both[:, 0], minlength=len(p)), 1)
    for _ in range(3):
        middle = np.column_stack([np.bincount(both[:, 0], p[both[:, 1], k], len(p)) for k in range(3)]) / many[:, None]
        off = np.linalg.norm(p - middle, axis=1)
        # a neighbour of a stray lies off by the stray's share alone: a quarter of it, so it is no stray itself
        near = np.zeros(len(p))
        np.maximum.at(near, both[:, 0], off[both[:, 1]])
        stray = (off > far) & (off > times * near) & (many == 4)
        p[stray], count = middle[stray], count + int(stray.sum())
    return p, count


def main(words):
    from mathutils.bvhtree import BVHTree

    options = dict(w.split("=", 1) for w in words if "=" in w)
    work, bodies, name = (w for w in words if "=" not in w)
    work = pathlib.Path(work)
    old = np.load(work / f"robe_{name}{options.get('from', '_k')}.npz")
    old = {k: old[k] for k in old.files}
    sex, which = name.split("_", 1)
    body = pb.Body(pathlib.Path(bodies), sex, which)
    f = 2 * int(old["fine"])
    old["coat"], strays = unsnagged(old["coat"], old["coat_faces"])
    print(f"## {strays} stray points laid back", flush=True)
    told = twice(old, "trousers") | twice(old, "coat") | {"fine": f}
    out, normals = creases(told, body, f)
    tree = BVHTree.FromPolygons(body.corners.tolist(), body.faces.tolist())
    p = told["coat"]
    moved = pc.pushed(p + normals * np.clip(out, -0.4, None)[:, None], tree, 0.2) - p
    told["coat"] = p + calm(moved, told["coat_faces"], 2)                          # a hollow the skin pushed out again is no pit in the cloth
    np.savez_compressed(work / f"robe_{name}{options.get('tag', '_m')}.npz", **told)


if __name__ == "__main__" and "--" in sys.argv:
    main(sys.argv[sys.argv.index("--") + 1:])
