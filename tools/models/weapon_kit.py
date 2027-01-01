"""The kit the player's weapons are put together from: blades, bars, turned pieces, grips, and what makes one game model of them.

A PART IS ONE SURFACE COMPUTED TWICE: fine (about half a millimetre between two points, with every engraved line and every nick
in it) and light (what the game draws). `Weapon.made` bakes the fine one onto the light one, so a sword of 7,000 triangles shows
the relief of a million. A recipe (`weapon_recipes.py`) names parts and measures and nothing else.

HOW A WEAPON LIES: centimetres, zero in the middle of the right hand's grip, +Z to the tip or the head, the edge along X, the
flat to -Y and +Y. So its row in `WeaponMeshes.csv` needs no turn and the scale 1.

THE PICTURES of one weapon: `colour`, `normal` (green points down, as Unreal wants it) and `orm` (occlusion, roughness, metal).
Runs inside Blender 5.3.1; the ornament's numbers come from `ornament.py`.
"""

from __future__ import annotations

import math

import blender_kit as kit
import bpy
import numpy as np
import ornament as orn
from field import spline

MASKS = ("cut", "gold", "deep", "blood", "tint")
FINE = 0.055                    # cm between two points of the fine surface
ROWS, ROUND = 0.6, 1.4          # how close the light surface's lines lie, against the recipes' `every` and `sides`
APART = 90.0                    # cm between two parts while they are baked, so that no ray meets a neighbour


def smooth(low, high, x):
    t = np.clip((np.asarray(x, float) - low) / (high - low), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def along(values, x):
    """A value that changes along a part: a number, a function, or pairs (place, value) with a smooth line through them."""
    if callable(values):
        return np.asarray(values(np.asarray(x, float)), float)
    if np.ndim(values) == 0:
        return np.full(np.shape(x), float(values))
    pairs = np.asarray(values, float)
    if len(pairs) < 3:
        return np.interp(x, pairs[:, 0], pairs[:, 1])
    # monotone cubic (Fritsch and Carlson): it never swings past a given value, so a width given as 0 stays 0
    p, v = pairs[:, 0], pairs[:, 1]
    h, d = np.diff(p), np.diff(v) / np.diff(p)
    m = np.concatenate(([d[0]], np.where(d[:-1] * d[1:] > 0, 2 * d[:-1] * d[1:] / np.where(np.abs(d[:-1] + d[1:]) < 1e-12, 1, d[:-1] + d[1:]), 0.0), [d[-1]]))
    x = np.clip(x, p[0], p[-1])
    k = np.clip(np.searchsorted(p, x, side="right") - 1, 0, len(h) - 1)
    t = (x - p[k]) / h[k]
    return (2 * t**3 - 3 * t**2 + 1) * v[k] + (t**3 - 2 * t**2 + t) * h[k] * m[k] + (-2 * t**3 + 3 * t**2) * v[k + 1] + (t**3 - t**2) * h[k] * m[k + 1]


def steps(low, high, every, extra=()):
    """Places from `low` to `high`, about `every` apart, with the ones that must be hit among them."""
    must = np.unique(np.clip(np.concatenate(([low, high], np.asarray(extra, float).ravel())), low, high))
    out = [must[:1]]
    for a, b in zip(must[:-1], must[1:], strict=True):
        if b - a > 1e-6:
            out.append(np.linspace(a, b, max(1, math.ceil((b - a) / every - 1e-6)) + 1)[1:])
    return np.concatenate(out)


def cloud(x, seed, size):
    """Smooth chance along a line, about -1 to 1."""
    rng = np.random.default_rng(seed)
    x = np.asarray(x, float) / size
    k = np.floor(x).astype(int)
    t = x - k
    table = rng.uniform(-1, 1, 4096)
    t = t * t * (3 - 2 * t)
    return table[k % 4096] * (1 - t) + table[(k + 1) % 4096] * t


# surfaces ------------------------------------------------------------------------------------------------------------


def normals(grid, closed):
    down = np.gradient(grid, axis=0)
    if closed:
        around = np.roll(grid, -1, 1) - np.roll(grid, 1, 1)
    else:
        around = np.gradient(grid, axis=1)
    n = np.cross(around, down)
    n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-9)
    return n * outward(grid)


def outward(grid):
    """1 or -1: which way the faces of a closed grid must turn. Its volume says so."""
    a, b, d = grid[:-1], np.roll(grid, -1, 1)[:-1], grid[1:]
    c = np.roll(grid, -1, 1)[1:]
    middle = grid.mean((0, 1))
    volume = (np.cross(b - middle, c - middle) * (a - middle)).sum() + (np.cross(c - middle, d - middle) * (a - middle)).sum()
    return 1.0 if volume > 0 else -1.0


def raw_mesh(name, corners, faces, uv=None):
    """A mesh out of arrays; `faces` is (n, 3) or (n, 4). Quicker than `from_pydata`, which a million faces need."""
    mesh = bpy.data.meshes.new(name)
    n, k = faces.shape
    mesh.vertices.add(len(corners))
    mesh.vertices.foreach_set("co", np.asarray(corners, np.float32).ravel())
    mesh.loops.add(n * k)
    mesh.loops.foreach_set("vertex_index", faces.astype(np.int32).ravel())
    mesh.polygons.add(n)
    mesh.polygons.foreach_set("loop_start", np.arange(0, n * k, k, dtype=np.int32))
    if uv is not None:
        mesh.uv_layers.new(name="UVMap").uv.foreach_set("vector", np.asarray(uv, np.float32).ravel())
    mesh.update(calc_edges=True)
    mesh.polygons.foreach_set("use_smooth", np.ones(n, bool))
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(thing)
    return thing


class Part:
    """One surface: `fine` and `light` are grids (rows, columns, 3) whose columns run round and close.

    `masks` belong to the fine one: `cut` ground bright, `gold`, `deep` sunk and dirty, `blood`, `tint` darker or lighter.
    `seams` are the light columns where its skin is cut open; `long` the longest piece of skin (cm).
    """

    def __init__(self, name, look, fine, light, masks=None, relief=None, seams=(0,), long=36.0, sharp=50.0):
        if relief is not None:
            fine = fine + normals(fine, True) * relief[..., None]
        self.name, self.look, self.fine, self.light = name, look, fine, light
        self.masks, self.seams, self.long, self.sharp = masks or {}, sorted(set(seams)), long, sharp

    def moved(self, by=(0, 0, 0), turn=None, mirror=None, name=None):
        """The same part at another place: `turn` is a 3 x 3 matrix, `mirror` the axis it is mirrored along."""
        def go(grid):
            grid = grid.copy()
            if mirror is not None:
                grid[..., mirror] *= -1
            if turn is not None:
                grid = grid @ np.asarray(turn, float).T
            return grid + np.asarray(by, float)

        out = Part(name or self.name, self.look, go(self.fine), go(self.light), self.masks, None, self.seams, self.long, self.sharp)
        return out

    def light_faces(self):
        """The light surface as corners, three-sided faces, and pieces of skin: (faces, their places in cm)."""
        grid = self.light
        rows, cols = grid.shape[:2]
        index = np.arange(rows * cols).reshape(rows, cols)
        for r in (0, rows - 1):                                      # an end that is one point is one corner
            if np.ptp(grid[r], axis=0).max() < 1e-4:
                index[r] = index[r, 0]
        way = outward(grid)
        pieces = []
        length = np.linalg.norm(np.diff(grid, axis=0), axis=2).max(1)
        s = np.concatenate(([0.0], np.cumsum(length)))
        blocks = max(1, math.ceil(s[-1] / self.long))
        borders = [0] + [int(np.argmin(np.abs(s - s[-1] * k / blocks))) for k in range(1, blocks)] + [rows - 1]
        for c0, c1 in zip(self.seams, [*self.seams[1:], self.seams[0] + cols], strict=True):
            columns = np.arange(c0, c1 + 1)
            strip = grid[:, columns % cols]
            v = np.concatenate((np.zeros((rows, 1)), np.cumsum(np.linalg.norm(np.diff(strip, axis=1), axis=2), axis=1)), axis=1)
            v -= v[:, -1:] / 2
            for r0, r1 in zip(borders[:-1], borders[1:], strict=True):
                if r1 <= r0:
                    continue
                r, c = (a.ravel() for a in np.meshgrid(np.arange(r0, r1), np.arange(len(columns) - 1), indexing="ij"))

                def at(rr, cc, columns=columns, v=v):
                    return index[rr, columns[cc] % cols], np.stack((s[rr], v[rr, cc]), -1)

                corner = [at(r, c), at(r, c + 1), at(r + 1, c + 1), at(r + 1, c)]
                faces = np.stack([k[0] for k in corner], 1)
                uv = np.stack([k[1] for k in corner], 1)
                if way < 0:
                    faces, uv = faces[:, ::-1], uv[:, ::-1]
                faces = np.concatenate((faces[:, [0, 1, 2]], faces[:, [0, 2, 3]]))
                uv = np.concatenate((uv[:, [0, 1, 2]], uv[:, [0, 2, 3]]))
                good = (faces[:, 0] != faces[:, 1]) & (faces[:, 1] != faces[:, 2]) & (faces[:, 0] != faces[:, 2])
                pieces.append((faces[good], uv[good]))
        return grid.reshape(-1, 3), pieces

    def fine_thing(self, shift=(0.0, 0.0, 0.0)):
        rows, cols = self.fine.shape[:2]
        r, c = (a.ravel() for a in np.meshgrid(np.arange(rows - 1), np.arange(cols), indexing="ij"))
        n = (c + 1) % cols
        faces = np.stack((r * cols + c, r * cols + n, (r + 1) * cols + n, (r + 1) * cols + c), 1)
        if outward(self.fine) < 0:
            faces = faces[:, ::-1]
        thing = raw_mesh(self.name, self.fine.reshape(-1, 3), faces)
        for mask in MASKS:
            if mask in self.masks:
                kit.paint(thing, mask, np.broadcast_to(self.masks[mask], (rows, cols)).ravel())
        thing.data.materials.append(surface(self.look, self.masks, shift))
        return thing


# parts ---------------------------------------------------------------------------------------------------------------


def stamp(field, x, y, middle=0.0, start=0.0, turn=False, size=1.0):
    """An ornament read at places on a part: height (cm), gold, sunk ground. `x` across, `y` along; `turn` for a band, which runs along its own x;
    `size` 0.5 draws it half as large."""
    x, y = (np.asarray(x, float) - middle) / size, (np.asarray(y, float) - start) / size
    if turn:
        x, y = y, x
    else:
        x = x + field.wide / 2
    inside = (x > 0) & (x < field.wide) & (y > 0) & (y < field.tall)
    rows, cols = np.clip(y / field.step - 0.5, 0, field.h.shape[0] - 1.01), np.clip(x / field.step - 0.5, 0, field.h.shape[1] - 1.01)
    return tuple(np.where(inside, orn.sample(a, rows, cols), 0.0) * k for a, k in ((field.h, 0.1 * size), (field.gold, 1.0), (field.ground, 1.0)))


def blade(name, look, low, high, left, right, thick, bevel=(1.0, 1.0), cut=(True, True), centre=0.0, grooves=(), detail=None, nicks=1.0, seed=1,
          every=2.2, extra=(), columns=(), square=False, blood=0.0, bright=0.42, long=36.0):
    """A blade from `low` to `high` along Z.

    `left`, `right`: how far each edge lies from the middle line `centre`; `thick`: half the thickness; `bevel`: how wide each side
    slopes to its edge; `cut`: whether an edge is ground or a blunt back. A groove is (place across, half width, depth, from, to).
    `detail(x, z, front)` answers more relief and masks. `square`: it ends in a straight edge instead of a point.
    """
    def widths(z, chipped=True):
        l, r = along(left, z), along(right, z)
        if nicks and chipped:
            for k, side in enumerate((0, 1)):
                if cut[side]:
                    chip = 0.17 * nicks * smooth(0.5, 0.95, cloud(z, seed + 7 * k, 0.30)) * smooth(0.0, 0.6, cloud(z, seed + 50 + k, 4.0)) + 0.03 * nicks * (1 + cloud(z, seed + 90 + k, 1.3))
                    if side:
                        r = np.maximum(r - chip * np.minimum(1, r), 0.0)
                    else:
                        l = np.maximum(l - chip * np.minimum(1, l), 0.0)
        return l, r

    dot = FINE * (1 + (high - low) / 150)                            # a long blade has fewer dots a centimetre in its pictures
    z_fine = np.linspace(low, high, math.ceil((high - low) / dot) + 1)
    z_light = steps(low, high, every * ROWS, extra)
    turn = np.gradient(along(centre, z_fine), z_fine) if np.ndim(centre) or callable(centre) else np.zeros(len(z_fine))

    def half(x, z, l, r):
        """The half thickness at `x` from the middle line, without grooves. A nick bites into the edge and leaves the slope behind it as it is."""
        t = along(thick, z)[:, None]
        sides = [np.maximum(x + l[:, None], 0) * 1.1 + 0.012, np.maximum(r[:, None] - x, 0) * 1.1 + 0.012]
        whole_l, whole_r = widths(z, False)
        for k, d in enumerate((x + whole_l[:, None], whole_r[:, None] - x)):
            wide = np.maximum(along(bevel[k], z)[:, None], 1e-3)
            d = np.maximum(d, 0.0)
            sides.append(t * np.minimum(d / wide, 1.0) if cut[k] else t * np.sqrt(np.clip(1 - (1 - np.minimum(d / 0.22, 1.0)) ** 2, 0, 1)))
        y = np.minimum.reduce(sides)
        if square:
            y = np.minimum(y, t * np.minimum((high - z)[:, None] / 1.1, 1.0))
        return np.maximum(y, 0.012)

    def groove(x, z):
        deep = np.zeros(np.broadcast_shapes(x.shape, (len(z), 1)))
        for at, wide, depth, a, b in grooves:
            w = np.maximum(along(wide, z), 1e-3)[:, None]
            fade = (smooth(a - 0.01, a + 2.0, z) * (1 - smooth(b - 5.0, b, z)))[:, None] if a > low else (1 - smooth(b - 5.0, b, z))[:, None]
            q = np.abs(x - along(at, z)[:, None]) / w
            deep = np.maximum(deep, depth * fade * np.sqrt(np.clip(1 - q * q, 0, 1)))
        return deep

    def place(x, y, z):
        c = along(centre, z)
        slope = np.interp(z, z_fine, turn)
        size = np.sqrt(1 + slope**2)
        return np.stack((c[:, None] + x / size[:, None], y, z[:, None] - x * (slope / size)[:, None]), -1)

    def light_columns(l, r):
        """Where the light surface has its lines: the edges, the bevels, the lips of the grooves, the middle."""
        back = np.maximum(0.2, along(thick, z_light) / 1.1)          # a blunt back rises at 45 degrees to the blade's thickness
        lines = [-l, np.minimum(-l + (along(bevel[0], z_light) if cut[0] else back), r), np.maximum(r - (along(bevel[1], z_light) if cut[1] else back), -l), r]
        for at, wide, *_ in grooves:
            a, w = along(at, z_light), along(wide, z_light)
            lines += [a - w, a, a + w]
        for one in columns:
            lines.append(along(one, z_light))
        lines = np.sort(np.clip(np.stack(lines, 1), -l[:, None], r[:, None]), axis=1)
        return lines

    l, r = widths(z_fine)
    count = int(np.clip(math.ceil((l + r).max() / dot), 24, 260))
    share = 0.5 - 0.5 * np.cos(np.pi * np.linspace(0, 1, count)) * 0.35 - 0.5 * (1 - 2 * np.linspace(0, 1, count)) * 0.65
    x = -l[:, None] + share[None, :] * (l + r)[:, None]
    y = half(x, z_fine, l, r)
    cutting = np.zeros_like(y)
    for k, d in enumerate((x + l[:, None], r[:, None] - x)):
        if cut[k]:
            reach = bright * (1 + 0.6 * cloud(z_fine, seed + 31 + k, 2.7))[:, None]
            cutting = np.maximum(cutting, 1 - smooth(0.35, 1.0, d / reach))
    if square:
        cutting = np.maximum(cutting, 1 - smooth(0.2, 0.6, np.broadcast_to((high - z_fine)[:, None], y.shape)))
    sunk = groove(x, z_fine)
    grids, masks = [], []
    for front in (True, False):
        more = detail(x, z_fine[:, None], front) if detail else {}
        gone = sunk + 0 * y
        height = np.maximum(y - gone + more.get("h", 0.0), 0.012)
        one = place(x, -height if front else height, z_fine)
        got = {"cut": cutting, "deep": np.clip(0.55 * gone / 0.12, 0, 0.55), "gold": np.zeros_like(y), "blood": blood * np.clip(gone / 0.06, 0, 1)}
        for key, value in more.items():
            if key != "h":
                got[key] = np.maximum(got.get(key, 0.0), value)
        grids.append(one if front else one[:, ::-1][:, 1:-1])
        masks.append({k: (np.broadcast_to(v, y.shape) if front else np.broadcast_to(v, y.shape)[:, ::-1][:, 1:-1]) for k, v in got.items()})
    fine = np.concatenate(grids, 1)
    painted = {k: np.concatenate((masks[0][k], masks[1][k]), 1) for k in masks[0]}
    l, r = widths(z_light)
    x = light_columns(l, r)
    y = np.maximum(half(x, z_light, l, r) - groove(x, z_light), 0.012)
    light = np.concatenate((place(x, -y, z_light), place(x, y, z_light)[:, ::-1][:, 1:-1]), 1)
    return Part(name, look, fine, light, painted, None, seams=(0, x.shape[1] - 1), long=long, sharp=42)


def plate(name, look, top, bottom, edge, root=None, thick=((0, 1.0), (1, 0.4)), bevel=2.0, detail=None, nicks=1.0, seed=1, every=1.6, rim=0.25, cut=True, bright=0.4, middle=0.0, rows=(), long=36.0):
    """A flat piece between four lines in the plane X Z: an axe's head, a wing, a crescent.

    `top` and `bottom` run from the haft to the cutting edge, `edge` from the bottom's end to the top's end, `root` (else straight) from the bottom's
    start to the top's; each is points (x, z) with a smooth line through them. `thick`: half the thickness, by share of the way to the edge.
    `bevel`: how far from the edge it begins to slope. `detail(at)` answers relief and masks; `at` holds `x`, `z`, `front`, `inward` (cm from the
    edge), `up` (cm along it from the bottom), `rim` (cm from top or bottom).
    """
    def line(points):
        points = np.asarray(points, float)
        dense = spline(np.column_stack((points[:, 0], 0 * points[:, 0], points[:, 1])), 500)[:, [0, 2]] if len(points) > 2 else np.linspace(points[0], points[-1], 500)
        run = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(dense, axis=0), axis=1))))
        return lambda q: np.stack([np.interp(q * run[-1], run, dense[:, k]) for k in range(2)], -1)

    t, b, e = line(top), line(bottom), line(edge)
    r = line(root if root is not None else (bottom[0], top[0]))
    ends = b(0.0), b(1.0), t(0.0), t(1.0)

    def sheet(u, v):
        u, v = np.asarray(u, float)[:, None, None], np.asarray(v, float)[None, :, None]
        flat = (1 - u) * (1 - v) * ends[0] + u * (1 - v) * ends[1] + (1 - u) * v * ends[2] + u * v * ends[3]
        return (1 - v) * b(u[:, 0, 0])[:, None] + v * t(u[:, 0, 0])[:, None] + (1 - u) * r(v[0, :, 0])[None] + u * e(v[0, :, 0])[None] - flat

    def far(at):
        """Of every place: how far it is to the edge and to the nearer of the two sides, and how far up it lies along its row."""
        to_edge = np.linalg.norm(np.diff(at, axis=0), axis=2)
        to_edge = np.concatenate((np.cumsum(to_edge[::-1], axis=0)[::-1], np.zeros((1, at.shape[1]))))
        across = np.concatenate((np.zeros((at.shape[0], 1)), np.cumsum(np.linalg.norm(np.diff(at, axis=1), axis=2), axis=1)), axis=1)
        return to_edge, np.minimum(across, across[:, -1:] - across), across

    def half(u, inward, side):
        y = along(thick, u)[:, None] * np.ones_like(inward)
        if cut:
            y = np.minimum(y * np.minimum(inward / bevel, 1.0), inward * 1.1 + 0.012)
        else:
            y = y * np.sqrt(np.clip(1 - (1 - np.minimum(inward / rim, 1)) ** 2, 0, 1))
        return np.maximum(y * np.sqrt(np.clip(1 - (1 - np.minimum(side / rim, 1)) ** 2, 0, 1)), 0.012)

    q = np.linspace(0, 1, 60)
    rough = sheet(q, q)
    deep, _, up = far(rough)
    long_u, long_v = deep[0].max(), up[:, -1].max()
    dot = FINE * (1 + long_v / 90)
    u, v = np.linspace(0, 1, max(20, math.ceil(long_u / dot))), np.linspace(0, 1, max(20, math.ceil(long_v / dot)))
    at = sheet(u, v)
    inward, side, up = far(at)
    y = half(u, inward, side)
    if nicks and cut:                                            # a nick is a bite out of the edge: the rows close to it draw back
        chip = 0.20 * nicks * smooth(0.5, 0.95, cloud(up[-1], seed, 0.35)) * smooth(0.0, 0.6, cloud(up[-1], seed + 50, 4.0)) + 0.035 * nicks * (1 + cloud(up[-1], seed + 90, 1.3))
        way = at[-1] - at[-2]
        way = way / np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9)
        at = at - (way * chip[:, None])[None] * (1 - smooth(0.0, 1.4, inward))[..., None]
    ground = np.zeros_like(y)
    if cut:
        ground = 1 - smooth(0.35, 1.0, inward / (bright * (1 + 0.6 * cloud(up[-1], seed + 31, 2.7)))[None])
    grids, masks = [], []
    for front in (True, False):
        more = dict(detail({"x": at[..., 0], "z": at[..., 1], "front": front, "inward": inward, "up": up, "rim": side}) if detail else {})
        height = np.maximum(y + more.pop("h", 0.0) * smooth(0.0, 0.3, np.minimum(inward if cut else side, side)), 0.012)
        one = np.stack((at[..., 0], middle + (-height if front else height), at[..., 1]), -1)
        got = {"cut": ground, "gold": 0 * y, "deep": 0 * y, "blood": 0 * y} | {k: np.broadcast_to(w, y.shape) for k, w in more.items()}
        grids.append(one if front else one[:, ::-1][:, 1:-1])
        masks.append(got if front else {k: w[:, ::-1][:, 1:-1] for k, w in got.items()})
    fine = np.concatenate(grids, 1)
    painted = {k: np.concatenate((masks[0][k], masks[1].get(k, 0 * grids[1][..., 0])), 1) for k in masks[0]}
    must = [1 - bevel / long_u, *rows] if cut else [1 - rim / long_u, 1 - 0.3 * rim / long_u, *rows]
    u_l = steps(0, 1, every * ROWS / long_u, must)
    v_l = steps(0, 1, every * ROWS / long_v, [0.3 * rim / long_v, 1.2 * rim / long_v, 1 - 0.3 * rim / long_v, 1 - 1.2 * rim / long_v])
    at = sheet(u_l, v_l)
    dense = sheet(np.linspace(0, 1, 200), v_l)
    d_in, *_ = far(dense)
    d_in = np.stack([np.interp(u_l, np.linspace(0, 1, 200), d_in[:, k]) for k in range(len(v_l))], 1)
    _, side, _ = far(at)
    y = half(u_l, d_in, side)
    light = np.concatenate((np.stack((at[..., 0], middle - y, at[..., 1]), -1), np.stack((at[..., 0], middle + y, at[..., 1]), -1)[:, ::-1][:, 1:-1]), 1)
    return Part(name, look, fine, light, painted, None, seams=(0, len(v_l) - 1), long=long, sharp=42)


def frames(line, flat=(0, 1, 0)):
    """Along a line in space: the way it goes and two directions across it, carried along without twisting. The second stays near `flat`."""
    way = np.gradient(line, axis=0)
    way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9)
    up, ups = np.asarray(flat, float), []
    for t in way:
        up = up - t * (up @ t)
        up = up / max(np.linalg.norm(up), 1e-9)
        ups.append(up)
    ups = np.array(ups)
    return way, np.cross(ups, way), ups


def bar(name, look, points, wide, deep, power=2.0, sides=14, every=0.8, ends=(0.5, 0.5), detail=None, flat=(0, 1, 0), curve=True, seams=None, long=36.0, follow=0.0, sharp=50.0, extra=()):
    """A bar along a line: `wide` is half its size across in the plane of the line, `deep` half its size along `flat`.

    Both may change along it (pairs of share 0 to 1 and value). `power` 2 is round, 6 nearly square. `ends`: over how many cm each end is
    rounded off, 0 for a flat cut. `detail(s, a, xyz)`: s along in cm, a round in cm from the middle of the front, answers `h` and masks.
    """
    points, every, sides = np.asarray(points, float), every * ROWS, 2 * round(sides * ROUND / 2)
    dense = spline(points, 400) if curve and len(points) > 2 else np.stack([np.interp(np.linspace(0, 1, 400), np.linspace(0, 1, len(points)), points[:, k]) for k in range(3)], 1)
    run = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(dense, axis=0), axis=1))))
    way, side, up = frames(dense, flat)

    def grid(s, t):
        q = s / run[-1]
        at, n, b = (np.stack([np.interp(s, run, one[:, k]) for k in range(3)], 1) for one in (dense, side, up))
        shut = np.ones(len(s))
        for size, d in ((ends[0], s), (ends[1], run[-1] - s)):
            if size:
                shut = np.minimum(shut, np.sqrt(np.clip(1 - (1 - np.minimum(d / size, 1)) ** 2, 0, 1)))
        w, d = along(wide, q) * shut, along(deep, q) * shut
        angle = 2 * np.pi * t
        c, k = np.cos(angle), np.sin(angle)
        c, k = np.sign(c) * np.abs(c) ** (2 / power), np.sign(k) * np.abs(k) ** (2 / power)
        # t = 0 is the middle of the front (-Y when `flat` is +Y)
        return at[:, None] + n[:, None] * (k * w[:, None])[..., None] - b[:, None] * (c * d[:, None])[..., None], w, d

    def shut_ends(s, points):
        parts = [points]
        if not ends[0]:
            parts.insert(0, np.broadcast_to(points[0].mean(0), points[:1].shape))
        if not ends[1]:
            parts.append(np.broadcast_to(points[-1].mean(0), points[:1].shape))
        return np.concatenate(parts)

    biggest = max(np.max(along(wide, np.linspace(0, 1, 99))), np.max(along(deep, np.linspace(0, 1, 99))))
    around = int(np.clip(2 * np.pi * biggest / FINE, 48, 320))
    s = np.linspace(0, run[-1], max(8, math.ceil(run[-1] / FINE)))
    t = np.arange(around) / around
    fine, w, d = grid(s, t)
    a = (((t + 0.5) % 1.0) - 0.5)[None, :] * (np.pi * (w + d))[:, None]
    more = detail(s[:, None], a, fine) if detail else {}
    height = np.broadcast_to(np.asarray(more.pop("h", 0.0), float), fine.shape[:2])
    if ends[0]:
        height = height * np.minimum(1, s / ends[0])[:, None]
    if ends[1]:
        height = height * np.minimum(1, (run[-1] - s) / ends[1])[:, None]
    fine = fine + normals(fine, True) * height[..., None]
    masks = {k: np.broadcast_to(v, fine.shape[:2]) for k, v in more.items()}
    if not ends[0]:
        masks = {k: np.concatenate((v[:1], v)) for k, v in masks.items()}
    if not ends[1]:
        masks = {k: np.concatenate((v, v[-1:])) for k, v in masks.items()}
    must = [float(share) * run[-1] for share in extra]
    for size, sign, start in ((ends[0], 1, 0.0), (ends[1], -1, run[-1])):
        if size:
            must += [start + sign * size * k for k in (0.12, 0.4, 1.0)]
    s_light = steps(0.0, run[-1], every, must)
    t_light = np.arange(sides) / sides
    light, *_ = grid(s_light, t_light)
    if follow:
        rows = np.clip(np.searchsorted(s, s_light), 0, len(s) - 1)
        cols = np.round(t_light * around).astype(int) % around
        light = light + normals(light, True) * (follow * height[np.ix_(rows, cols)])[..., None]
    return Part(name, look, shut_ends(s, fine), shut_ends(s_light, light), masks, None, seams=seams if seams is not None else (sides // 2,), long=long, sharp=sharp)


def turned(name, look, profile, at=(0, 0, 0), axis="z", squash=(1.0, 1.0), sides=20, detail=None, round_off=0.08, lobes=None, long=36.0, follow=0.0, sharp=50.0, soft=False):
    """A turned piece: `profile` is pairs (radius, place along the axis) from one end to the other. `squash`: its size across, along X and Y (with the
    axis z). `lobes(angle, place)` multiplies the radius. `soft` draws one smooth line through the pairs instead of corners. `detail(s, a, xyz)` as at `bar`, with `s` along the profile."""
    profile, sides = np.asarray(profile, float), 2 * round(sides * ROUND / 2)
    if soft:
        profile = spline(profile, 6 * len(profile))
        profile[:, 0] = np.maximum(profile[:, 0], 1e-5)
    if profile[0, 0] > 1e-3:
        profile = np.vstack(((1e-5, profile[0, 1]), profile))
    if profile[-1, 0] > 1e-3:
        profile = np.vstack((profile, (1e-5, profile[-1, 1])))
    run = np.concatenate(([0.0], np.cumsum(np.hypot(*np.diff(profile, axis=0).T))))
    s = np.linspace(0, run[-1], max(12, math.ceil(run[-1] / FINE)))
    r, z = np.interp(s, run, profile[:, 0]), np.interp(s, run, profile[:, 1])
    width = max(1, int(round_off / (s[1] - s[0])))
    if width > 1:                                       # its edges are not knives
        core = np.hanning(2 * width + 1)
        core /= core.sum()
        r, z = (np.convolve(np.pad(v, width, mode="reflect", reflect_type="odd"), core, "valid") for v in (r, z))
        r = np.maximum(r, 0)
        r[0] = r[-1] = 1e-5

    def lay(r, z, t):
        angle = 2 * np.pi * (t - 0.25)                 # 0 looks to -Y
        size = r[:, None] * (lobes(angle, z[:, None]) if lobes else np.ones((1, len(t))))
        out = np.stack((size * np.cos(angle) * squash[0], size * np.sin(angle) * squash[1], np.broadcast_to(z[:, None], size.shape)), -1)
        if axis == "y":
            out = np.stack((out[..., 0], -out[..., 2], out[..., 1]), -1)
        elif axis == "x":
            out = np.stack((out[..., 2], out[..., 1], -out[..., 0]), -1)
        return out + np.asarray(at, float)

    around = int(np.clip(2 * np.pi * r.max() / FINE, 48, 360))
    t = np.arange(around) / around
    fine = lay(r, z, t)
    a = (((t + 0.5) % 1.0) - 0.5)[None, :] * 2 * np.pi * r[:, None]
    more = detail(s[:, None], a, fine) if detail else {}
    height = np.broadcast_to(np.asarray(more.pop("h", 0.0), float), fine.shape[:2]) * np.minimum(1.0, r[:, None] / 0.2)
    fine = fine + normals(fine, True) * height[..., None]
    rows = np.unique(np.concatenate((run, [m for x, y in zip(run[:-1], run[1:], strict=True) for m in np.linspace(x, y, max(2, math.ceil((y - x) / 1.4 - 1e-6) + 1))])))
    t_light = np.arange(sides) / sides
    r_l, z_l = np.interp(rows, s, r), np.interp(rows, s, z)
    light = lay(r_l, z_l, t_light)
    if follow:
        at_rows, cols = np.clip(np.searchsorted(s, rows), 0, len(s) - 1), np.round(t_light * around).astype(int) % around
        light = light + normals(light, True) * (follow * height[np.ix_(at_rows, cols)])[..., None]
    return Part(name, look, fine, light, {k: np.broadcast_to(v, fine.shape[:2]) for k, v in more.items()}, None, seams=(sides // 2,), long=long, sharp=sharp)


def ring(name, look, at, radius, thick, axis="y", squash=1.0, sides=8, count=20, detail=None):
    """A closed ring round `at`; `radius` may be two numbers for an oval."""
    a = np.linspace(0, 2 * np.pi, 61)
    rx, rz = np.broadcast_to(radius, 2)
    flat = {"y": np.stack((rx * np.cos(a), 0 * a, rz * np.sin(a)), 1), "z": np.stack((rx * np.cos(a), rz * np.sin(a), 0 * a), 1), "x": np.stack((0 * a, rx * np.cos(a), rz * np.sin(a)), 1)}[axis]
    return bar(name, look, flat + np.asarray(at, float), thick, thick * squash, sides=sides, every=2 * np.pi * max(rx, rz) / count, ends=(0, 0), curve=False,
               flat={"y": (0, 1, 0), "z": (0, 0, 1), "x": (1, 0, 0)}[axis], detail=detail)


def grip(name, look, low, high, wide, deep, wound="leather", pitch=1.9, bumps=0.05, sides=16, every=1.2, seed=3, power=2.3):
    """What the hand holds, along Z: `wound` is `leather` (a strap that overlaps itself over a cord), `wire` (twisted wire), `cord`, or None."""
    def detail(s, a, xyz):
        turns = a / np.maximum(np.ptp(a, axis=1, keepdims=True), 1e-6)
        if wound == "leather":
            q = (s / pitch + turns + 0.04 * cloud(s, seed, 3.0)) % 1.0
            lap = 0.045 * (q**2.2) - 0.05 * (1 - smooth(0.0, 0.07, q))
            under = bumps * np.abs(np.sin(np.pi * (s / 0.62 + turns)))
            stitch = 0.03 * smooth(0.86, 0.9, q) * (1 - smooth(0.95, 0.99, q)) * smooth(0.0, 0.5, np.sin(2 * np.pi * a / 0.42))
            return {"h": lap + under + stitch, "deep": 0.9 * (1 - smooth(0.0, 0.10, q)), "tint": 0.25 * cloud(np.floor(s / pitch + turns), seed + 1, 1.0) + 0.3 * smooth(0.4, 1.0, q)}
        if wound in ("wire", "cord"):
            q = s / pitch + turns
            f = q % 1.0
            line = np.sqrt(np.clip(1 - (2 * f - 1) ** 2, 0, 1))
            twist = 0.75 + 0.25 * np.sin(2 * np.pi * (a / (1.4 * pitch) * np.where(np.floor(q) % 2, 1, -1) + 0.9 * f))
            return {"h": 0.42 * pitch * line * twist, "deep": 1 - smooth(0.05, 0.45, line)}
        return {}

    long = high - low
    return bar(name, look, [(0, 0, low), (0, 0, high)], along_share(wide, low, long), along_share(deep, low, long), power=power, sides=sides, every=every, ends=(0, 0), curve=False, detail=detail)


def along_share(values, low, long):
    """Pairs given at real places, as a bar wants them (shares of its length)."""
    return values if np.ndim(values) == 0 or callable(values) else [((p - low) / long, v) for p, v in values]


class Board(Part):
    """A shield's body: rows from the middle of its front over the rim to the middle of its back. `rows` are the two rows between which the rim lies.
    The front lies in the picture as it is seen, and the back, which few see, at half its size."""

    def __init__(self, *args, rows=(0, 0), **more):
        super().__init__(*args, **more)
        self.rows = rows

    def light_faces(self):
        points, pieces = super().light_faces()
        faces = np.concatenate([f for f, _ in pieces])
        cols = self.light.shape[1]
        row = faces // cols
        front, back = (row <= self.rows[0]).all(1), (row >= self.rows[1]).all(1)
        flat = points[:, [0, 2]]
        out = [(faces[front], flat[faces[front]]), (faces[back], 0.5 * flat[faces[back]])]
        rim = ~front & ~back
        column = (faces[rim] % cols)
        # the rim is a strip round the shield, cut in as many pieces as the skin is
        for start in np.unique(starts := column.min(1) * len(self.seams) // cols):
            here = starts == start
            which = faces[rim][here]
            c = which % cols
            wide = np.ptp(c, axis=1, keepdims=True) > 1
            c = np.where(wide & (c == 0), cols, c)
            run = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(self.light[self.rows[0], np.arange(cols + 1) % cols], axis=0), axis=1))))
            deep = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(self.light[:, 0], axis=0), axis=1))))
            out.append((which, np.stack((run[c], deep[which // cols]), -1)))
        return points, out


def board(name, look, outline, out, thick=1.4, detail=None, middle=(0.0, 0.0), every=2.4, around=72, seams=6, follow=0.0, step=0.11):
    """A shield's body. `outline`: its edge as places (x, z), a closed line with its corners given; `out(x, z)`: where the front lies along Y (the front
    looks to -Y). `detail(x, z, edge, front)`: relief (outward) and masks, `edge` being how far a place is from the outline."""
    outline, middle = np.asarray(outline, float), np.asarray(middle, float)
    closed = np.vstack((outline, outline[:1]))
    run = np.concatenate(([0.0], np.cumsum(np.hypot(*np.diff(closed, axis=0).T))))

    def at_edge(t):
        return np.stack([np.interp(t * run[-1], run, closed[:, k]) for k in range(2)], -1)

    def grid(u, t):
        flat = middle + u[:, None, None] * (at_edge(t) - middle)[None]
        front = np.stack((flat[..., 0], out(flat[..., 0], flat[..., 1]), flat[..., 1]), -1)
        return front, front[::-1] + np.array((0, thick, 0))

    reach = np.hypot(*(outline - middle).T).max()
    u, t = np.linspace(0, 1, math.ceil(reach / step)), np.arange(k := math.ceil(run[-1] / step)) / k
    front, back = grid(u, t)
    few_u, few_t = np.linspace(0, 1, max(8, len(u) // 7)), np.linspace(0, 1, 361)[:-1]
    flat = (middle + few_u[:, None, None] * (at_edge(few_t) - middle)[None]).reshape(-1, 2)
    line = at_edge(np.linspace(0, 1, 1500))
    far = np.min(np.hypot(flat[:, None, 0] - line[None, :, 0], flat[:, None, 1] - line[None, :, 1]), axis=1).reshape(len(few_u), -1)
    far = np.stack([np.interp(u, few_u, far[:, k]) for k in range(far.shape[1])], 1)
    far = np.stack([np.interp(t, few_t, row, period=1.0) for row in far])
    seen, unseen = (dict(detail(g[..., 0], g[..., 2], e, f)) if detail else {} for g, e, f in ((front, far, True), (back, far[::-1], False)))
    full = lambda one, key: np.broadcast_to(np.asarray(one.get(key, 0.0), float), far.shape)  # noqa: E731
    fine = np.concatenate((front, back))
    height = np.concatenate((full(seen, "h"), full(unseen, "h")))
    fine = fine + normals(fine, True) * height[..., None]
    masks = {key: np.concatenate((full(seen, key), full(unseen, key))) for key in {*seen, *unseen} - {"h"}}
    u_light = np.linspace(0, 1, max(4, math.ceil(reach / (every * ROWS))) + 1)
    t_light = np.unique(np.round(np.concatenate((np.arange(n := round(around * ROUND)) / n, run[:-1][corners(outline)] / run[-1])), 5))
    a, b = grid(u_light, t_light)
    light = np.concatenate((a, b))
    if follow:
        rows, cols = np.clip(np.searchsorted(u, u_light), 0, len(u) - 1), np.round(t_light * len(t)).astype(int) % len(t)
        light[: len(a)] += normals(light, True)[: len(a)] * (follow * height[: len(u)][np.ix_(rows, cols)])[..., None]
    cut = [round(len(t_light) * k / seams) for k in range(seams)]
    return Board(name, look, fine, light, masks, None, seams=cut, long=1e6, rows=(len(u_light) - 1, len(u_light)))


def corners(outline, least=20.0):
    """Which places of a closed line are corners, so that the light model keeps them."""
    before, after = outline - np.roll(outline, 1, axis=0), np.roll(outline, -1, axis=0) - outline
    turn = np.degrees(np.arctan2(before[:, 0] * after[:, 1] - before[:, 1] * after[:, 0], (before * after).sum(1)))
    return np.abs(turn) > least


# surfaces of the fine model -------------------------------------------------------------------------------------------

GOLD, PALE, IRON, STEEL, DIRT, RUST = (tuple(float(c) for c in getattr(orn, k)) for k in ("GOLD", "PALE", "IRON", "STEEL", "DIRT", "RUST"))
OLD_BLOOD = (0.030, 0.0042, 0.003)
#: base colour, metal, roughness, depth of hammer marks (cm), rust, and how much its edges are rubbed bright
METALS = {"blade": ((0.165, 0.160, 0.153), 0.50, 0.016, 0.85, 0.9), "iron": (IRON, orn.IRON_ROUGH, 0.045, 1.0, 0.9), "black": ((0.050, 0.047, 0.045), 0.58, 0.03, 0.6, 0.85),
          "gold": (GOLD, orn.GOLD_ROUGH, 0.012, 0.0, 0.3), "silver": ((0.42, 0.405, 0.375), 0.46, 0.008, 0.0, 0.4), "bronze": ((0.30, 0.155, 0.062), 0.54, 0.016, 0.0, 0.5)}
#: The edge a whetstone has just bared, the one bright place of a weapon.
BARED = (0.52, 0.515, 0.50)
#: dark, light, roughness, size of the grain (cm), its depth, how it is stretched along Z
SOFT = {"leather": ((0.014, 0.008, 0.005), (0.082, 0.042, 0.022), 0.62, 0.10, 0.012, 1.0), "red leather": ((0.026, 0.006, 0.004), (0.120, 0.026, 0.016), 0.6, 0.10, 0.012, 1.0),
        "wood": ((0.028, 0.014, 0.007), (0.120, 0.062, 0.030), 0.55, 0.16, 0.014, 0.06), "black wood": ((0.007, 0.006, 0.006), (0.034, 0.028, 0.025), 0.42, 0.16, 0.010, 0.06),
        "bone": ((0.15, 0.095, 0.045), (0.50, 0.42, 0.29), 0.5, 0.22, 0.012, 0.25), "horn": ((0.012, 0.009, 0.007), (0.15, 0.115, 0.075), 0.42, 0.12, 0.010, 0.12), "strap": ((0.008, 0.005, 0.004), (0.050, 0.027, 0.016), 0.66, 0.16, 0.022, 1.0),
        "linen": ((0.06, 0.047, 0.032), (0.26, 0.22, 0.165), 0.85, 0.08, 0.012, 1.0), "ember": ((0.006, 0.005, 0.005), (0.045, 0.040, 0.038), 0.8, 0.3, 0.03, 1.0),
        "glass": ((0.020, 0.018, 0.008), (0.075, 0.062, 0.028), 0.14, 1.5, 0.004, 1.0)}
#: What still glows in the cracks of a coal.
GLOWS = (0.95, 0.20, 0.022)


def times(colour, k):
    return tuple(c * k for c in colour)


class Nodes(kit.Nodes):
    """Every weapon has its own stains: its noise is read at another place of the same endless noise."""

    shift = (0.0, 0.0, 0.0)

    def place(self, scale=(1, 1, 1)):
        out = super().place(scale)
        out.node.inputs["Location"].default_value = self.shift
        return out


def surface(look, masks, shift=(0.0, 0.0, 0.0)):
    """The material of a fine part. It answers through `material["sockets"]` nothing; `Bake` finds its three results by the names of three nodes."""
    look, _, inlay = look.partition(":")                 # "blade:silver" has silver where its mask says gold
    n = Nodes(look)
    n.shift = shift
    metal_in, thin = ((0.44, 0.43, 0.40), (0.56, 0.55, 0.52)) if inlay == "silver" else (GOLD, PALE)
    mask = {name: n.layer(name) if name in masks else 0.0 for name in MASKS}
    geometry = n.tree.nodes.new("ShaderNodeNewGeometry").outputs["Normal"]
    bevel = n.tree.nodes.new("ShaderNodeBevel")
    bevel.samples = 6
    bevel.inputs["Radius"].default_value = 0.13
    dot = n.tree.nodes.new("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    n.put(dot.inputs[0], bevel.outputs[0])
    n.put(dot.inputs[1], geometry)
    corner = n.fit(n.math("SUBTRACT", 1.0, dot.outputs["Value"]), 0.012, 0.16)
    shade = n.tree.nodes.new("ShaderNodeAmbientOcclusion")
    shade.samples = 8
    shade.inputs["Distance"].default_value = 0.5
    hollow = n.fit(shade.outputs["AO"], 0.82, 0.35)
    big, mid = n.noise(5.5, 6, 0.62), n.noise(1.3, 6, 0.65)
    dirty = n.math("MAXIMUM", n.math("MULTIPLY", hollow, 0.9), mask["deep"])
    dirty = n.math("MULTIPLY", dirty, n.fit(mid, 0.2, 0.6, 0.55, 1.0), clamp=True)
    if look in METALS:
        base, rough0, hammer, rusty, rub = METALS[look]
        colour = n.mix(times(base, 0.55), times(base, 1.35), n.fit(big, 0.33, 0.68))
        colour = n.mix(colour, times(base, 0.45), n.fit(mid, 0.5, 0.75, 0.0, 0.8))
        pits = n.math("MULTIPLY", n.fit(n.cells(0.42, "F1"), 0.26, 0.06), n.fit(n.noise(3.4, 5, 0.65), 0.46, 0.62))
        colour = n.mix(colour, times(RUST, 0.6), n.math("MULTIPLY", pits, 0.75 if rusty else 0.0))
        lines = n.math("MULTIPLY", n.fit(n.noise(0.11, 2, 0.5, stretch=(1, 1, 0.045), twist=0.15), 0.63, 0.70), n.fit(n.noise(2.2, 3), 0.45, 0.6))
        lines = n.math("MAXIMUM", lines, n.math("MULTIPLY", n.fit(n.noise(0.10, 2, 0.5, stretch=(0.05, 1, 0.9), twist=0.2), 0.66, 0.72), n.fit(n.noise(3.1, 3), 0.5, 0.62)))
        colour = n.mix(colour, times(STEEL, 0.75), n.math("MULTIPLY", lines, 0.55))
        bright = PALE if look == "gold" else (0.50, 0.29, 0.13) if look == "bronze" else STEEL
        worn = n.math("MULTIPLY", corner, n.fit(mid, 0.36, 0.6, 0.25, rub))
        colour = n.mix(colour, bright, worn)
        cut = n.math("MULTIPLY", mask["cut"], n.fit(mid, 0.25, 0.5, 0.6, 1.0))
        colour = n.mix(colour, BARED, cut)
        gold = n.math("MULTIPLY", mask["gold"], n.fit(n.math("ADD", mid, n.math("MULTIPLY", corner, 0.12)), 0.70, 0.80, 1.0, 0.25), clamp=True)
        colour = n.mix(colour, n.mix(metal_in, thin, n.math("MAXIMUM", n.fit(big, 0.4, 0.8, 0.0, 0.5), worn)), gold)
        if mask["tint"]:
            colour = n.mix(colour, times(base, 0.35), mask["tint"])
        rust = n.math("MULTIPLY", n.fit(n.noise(2.6, 9, 0.72, twist=0.4), 0.52, 0.66), rusty)
        rust = n.math("MULTIPLY", rust, n.math("SUBTRACT", 1.0, n.math("MAXIMUM", cut, gold)), clamp=True)
        colour = n.mix(colour, n.mix(RUST, times(RUST, 0.45), n.fit(mid, 0.35, 0.65)), rust)
        dirt_share = n.math("MULTIPLY", dirty, n.math("SUBTRACT", 1.0, n.math("MULTIPLY", gold, 0.45)))
        colour = n.mix(colour, DIRT, dirt_share)
        metal = n.math("MULTIPLY", n.math("SUBTRACT", 1.0, n.math("MULTIPLY", rust, 0.85)), n.math("SUBTRACT", 1.0, n.math("MULTIPLY", dirt_share, 0.8)))
        rough = n.math("ADD", rough0, n.fit(mid, 0.3, 0.7, -0.09, 0.10))
        rough = n.math("ADD", rough, n.math("MULTIPLY", n.math("MAXIMUM", rust, dirt_share), 0.32))
        rough = n.math("SUBTRACT", rough, n.math("MULTIPLY", n.math("MAXIMUM", cut, worn), 0.13))
        bump = n.bump(n.noise(1.7, 1.5, 0.5), hammer * 2.2)
        bump = n.bump(n.noise(0.5, 8, 0.75, stretch=(5, 1, 0.35) if look == "blade" else (1, 1, 1)), 0.008, bump)
        bump = n.bump(n.math("SUBTRACT", 1.0, n.math("MAXIMUM", pits, n.math("MULTIPLY", lines, 0.3))), 0.022, bump)
        bump = n.bump(rust, 0.012, bump)
    else:
        dark, light, rough0, size, deep, stretch = SOFT[look]
        way = (1, 1, stretch)
        grain = n.noise(size * (4 if "wood" in look else 1), 7, 0.7, stretch=way, twist=0.6 if "wood" in look else 0.0)
        colour = n.mix(dark, light, n.fit(n.math("ADD", n.math("MULTIPLY", grain, 0.6), n.math("MULTIPLY", big, 0.4)), 0.36, 0.68))
        if mask["tint"]:
            colour = n.mix(colour, dark, n.math("MULTIPLY", mask["tint"], -1.0, clamp=True))
            colour = n.mix(colour, light, n.math("MULTIPLY", mask["tint"], 0.6, clamp=True))
        worn = n.math("MULTIPLY", corner, n.fit(mid, 0.35, 0.6, 0.2, 0.75))
        colour = n.mix(colour, times(light, 1.7 if look != "bone" else 1.15), worn)
        gold = mask["gold"]
        colour = n.mix(colour, n.mix(metal_in, thin, n.fit(big, 0.4, 0.8, 0.0, 0.5)), gold)
        if look == "bone":
            crack = n.fit(n.cells(1.5, stretch=(1, 1, 0.22)), 0.035, 0.0)
            colour = n.mix(colour, (0.035, 0.02, 0.01), n.math("MULTIPLY", crack, n.fit(mid, 0.4, 0.6)))
        colour = n.mix(colour, times(dark, 0.45), dirty) if look != "ember" else n.mix(colour, GLOWS, n.math("MULTIPLY", mask["deep"], n.fit(mid, 0.3, 0.55, 0.35, 1.0)))
        metal = n.math("MULTIPLY", gold, 1.0)
        rough = n.math("ADD", rough0, n.fit(mid, 0.3, 0.7, -0.08, 0.12))
        rough = n.math("SUBTRACT", rough, n.math("MULTIPLY", worn, 0.12))
        rough = n.math("SUBTRACT", rough, n.math("MULTIPLY", gold, 0.15))
        bump = n.bump(grain, deep * 2.0)
        bump = n.bump(n.fit(n.cells(size * 1.6, stretch=way), 0.0, 0.25), deep, bump) if look != "wood" else bump
    if mask["blood"]:
        wet = n.math("MULTIPLY", mask["blood"], n.fit(n.noise(1.6, 7, 0.7, stretch=(1, 1, 0.3)), 0.38, 0.55), clamp=True)
        colour = n.mix(colour, OLD_BLOOD, wet)
        metal = n.math("MULTIPLY", metal, n.math("SUBTRACT", 1.0, wet))
        rough = n.math("SUBTRACT", rough, n.math("MULTIPLY", wet, 0.08))
    n.set(Base_Color=colour, Metallic=metal, Roughness=rough, Normal=bump)
    join = n.tree.nodes.new("ShaderNodeCombineColor")
    for socket, value in zip(join.inputs, (shade.outputs["AO"], rough, metal), strict=True):
        n.put(socket, value)
    glow = n.tree.nodes.new("ShaderNodeEmission")
    glow.name = "glow"
    keep = n.tree.nodes.new("ShaderNodeMix")
    keep.name, keep.data_type = "which", "RGBA"
    n.put(keep.inputs[6], colour)
    n.put(keep.inputs[7], join.outputs[0])
    n.tree.links.new(keep.outputs[2], glow.inputs[0])
    return n.material


def bake_as(material, what):
    """Turns a fine part's material to what is baked: `colour`, `orm` or `normal`."""
    tree = material.node_tree
    skin = next(node for node in tree.nodes if node.type == "BSDF_PRINCIPLED")
    if what == "normal":
        tree.links.new(skin.outputs[0], next(node for node in tree.nodes if node.type == "OUTPUT_MATERIAL").inputs["Surface"])
    else:
        tree.nodes["which"].inputs[0].default_value = 0.0 if what == "colour" else 1.0
        tree.links.new(tree.nodes["glow"].outputs[0], next(node for node in tree.nodes if node.type == "OUTPUT_MATERIAL").inputs["Surface"])


# one model of the parts ----------------------------------------------------------------------------------------------


def packed(sizes, wide=1.0, high=1.0, gap=0.006):
    """Boxes (cm) laid in rows into a picture: their places and the scale. The largest scale at which all of them fit."""
    order = np.argsort(-sizes[:, 1])

    def fits(scale):
        x = y = gap
        row, places = 0.0, np.zeros((len(sizes), 2))
        for k in order:
            w, h = sizes[k] * scale
            if x + w + gap > wide:
                x, y, row = gap, y + row + gap, 0.0
            if x + w + gap > wide or y + h + gap > high:
                return None
            places[k] = x, y
            x, row = x + w + gap, max(row, h)
        return places

    low, top = 0.0, 1.0
    for _ in range(40):
        middle = (low + top) / 2
        low, top = (middle, top) if fits(middle) is not None else (low, middle)
    return fits(low), low


class Weapon:
    def __init__(self, name, parts, size=1024):
        self.name, self.parts, self.size = name, parts, size

    def twin_of(self, k):
        """The part whose skin this one wears: the first of its name. Only a part whose name ends in a star is one of many alike, `link 3*`."""
        name = self.parts[k].name
        return k if not name.endswith("*") else next(j for j, part in enumerate(self.parts) if part.name.endswith("*") and part.name.split()[0] == name.split()[0])

    def light_arrays(self, spread=0.0):
        corners, faces, uv, sharp, start, count = [], [], [], [], 0, []
        lie, twin = {}, []                                           # which pieces of skin a part has, and which it shares with an earlier one
        for k, part in enumerate(self.parts):
            if spread and self.twin_of(k) != k:
                continue
            at, pieces = part.light_faces()
            corners.append(at + (0, spread * k, 0))
            if (first := self.twin_of(k)) == k:
                lie[k] = range(len(uv), len(uv) + len(pieces))
            twin += lie[first]
            for f, places in pieces:
                faces.append(f + start)
                uv.append(places)
                count.append(len(f))
            sharp.append((start, start + len(at), part.sharp))
            start += len(at)
        low = np.array([u.reshape(-1, 2).min(0) for u in uv])
        sizes = np.array([np.ptp(u.reshape(-1, 2), axis=0) for u in uv])
        own, back = np.unique(twin, return_inverse=True)
        places, scale = packed(np.maximum(sizes[own], 0.02))
        places = places[back]
        uv = [(u - a) * scale + p for u, a, p in zip(uv, low, places, strict=True)]
        self.per_cm = scale * self.size
        return np.concatenate(corners), np.concatenate(faces), np.concatenate(uv), sharp

    def light_thing(self, spread=0.0):
        corners, faces, uv, _ = self.light_arrays(spread)
        used, faces2 = np.unique(faces, return_inverse=True)
        thing = raw_mesh(self.name, corners[used], faces2.reshape(-1, 3), uv)
        thing.data.set_sharp_from_angle(angle=math.radians(48))
        return thing

    def triangles(self):
        return sum(len(f) for part in self.parts for f, _ in part.light_faces()[1])

    def reach(self):
        z = np.concatenate([part.light[..., 2].ravel() for part in self.parts])
        return float(z.min()), float(z.max())

    def made(self, folder):
        """Bakes the three pictures and writes the light model: `folder/<name>_colour.png` and so on, `<name>.fbx`."""
        folder.mkdir(parents=True, exist_ok=True)
        kit.fresh_scene()
        kit.use_graphics_card(16)
        scene = bpy.context.scene
        scene.cycles.use_denoising = False
        scene.world = bpy.data.worlds.new("world")
        shift = np.random.default_rng([ord(c) for c in self.name]).uniform(-400, 400, 3)
        fine = []
        for k, part in enumerate(self.parts):
            if self.twin_of(k) == k:
                fine.append(part.fine_thing(tuple(shift)))
                fine[-1].location = (0, APART * k, 0)
        low = self.light_thing(APART)
        material = bpy.data.materials.new("bake")
        material.use_nodes = True
        node = material.node_tree.nodes.new("ShaderNodeTexImage")
        material.node_tree.nodes.active = node
        low.data.materials.append(material)
        bake = scene.render.bake
        bake.use_selected_to_active, bake.cage_extrusion, bake.max_ray_distance = True, 0.16, 0.42
        bake.margin, bake.margin_type = 10, "EXTEND"
        bake.normal_g = "NEG_Y"
        pictures = {}
        for what in ("colour", "orm", "normal"):
            image = bpy.data.images.new(what, self.size, self.size, alpha=False, float_buffer=True)
            image.colorspace_settings.name = "Non-Color"
            node.image = image
            for thing in fine:
                bake_as(thing.data.materials[0], what)
            bpy.ops.object.select_all(action="DESELECT")
            for thing in fine:
                thing.select_set(True)
            low.select_set(True)
            bpy.context.view_layer.objects.active = low
            bpy.ops.object.bake(type="NORMAL" if what == "normal" else "EMIT")
            pictures[what] = pixels(image)
        for thing in fine:
            bpy.data.objects.remove(thing)
        bpy.data.objects.remove(low)
        low = self.light_thing()                                     # put together again: how the parts shade each other
        low.data.materials.append(material)
        scene.cycles.samples = 64
        scene.world.light_settings.distance = 7.0
        image = bpy.data.images.new("shade", self.size, self.size, alpha=False, float_buffer=True)
        image.colorspace_settings.name = "Non-Color"
        node.image = image
        bake.use_selected_to_active = False
        bpy.ops.object.select_all(action="DESELECT")
        low.select_set(True)
        bpy.context.view_layer.objects.active = low
        bpy.ops.object.bake(type="AO")
        shade = pixels(image)[..., 0]
        pictures["orm"][..., 0] = np.clip(pictures["orm"][..., 0], 0, 1) ** 0.7 * np.clip(shade * 1.15, 0, 1)
        pictures["colour"] *= np.clip(0.45 + 0.6 * shade, 0, 1)[..., None]           # a little of it in the colour: the game's sky light barely shades metal
        for what, one in pictures.items():
            save(folder / f"{self.name}_{what}.png", one, what == "colour")
        low.data.materials.clear()
        low.data.materials.append(bpy.data.materials.new("Weapon"))
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{self.name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="FACE",
                                 use_tspace=False, apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE")
        low_, high = self.reach()
        print(f"WEAPON {self.name}: {self.triangles()} triangles, from {low_:.1f} to {high:.1f} cm, {self.per_cm:.0f} dots a cm", flush=True)


def pixels(image):
    out = np.empty(len(image.pixels), np.float32)
    image.pixels.foreach_get(out)
    return out.reshape(image.size[1], image.size[0], 4)[..., :3].copy()


def save(path, values, colour):
    """Writes a picture. `values` are linear; a colour is written as sRGB."""
    values = np.clip(values, 0, 1)
    if colour:
        values = np.where(values <= 0.0031308, values * 12.92, 1.055 * values ** (1 / 2.4) - 0.055)
    image = bpy.data.images.new("out", values.shape[1], values.shape[0], alpha=False)
    image.colorspace_settings.name = "Non-Color"
    image.pixels.foreach_set(np.concatenate((values, np.ones((*values.shape[:2], 1))), 2).astype(np.float32).ravel())
    image.filepath_raw, image.file_format = str(path), "PNG"
    image.save()
    bpy.data.images.remove(image)
