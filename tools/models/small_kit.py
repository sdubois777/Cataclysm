"""The kit the small pieces of gear are put together from: hoops, wires, cords, chains, stones, bones, and the surfaces they wear.

A small piece is never a mesh of the game. The player sees one picture of it, so a part here may have a hundred thousand points, and its colour
is worked out while the picture is taken. `small_pieces.py` holds the recipes.

THE MEASURE: a piece is about 10 units high whatever it is in life, a ring as well as an idol, so one kind of rust or gold fits all of them.
+Z is up, the eye stands at -Y. `Look` is a material's name in `surface`; a point's masks are `gold` (laid in), `deep` (dirt), `cut` (bare
metal), `tint` (-1 dark to 1 light) and `blood`. Runs inside Blender 5.3.1; real bones come from `human_bones.npz` (CC0, see `dead_bones.py`).
"""

from __future__ import annotations

import math

import blender_kit as kit
import bpy
import numpy as np
import ornament as orn
from field import Field, noise, spline

MASKS = ("gold", "deep", "cut", "tint", "blood")
TWO = 2 * math.pi


def unit(a):
    a = np.asarray(a, float)
    return a / np.maximum(np.linalg.norm(a, axis=-1, keepdims=True), 1e-12)


def turned(points, x=0.0, y=0.0, z=0.0, at=(0, 0, 0)):
    """Points turned about X, then Y, then Z (degrees), and moved."""
    from field import _rotation

    return np.asarray(points, float) @ _rotation((x, y, z)).T + np.asarray(at, float)


def mesh(name, look, points, faces, masks=None, sharp=None):
    """A thing out of points and four- or three-sided faces (the fourth is -1), with its masks and its material."""
    points, faces = np.asarray(points, np.float32).reshape(-1, 3), np.asarray(faces, np.int32)
    faces = np.c_[faces, np.full(len(faces), -1, np.int32)] if faces.shape[1] == 3 else faces
    four = faces[:, 3] >= 0
    count = np.where(four, 4, 3)
    data = bpy.data.meshes.new(name)
    data.vertices.add(len(points))
    data.vertices.foreach_set("co", points.ravel())
    data.loops.add(int(count.sum()))
    data.loops.foreach_set("vertex_index", faces[faces >= 0].ravel())
    data.polygons.add(len(faces))
    data.polygons.foreach_set("loop_start", np.concatenate(([0], np.cumsum(count)[:-1])).astype(np.int32))
    data.update(calc_edges=True)
    data.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
    if sharp:
        data.set_sharp_from_angle(angle=math.radians(sharp))
    thing = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(thing)
    masks = {k: v for k, v in (masks or {}).items() if v is not None}
    for key, value in masks.items():
        kit.paint(thing, key, np.broadcast_to(np.asarray(value, np.float32), (len(points),) if np.ndim(value) == 0 else np.shape(value)).ravel())
    if look:
        data.materials.append(surface(look, tuple(sorted(masks))))
    return thing


def grid_faces(n, m, around=False, closed=False):
    """The faces of n rows of m points; `around`: the last point of a row is beside the first; `closed`: the last row beside the first."""
    i, j = np.meshgrid(np.arange(n if closed else n - 1), np.arange(m if around else m - 1), indexing="ij")
    a, b = i * m + j, i * m + (j + 1) % m
    c, d = ((i + 1) % n) * m + (j + 1) % m, ((i + 1) % n) * m + j
    return np.stack((a, b, c, d), -1).reshape(-1, 4)


def even(line, gap, closed=False):
    """The same line with a point every `gap`."""
    line = np.asarray(line, float)
    if closed:
        line = np.vstack((line, line[:1]))
    run = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))))
    count = max(4, int(run[-1] / gap) + 1)
    at = np.linspace(0, run[-1], count + 1)[:-1] if closed else np.linspace(0, run[-1], count)
    return np.stack([np.interp(at, run, line[:, k]) for k in range(3)], 1)


def frames(line, up=None, closed=False):
    """Along, up and beside at every point of a line. Without `up` the frame rolls along without twisting."""
    if closed:
        along = unit(np.roll(line, -1, 0) - np.roll(line, 1, 0))
    else:
        along = unit(np.gradient(line, axis=0))
    if up is None:
        ups = np.empty_like(line)
        first = np.array((0.0, 0.0, 1.0)) if abs(along[0][2]) < 0.9 else np.array((1.0, 0.0, 0.0))
        for k, t in enumerate(along):
            first = unit(first - t * (first @ t))
            ups[k] = first
        if closed:                                                      # what the frame has turned by after one round is spread over the round
            last = unit(ups[-1] - along[0] * (ups[-1] @ along[0]))
            angle = math.atan2(np.cross(last, ups[0]) @ along[0], last @ ups[0]) * np.linspace(0, 1, len(line), endpoint=False)[:, None]
            ups = ups * np.cos(angle) + np.cross(along, ups) * np.sin(angle)
    else:
        ups = np.broadcast_to(np.asarray(up, float), line.shape)
        ups = unit(ups - along * (ups * along).sum(1, keepdims=True))
    return along, ups, np.cross(along, ups)


def values(value, s):
    """A number, a few numbers spread evenly, or a function of 0 to 1."""
    if callable(value):
        return value(s)
    value = np.atleast_1d(np.asarray(value, float))
    return np.interp(s, np.linspace(0, 1, len(value)), value)


def sweep(name, look, line, thick, wide=None, power=2.0, sides=28, gap=0.05, closed=False, up=None, detail=None, ends=True, twist=0.0, sharp=None):
    """A bar along a line. `thick` is its half measure along `up`, `wide` the other half (each a number, a row or a function of 0 to 1); `power` 2 is
    round, 5 nearly a box. `detail(q)` answers a height and masks: q has s (0 to 1), run, a (the angle), u and v (up and beside), p (places)."""
    line = even(line, gap, closed)
    n = len(line)
    if np.ndim(up) == 2 and len(up) != n:                                  # given for each point of the line as it came
        up = np.stack([np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(up)), np.asarray(up)[:, k]) for k in range(3)], 1)
    s = np.arange(n) / (n if closed else n - 1)
    along, ups, side = frames(line, up, closed)
    thick, wide = values(thick, s), values(thick if wide is None else wide, s)
    fine = np.linspace(0, TWO, 721)
    c = np.sign(np.cos(fine)) * np.abs(np.cos(fine)) ** (2 / power) * thick.mean()
    d = np.sign(np.sin(fine)) * np.abs(np.sin(fine)) ** (2 / power) * wide.mean()
    run = np.concatenate(([0.0], np.cumsum(np.hypot(np.diff(c), np.diff(d)))))
    a = np.interp(np.linspace(0, run[-1], sides, endpoint=False), run, fine)
    u = np.sign(np.cos(a)) * np.abs(np.cos(a)) ** (2 / power)
    v = np.sign(np.sin(a)) * np.abs(np.sin(a)) ** (2 / power)
    out = np.stack((np.sign(np.cos(a)) * np.abs(np.cos(a)) ** (2 - 2 / power) * wide.mean(), np.sign(np.sin(a)) * np.abs(np.sin(a)) ** (2 - 2 / power) * thick.mean()), 1)
    out = unit(out)
    if twist:
        turn = (twist * TWO * s)[:, None, None]
        ups, side = ups[:, None] * np.cos(turn) + side[:, None] * np.sin(turn), side[:, None] * np.cos(turn) - ups[:, None] * np.sin(turn)
    else:
        ups, side = ups[:, None], side[:, None]
    u_, v_ = thick[:, None] * u, wide[:, None] * v
    p = line[:, None] + ups * u_[..., None] + side * v_[..., None]
    masks = {}
    if detail:
        length = np.linalg.norm(np.roll(line, -1, 0) - line, axis=1)
        q = {"s": np.broadcast_to(s[:, None], u_.shape), "run": np.broadcast_to(np.concatenate(([0], np.cumsum(length)[:-1]))[:, None], u_.shape),
             "a": np.broadcast_to(a, u_.shape), "u": u_, "v": v_, "p": p, "long": float(length.sum() if closed else length[:-1].sum())}
        high, masks = detail(q)
        p = p + np.asarray(high)[..., None] * (ups * out[:, 0][None, :, None] + side * out[:, 1][None, :, None])
    faces = grid_faces(n, sides, True, closed)[:, ::-1]
    points = p.reshape(-1, 3)
    masks = {k: np.broadcast_to(m, u_.shape).ravel() for k, m in masks.items()}
    if ends and not closed:                                              # each end is shut by three smaller rows: a rounded end, not a cut one
        first, last = len(points), len(points) + 1
        points = np.vstack((points, p[0].mean(0) - along[0] * 0.35 * min(thick[0], wide[0]), p[-1].mean(0) + along[-1] * 0.35 * min(thick[-1], wide[-1])))
        k = np.arange(sides)
        base = (n - 1) * sides
        caps = np.vstack((np.stack((np.full(sides, first), k, (k + 1) % sides, np.full(sides, -1)), 1),
                          np.stack((np.full(sides, last), base + (k + 1) % sides, base + k, np.full(sides, -1)), 1)))
        faces = np.vstack((faces, caps))
        masks = {key: np.concatenate((m, (m[:sides].mean(), m[-sides:].mean()))) for key, m in masks.items()}
    return mesh(name, look, points, faces, masks, sharp)


def circle(radius, count=720, start=0.0, end=TWO, axis="y"):
    """A round line in the plane of X and Z, beginning at the top; `axis` z lays it flat."""
    a = np.linspace(start, end, count, endpoint=end - start < TWO - 1e-6)
    ring = np.stack((np.sin(a) * radius, np.zeros(count), np.cos(a) * radius), 1)
    return ring if axis == "y" else ring[:, (0, 2, 1)]


def hoop(name, look, radius, thick, wide, detail=None, power=4.0, sides=120, gap=0.05, sharp=None):
    """A finger ring about Y, its top (0 and 1) at +Z: `radius` to the middle of its metal, `thick` and `wide` half measures of 0 to 1 round it."""
    line = circle(radius)
    return sweep(name, look, line, thick, wide, power, sides, gap, True, unit(even(line, gap, True)), detail, sharp=sharp)


def lathe(name, look, profile, at=(0, 0, 0), turn=(0, 0, 0), sides=160, gap=0.05, detail=None, squash=(1.0, 1.0), corner=2, sharp=None):
    """A turned piece: `profile` is (radius, height) from the bottom to the top, its corners cut `corner` times. `detail(q)`: q has a, z, r, run."""
    line = np.asarray(profile, float)
    for _ in range(corner):
        cut = np.empty((2 * len(line) - 2, 2))
        cut[0::2], cut[1::2] = 0.88 * line[:-1] + 0.12 * line[1:], 0.12 * line[:-1] + 0.88 * line[1:]
        line = np.vstack((line[:1], cut, line[-1:]))
    line = even(np.c_[line, np.zeros(len(line))], gap)[:, :2]
    a = np.linspace(0, TWO, sides, endpoint=False)
    way = unit(np.gradient(line, axis=0))
    out = np.stack((way[:, 1], -way[:, 0]), 1)
    r, z = np.repeat(line[:, :1], sides, 1), np.repeat(line[:, 1:], sides, 1)
    masks = {}
    if detail:
        run = np.concatenate(([0.0], np.cumsum(np.hypot(*np.diff(line, axis=0).T))))
        high, masks = detail({"a": np.broadcast_to(a, r.shape), "z": z, "r": r, "run": np.broadcast_to(run[:, None], r.shape), "out": np.broadcast_to(out[:, :1], r.shape)})
        r, z = r + high * out[:, :1], z + high * out[:, 1:]
    p = np.stack((r * np.cos(a) * squash[0], r * np.sin(a) * squash[1], z), -1)
    masks = {k: np.broadcast_to(m, r.shape).ravel() for k, m in masks.items()}
    return mesh(name, look, turned(p.reshape(-1, 3), *turn, at=at), grid_faces(len(line), sides, True), masks, sharp)


def carved(name, look, field, masks=None, rough=(), move=None, sharp=None, seed=3):
    """The surface of a distance field; `rough` is a row of (size, depth) of lumps on it; `masks(corners, away)` answers its masks."""
    corners, faces = kit.quads_of(field)
    away = field.slope(corners)
    painted = masks(corners, away) if masks else {}
    for k, (size, deep) in enumerate(rough):
        corners = corners + away * (deep * noise(corners, size, seed + k))[:, None]
    if move:
        corners = move(corners)
    return mesh(name, look, corners, faces, painted, sharp)


def smoothed(thing, levels=2):
    more = thing.modifiers.new("round", "SUBSURF")
    more.levels = more.render_levels = levels
    return thing


def read(f, x, y):
    """An ornament's height (units), gold and ground at places (its own cm, from its lower left corner); nothing outside."""
    rows, cols = np.asarray(y) / f.step - 0.5, np.asarray(x) / f.step - 0.5
    inside = (rows >= 0) & (cols >= 0) & (rows < f.h.shape[0] - 1) & (cols < f.h.shape[1] - 1)
    rows, cols = np.where(inside, rows, 0), np.where(inside, cols, 0)
    return tuple(orn.sample(layer, rows, cols) * inside for layer in (f.h * 0.1, f.gold, f.ground))


class Drum:
    """A flat round block for `Field`: its middle, its radius, half its height."""

    def __init__(self, centre, radius, half):
        self.c, self.r, self.h = np.array(centre, float), float(radius), float(half)

    def box(self):
        reach = np.array((self.r, self.r, self.h))
        return self.c - reach, self.c + reach

    def __call__(self, p):
        q = p - self.c
        side, flat = np.hypot(q[..., 0], q[..., 1]) - self.r, np.abs(q[..., 2]) - self.h
        return np.minimum(np.maximum(side, flat), 0) + np.hypot(np.maximum(side, 0), np.maximum(flat, 0))


# parts ---------------------------------------------------------------------------------------------------------------


def rope(name, look, line, radius, strands=3, pitch=1.2, gap=0.04, closed=False, detail=None, tight=0.56, sides=18, up=None, phase=0.0):
    """Strands laid round each other. `pitch` is the way one of them takes for a whole round."""
    line = even(line, gap, closed)
    along, ups, side = frames(line, up, closed)
    run = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))))
    long = run[-1] + (np.linalg.norm(line[0] - line[-1]) if closed else 0)
    turns = max(1, round(long / pitch)) if closed else long / pitch
    r = values(radius, run / long)
    made = []
    for k in range(strands):
        a = (TWO * (turns * run / long + k / strands) + phase)[:, None]
        way = line + (ups * np.cos(a) + side * np.sin(a)) * (r * (1 - tight * 0.92))[:, None]
        made.append(sweep(f"{name} {k}", look, way, lambda s, r=r: np.interp(s, np.linspace(0, 1, len(r)), r) * tight, sides=sides, gap=gap, closed=closed, detail=detail))
    return made


def chain(name, look, line, long=0.62, wide=0.42, wire=0.075, seed=1, tilt=8.0):
    """Links along a line, every second one turned a quarter; none lies quite like the next."""
    line = np.asarray(line, float)
    rng = np.random.default_rng(seed)
    pitch = long - 2.3 * wire
    at = even(line, pitch)
    along, ups, side = frames(at)
    a = np.linspace(0, TWO, 40, endpoint=False)
    straight = (long - wide) / 2
    ring = np.stack((np.cos(a) * (wide / 2 - wire) + 0, np.zeros(40), np.sin(a) * (wide / 2 - wire) + np.sign(np.sin(a)) * straight), 1)
    first = sweep(name, look, ring, wire, sides=14, gap=0.035, closed=True)
    made = []
    for k, (p, t, u, b) in enumerate(zip(at, along, ups, side, strict=True)):
        thing = first if k == 0 else bpy.data.objects.new(f"{name} {k}", first.data)
        if k:
            bpy.context.scene.collection.objects.link(thing)
        angle = math.radians(45 + 90 * (k % 2) + rng.uniform(-tilt, tilt))
        x, y = u * math.cos(angle) + b * math.sin(angle), b * math.cos(angle) - u * math.sin(angle)
        thing.matrix_world = kit.Matrix([(*row, w) for row, w in zip(np.stack((x, y, t), 1), p, strict=True)] + [(0, 0, 0, 1)])
        made.append(thing)
    return made


def stone(name, look, kind, at=(0, 0, 0), size=1.0, turn=(0, 0, 0), wide=1.0, foil=None, leaf=1.0):
    """A cut stone, its table to +Z: `round`, `square` or `drop`, or a polished `dome`. `foil` is the bright leaf a goldsmith lays under it,
    `leaf` how large it is: small enough to stay in its cup."""
    if kind == "dome":
        a, t = np.linspace(0, TWO, 96, endpoint=False), np.linspace(0, 1, 40)
        r, z = np.sin(t * math.pi / 2) ** 0.9, np.cos(t * math.pi / 2) ** 0.85 * 0.62
        p = np.stack((np.outer(r, np.cos(a)) * wide, np.outer(r, np.sin(a)), np.repeat(z[:, None], 96, 1)), -1)
        thing = mesh(name, look, turned(p.reshape(-1, 3) * size, *turn, at=at), grid_faces(40, 96, True), sharp=60)
    else:
        def corners(count, r, z, start=0.0, power=2.0):
            a = np.linspace(0, TWO, count, endpoint=False) + start
            c, s = np.cos(a), np.sin(a)
            k = (np.abs(c) ** power + np.abs(s) ** power) ** (-1 / power)
            return np.stack((c * k * r * wide, s * k * r, np.full(count, z)), 1)

        if kind == "round":
            rows = (corners(8, 0.55, 0.36, math.pi / 8), corners(8, 0.80, 0.24), corners(16, 1.0, 0.03, math.pi / 16), corners(16, 1.0, -0.03, math.pi / 16),
                    corners(8, 0.52, -0.42), corners(1, 0.0, -0.85))
        elif kind == "square":                                              # the corners cut off, three steps up and three down
            def box(r, z, c=0.24):
                return np.array([(x * r * wide, y * r, z) for x, y in ((1, c - 1), (1, 1 - c), (1 - c, 1), (c - 1, 1), (-1, 1 - c), (-1, c - 1), (c - 1, -1), (1 - c, -1))])
            rows = (box(0.55, 0.40), box(0.76, 0.30), box(0.93, 0.14), box(1.0, 0.0), box(1.0, -0.06), box(0.78, -0.34), box(0.46, -0.58), box(0.1, -0.72))
        else:
            raise ValueError(kind)
        p = np.vstack(rows) * size
        import bmesh

        solid = bmesh.new()
        for point in p:
            solid.verts.new(point)
        bmesh.ops.convex_hull(solid, input=solid.verts)
        bmesh.ops.dissolve_limit(solid, angle_limit=math.radians(1.0), verts=solid.verts, edges=solid.edges)
        bmesh.ops.recalc_face_normals(solid, faces=solid.faces)
        bmesh.ops.bevel(solid, geom=list(solid.edges), offset=0.014 * size, segments=1, affect="EDGES")
        data = bpy.data.meshes.new(name)
        solid.to_mesh(data)
        solid.free()
        points = np.array([v.co for v in data.vertices])
        data.vertices.foreach_set("co", turned(points, *turn, at=at).astype(np.float32).ravel())
        data.materials.append(surface(look, ()))
        thing = bpy.data.objects.new(name, data)
        bpy.context.scene.collection.objects.link(thing)
    if foil:
        a, t = np.linspace(0, TWO, 64, endpoint=False), np.linspace(0, 1, 14)
        r, z = 0.98 * np.cos(t * math.pi / 2) ** 0.7, -0.05 - 0.9 * np.sin(t * math.pi / 2)
        p = np.stack((np.outer(r, np.cos(a)) * wide, np.outer(r, np.sin(a)), np.repeat(z[:, None], 64, 1)), -1) * size
        p = p * leaf * (1 + 0.03 * noise(p.reshape(-1, 3), 0.25 * size, 4).reshape(14, 64))[..., None]
        mesh(f"{name} foil", foil, turned(p.reshape(-1, 3), *turn, at=at), grid_faces(14, 64, True))
    return thing


def nail(name, a, b, thick=0.09, head=0.24, look="iron", seed=1, bend=0.0):
    """A smith's nail from its head at `a` to its point at `b`: a square shaft, a head struck flat and lopsided."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    way = unit(b - a)
    side = unit(np.cross(way, (0.3, 0.9, 0.2)))
    line = spline((a, 0.5 * (a + b) + side * bend, b), 24)
    shaft = sweep(name, look, line, lambda s: thick * (1 - s) ** 0.35 + 0.01, power=5, sides=20, gap=0.05)
    rng = np.random.default_rng(seed)
    lumps = rng.uniform(0.82, 1.12, 7)

    def lopsided(q):
        ring = np.interp(q["a"], np.linspace(0, TWO, 8), np.append(lumps, lumps[0]))
        return q["r"] * (ring - 1) + 0.03 * head * noise(np.stack((np.cos(q["a"]) * q["r"], np.sin(q["a"]) * q["r"], q["z"]), -1) / head, 0.5, seed), {}

    top = lathe(f"{name} head", look, [(0.0, head * 0.5), (head * 0.55, head * 0.42), (head, head * 0.12), (head * 0.92, -head * 0.08), (thick, -head * 0.22)][::-1], sides=48, gap=0.03, detail=lopsided)
    along = -way
    x = unit(np.cross(along, (0.1, 0.2, 0.97)))
    top.matrix_world = kit.Matrix([(*row, w) for row, w in zip(np.stack((x, np.cross(along, x), along), 1), a, strict=True)] + [(0, 0, 0, 1)])
    return shaft, top


_BONES = {}


def real_bone(name, a, b, thick=1.0, roll=0.0, look="bone", bones=("proximal.index",), masks=None):
    """A real bone of the hand (or several, end to end) from `a` to `b`; `thick` is its girth against its length in life."""
    import dead_bones

    if not _BONES:
        _BONES.update(dead_bones.read())
    a, b = np.asarray(a, float), np.asarray(b, float)
    parts, start = [], 0.0
    for bone in bones:
        corners, faces, _ = _BONES[bone if bone in _BONES else bone + ".l"]
        middle = corners.mean(0)
        axes = np.linalg.svd(corners - middle, full_matrices=False)[2]
        own = (corners - middle) @ axes.T
        ends = [np.ptp(own[own[:, 0] < np.quantile(own[:, 0], 0.15)][:, 1:]), np.ptp(own[own[:, 0] > np.quantile(own[:, 0], 0.85)][:, 1:])]
        if ends[0] < ends[1]:                                            # its thick end first
            own[:, :2] *= -1
        own[:, 0] -= own[:, 0].min()
        parts.append((own, faces, start))
        start += own[:, 0].max() * 1.02
    k, way = np.linalg.norm(b - a) / start, unit(b - a)
    x = unit(np.cross(way, (0.15, 0.95, 0.27)))
    y = np.cross(way, x)
    c, s = math.cos(math.radians(roll)), math.sin(math.radians(roll))
    x, y = x * c + y * s, y * c - x * s
    made = []
    for n, (own, faces, first) in enumerate(parts):
        p = a + np.outer((own[:, 0] + first) * k, way) + np.outer(own[:, 1] * k * thick, x) + np.outer(own[:, 2] * k * thick, y)
        made.append(smoothed(mesh(f"{name} {n}", look, p, faces, {"tint": np.zeros(len(p))} if masks is None else masks(p))))
    return made


def skull(name, at, high, turn=(0, 0, 0), look="bone", jaw=True, tint=0.0):
    """A man's skull, `high` from chin to crown, its face to -Y before it is turned."""
    import dead_bones

    if not _BONES:
        _BONES.update(dead_bones.read())
    parts = [(key, *_BONES[key][:2]) for key in _BONES if key.startswith("skull")]
    every = np.vstack([p for _, p, _ in parts])
    if not jaw:
        low = [key for key, p, _ in parts if p[:, 2].mean() < np.quantile(every[:, 2], 0.12)]
        parts = [part for part in parts if part[0] not in low]
        every = np.vstack([p for _, p, _ in parts])
    middle, k = (every.min(0) + every.max(0)) / 2, high / np.ptp(every[:, 2])
    made = []
    for key, p, faces in parts:
        made.append(smoothed(mesh(f"{name} {key}", look, turned((p - middle) * k, *turn, at=at), faces, {"tint": np.full(len(p), tint)}), 1 if len(p) > 900 else 2))
    return made


def feather(name, look, line, wide, up=(0, -1, 0), seed=1, barbs=70, curl=0.12, tip="tip", split=0.35):
    """A feather along a line: a quill, and on each side of it barbs that lie close and stand apart where it is worn."""
    rng = np.random.default_rng(seed)
    line = even(line, 0.05)
    along, ups, side = frames(line, up)
    n = len(line)
    sweep(f"{name} quill", "quill", line, lambda s: 0.055 * (1 - 0.8 * s), sides=10)
    points, faces, tint = [], [], []
    for hand in (-1, 1):
        lean = 0.0
        for k in range(barbs):
            t = 0.16 + 0.84 * k / (barbs - 1)
            i = min(n - 1, int(t * (n - 1)))
            if rng.random() < 0.06:
                lean = rng.uniform(-split, split)                        # a gap in the vane
            lean *= 0.93
            long = wide * (0.62 if hand > 0 else 1.0) * np.clip(math.sin(math.pi * np.clip(0.06 + 0.9 * t, 0, 1)) ** 0.45, 0.12, 1) * rng.uniform(0.92, 1.0)
            u = np.linspace(0, 1, 7)
            angle = math.radians(38) + 0.25 * lean
            out = line[i] + np.outer(u * long * math.sin(angle), side[i] * hand) + np.outer(u * long * math.cos(angle) * (1 + 0.3 * u), along[i]) - np.outer(curl * wide * u ** 2, ups[i])
            half = 0.052 * (1 - 0.72 * u) * wide ** 0.4
            across = unit(along[i] * math.sin(angle) - side[i] * hand * math.cos(angle))
            base = len(points) * 14
            points.append(np.stack((out - half[:, None] * across, out + half[:, None] * across + 0.012 * ups[i]), 1).reshape(-1, 3))
            faces += [(base + 2 * j, base + 2 * j + 1, base + 2 * j + 3, base + 2 * j + 2) for j in range(6)]
            tint.append(np.full(14, rng.uniform(-0.5, 0.2) + 1.2 * (tip == "tip") * (0.5 - t if t < 0.5 else -(t - 0.5))))
    return mesh(name, look, np.vstack(points), faces, {"tint": np.concatenate(tint)})


def strands(name, look, roots, ways, long, thick=0.02, seed=1, droop=0.3, curl=0.15, gap=0.12, sides=6):
    """Many thin things at once, hair or straw: each from its root in its own way."""
    rng = np.random.default_rng(seed)
    points, faces, tint, base = [], [], [], 0
    for root, way in zip(np.asarray(roots, float), unit(ways), strict=True):
        length = long * rng.uniform(0.7, 1.15)
        n = max(4, int(length / gap))
        t = np.linspace(0, 1, n)[:, None]
        side = unit(rng.normal(size=3))
        line = root + way * length * t + np.array((0, 0, -1.0)) * droop * length * t**2 + side * curl * length * np.sin(t * rng.uniform(1, 3.5))
        _, ups, beside = frames(line)
        a = np.linspace(0, TWO, sides, endpoint=False)
        r = (thick * rng.uniform(0.7, 1.2) * (1 - 0.6 * t**3))[..., None]
        p = line[:, None] + r * (np.cos(a)[None, :, None] * ups[:, None] + np.sin(a)[None, :, None] * beside[:, None])
        points.append(p.reshape(-1, 3))
        faces.append(grid_faces(n, sides, True)[:, ::-1] + base)
        tint.append(np.full(n * sides, rng.uniform(-0.7, 0.8)))
        base += n * sides
    return mesh(name, look, np.vstack(points), np.vstack(faces), {"tint": np.concatenate(tint)})


def rags(q, seed=1, weave=0.055):
    """The height of a strip of linen: its threads, its folds and its frayed edges, for `sweep`'s detail."""
    threads = 0.35 * np.sin(q["run"] * TWO / weave / 2) * np.cos(q["v"] * TWO / weave / 2)
    folds = noise(np.stack((q["run"] * 0.35, q["v"] * 2.5, 0 * q["v"]), -1), 0.35, seed)
    return 0.012 * threads + 0.045 * folds, {"tint": np.clip(0.8 * folds, -1, 1), "deep": np.clip(-folds - 0.35, 0, 1)}


# surfaces ------------------------------------------------------------------------------------------------------------

#: colour, roughness, how deep the hammer has marked it, how much it rusts, how much its edges are rubbed bright, the colour of a rubbed edge
METALS = {"iron": ((0.062, 0.060, 0.061), 0.43, 0.030, 1.0, 0.95, (0.42, 0.41, 0.39)),
          "black steel": ((0.060, 0.060, 0.064), 0.45, 0.012, 0.35, 0.9, (0.40, 0.40, 0.41)),
          "gold": ((0.47, 0.225, 0.068), 0.40, 0.012, 0.0, 0.8, (0.80, 0.47, 0.19)),
          "silver": ((0.37, 0.355, 0.33), 0.36, 0.012, 0.0, 0.9, (0.78, 0.76, 0.71)),
          "bronze": ((0.32, 0.170, 0.070), 0.44, 0.014, 0.0, 0.8, (0.62, 0.36, 0.16))}
#: dark, light, roughness, grain (units), its depth, how it is stretched along Z, what a rubbed edge shows
SOFT = {"leather": ((0.011, 0.006, 0.004), (0.070, 0.034, 0.018), 0.58, 0.09, 0.012, 1.0, (0.17, 0.095, 0.055)),
        "cord": ((0.012, 0.008, 0.005), (0.070, 0.040, 0.024), 0.70, 0.07, 0.012, 1.0, (0.13, 0.08, 0.05)),
        "wood": ((0.022, 0.012, 0.007), (0.078, 0.041, 0.021), 0.55, 0.15, 0.016, 0.07, (0.17, 0.10, 0.055)),
        "bone": ((0.17, 0.105, 0.050), (0.53, 0.43, 0.29), 0.46, 0.22, 0.010, 0.4, (0.66, 0.57, 0.42)),
        "horn": ((0.012, 0.009, 0.007), (0.15, 0.115, 0.075), 0.42, 0.12, 0.010, 0.2, (0.24, 0.19, 0.13)),
        "linen": ((0.10, 0.075, 0.048), (0.34, 0.275, 0.19), 0.88, 0.10, 0.008, 1.0, (0.42, 0.35, 0.25)),
        "sacking": ((0.10, 0.075, 0.048), (0.34, 0.275, 0.19), 0.88, 0.10, 0.008, 1.0, (0.42, 0.35, 0.25)),
        "straw": ((0.11, 0.066, 0.020), (0.43, 0.295, 0.115), 0.6, 0.10, 0.006, 0.15, (0.50, 0.36, 0.15)),
        "hair": ((0.010, 0.007, 0.005), (0.060, 0.036, 0.022), 0.45, 0.2, 0.0, 1.0, (0.06, 0.04, 0.03)),
        "vane": ((0.008, 0.008, 0.010), (0.115, 0.095, 0.080), 0.5, 0.2, 0.0, 1.0, (0.13, 0.11, 0.09)),
        "brown vane": ((0.022, 0.012, 0.007), (0.27, 0.18, 0.10), 0.55, 0.2, 0.0, 1.0, (0.3, 0.2, 0.12)),
        "quill": ((0.10, 0.075, 0.045), (0.36, 0.28, 0.17), 0.4, 0.2, 0.0, 1.0, (0.4, 0.3, 0.2)),
        "pages": ((0.12, 0.085, 0.048), (0.42, 0.33, 0.20), 0.85, 0.12, 0.0, 1.0, (0.45, 0.36, 0.23)),
        "black stone": ((0.012, 0.012, 0.013), (0.040, 0.038, 0.037), 0.40, 0.30, 0.009, 1.0, (0.155, 0.15, 0.145)),
        "onyx": ((0.008, 0.008, 0.010), (0.026, 0.026, 0.030), 0.14, 0.8, 0.0, 1.0, (0.075, 0.075, 0.08)),
        "cork": ((0.05, 0.028, 0.014), (0.21, 0.13, 0.07), 0.8, 0.10, 0.02, 1.0, (0.25, 0.16, 0.09)),
        "wax": ((0.05, 0.006, 0.004), (0.17, 0.018, 0.012), 0.35, 0.5, 0.004, 1.0, (0.24, 0.04, 0.03))}
#: colour, how rough, how strongly it bends light, how much of it is clear (the rest is the milk in it)
CLEAR = {"garnet": ((0.42, 0.006, 0.012), 0.03, 1.76, 0.97), "light garnet": ((0.62, 0.008, 0.014), 0.05, 1.76, 0.55), "sapphire": ((0.030, 0.11, 0.60), 0.03, 1.76, 0.95), "blue dome": ((0.018, 0.075, 0.42), 0.04, 1.76, 0.45), "crystal": ((0.80, 0.86, 0.90), 0.05, 1.5, 0.9),
         "poison": ((0.050, 0.135, 0.022), 0.10, 1.33, 0.62), "bottle": ((0.86, 0.95, 0.88), 0.04, 1.45, 1.0)}
#: the leaf of coloured metal under a stone, which sends the light back through it
FOILS = {"foil red": (0.85, 0.10, 0.08), "foil blue": (0.20, 0.42, 0.95), "foil white": (0.8, 0.8, 0.8)}
_MADE = {}


def times(colour, k):
    return tuple(c * k for c in colour)


def pane():
    """A thin sheet of crystal: what lies behind it is seen, and a lamp's shine and a little dust on it."""
    n = kit.Nodes("pane")
    see, both = n.tree.nodes.new("ShaderNodeBsdfTransparent"), n.tree.nodes.new("ShaderNodeMixShader")
    see.inputs[0].default_value = (0.86, 0.90, 0.92, 1)
    n.set(Base_Color=(0.06, 0.06, 0.065), Roughness=0.10, Specular_IOR_Level=0.8)
    n.put(both.inputs[0], n.fit(n.noise(0.9, 6, 0.6), 0.45, 0.8, 0.06, 0.24))
    n.tree.links.new(see.outputs[0], both.inputs[1])
    n.tree.links.new(n.skin.outputs[0], both.inputs[2])
    n.tree.links.new(both.outputs[0], n.end.inputs["Surface"])
    return n.material


def clear(look):
    colour, rough, bend, share = CLEAR[look]
    n = kit.Nodes(look)
    n.set(Base_Color=colour, Roughness=n.fit(n.noise(0.5, 4), 0.45, 0.75, rough, rough + 0.12), IOR=bend, Transmission_Weight=share, Specular_IOR_Level=0.6)
    return n.material


def surface(look, masks=()):
    """The material of a part. Dirt lies where a ray soon meets the piece itself, and an edge is rubbed where the surface turns within a hair's breadth."""
    if (look, masks) in _MADE:
        return _MADE[look, masks]
    if look == "pane" or look in CLEAR or look in FOILS:
        _MADE[look, masks] = pane() if look == "pane" else clear(look) if look in CLEAR else kit.plain(look, FOILS[look], 0.32, 1.0)
        return _MADE[look, masks]
    n = kit.Nodes(look)
    mask = {name: n.layer(name) if name in masks else 0.0 for name in MASKS}
    flat = n.tree.nodes.new("ShaderNodeNewGeometry").outputs["Normal"]
    bevel = n.tree.nodes.new("ShaderNodeBevel")
    bevel.samples, bevel.inputs["Radius"].default_value = 8, 0.075
    dot = n.tree.nodes.new("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    n.put(dot.inputs[0], bevel.outputs[0])
    n.put(dot.inputs[1], flat)
    corner = n.fit(n.math("SUBTRACT", 1.0, dot.outputs["Value"]), 0.006, 0.10)
    shade = n.tree.nodes.new("ShaderNodeAmbientOcclusion")
    shade.samples, shade.inputs["Distance"].default_value = 12, 0.55
    hollow = n.fit(shade.outputs["AO"], 0.80, 0.30)
    edge = n.math("MULTIPLY", corner, n.fit(shade.outputs["AO"], 0.45, 0.72))              # an edge at the bottom of a groove is not rubbed
    big, mid, small = n.noise(2.6, 6, 0.62), n.noise(0.6, 6, 0.65), n.noise(0.16, 5, 0.7)
    dirty = n.math("MAXIMUM", hollow, mask["deep"])
    dirty = n.math("MULTIPLY", dirty, n.fit(mid, 0.2, 0.6, 0.6, 1.0), clamp=True)

    if look == "pearl":                                                     # mother of pearl: pale, with bands of rose and green that go with the eye
        bands = n.tree.nodes.new("ShaderNodeLayerWeight")
        bands.inputs["Blend"].default_value = 0.45
        wave = n.math("PINGPONG", n.math("ADD", n.math("MULTIPLY", bands.outputs["Facing"], 2.6), n.math("MULTIPLY", n.noise(2.2, 3, 0.45, stretch=(1, 1, 1.8), twist=0.8), 5.0)), 1.0)
        colour = n.mix((0.44, 0.34, 0.35), (0.29, 0.40, 0.37), n.fit(wave, 0.1, 0.5))
        colour = n.mix(colour, (0.40, 0.41, 0.46), n.fit(wave, 0.5, 0.95))
        n.set(Base_Color=n.mix(colour, (0.10, 0.08, 0.06), n.math("MULTIPLY", dirty, 0.7)), Roughness=0.24, Specular_IOR_Level=0.9, Coat_Weight=0.6, Coat_Roughness=0.08)
    elif look == "moonstone":
        sheen = n.tree.nodes.new("ShaderNodeLayerWeight")
        sheen.inputs["Blend"].default_value = 0.35
        colour = n.mix((0.17, 0.27, 0.42), (0.34, 0.37, 0.40), n.fit(sheen.outputs["Facing"], 0.10, 0.75))
        colour = n.mix(colour, (0.50, 0.50, 0.47), n.fit(n.noise(0.9, 4, 0.6, twist=1.2), 0.46, 0.68, 0.0, 0.75))
        n.set(Base_Color=colour, Roughness=0.16, Subsurface_Weight=0.35, Subsurface_Radius=(0.4, 0.5, 0.7), Subsurface_Scale=0.6, Coat_Weight=0.8, Coat_Roughness=0.05)
    elif look in METALS:
        base, rough0, hammer, rusty, rub, bright = METALS[look]
        colour = n.mix(times(base, 0.62), times(base, 1.25), n.fit(big, 0.33, 0.68))
        colour = n.mix(colour, times(base, 0.50), n.fit(mid, 0.52, 0.76, 0.0, 0.8))
        if look == "silver":                                                # tarnish: brown and blue black
            colour = n.mix(colour, (0.075, 0.062, 0.055), n.fit(n.noise(0.8, 7, 0.68), 0.46, 0.68, 0.0, 0.85))
        if look == "gold":                                                  # old: brown where nobody has touched it
            colour = n.mix(colour, (0.085, 0.044, 0.020), n.fit(n.noise(0.9, 7, 0.68), 0.50, 0.74, 0.0, 0.8))
        lines = n.math("MULTIPLY", n.fit(n.noise(0.05, 2, 0.5, stretch=(1, 1, 0.05), twist=0.15), 0.63, 0.70), n.fit(n.noise(1.0, 3), 0.45, 0.6))
        colour = n.mix(colour, times(bright, 0.8), n.math("MULTIPLY", lines, 0.5))
        worn = n.math("MULTIPLY", edge, n.fit(mid, 0.34, 0.6, 0.35, rub))
        colour = n.mix(colour, bright, worn)
        cut = n.math("MULTIPLY", mask["cut"], n.fit(mid, 0.25, 0.5, 0.65, 1.0))
        colour = n.mix(colour, (0.50, 0.495, 0.48), cut)
        gold = n.math("MULTIPLY", mask["gold"], n.fit(mid, 0.70, 0.80, 1.0, 0.35), clamp=True)
        gilt = n.mix(n.mix(times(METALS["gold"][0], 0.8), METALS["gold"][0], n.fit(mid, 0.35, 0.6)), METALS["gold"][5], worn)
        colour = n.mix(colour, gilt, gold)
        pits = n.math("MULTIPLY", n.fit(n.cells(0.20, "F1"), 0.26, 0.06), n.fit(n.noise(1.6, 5, 0.65), 0.46, 0.62))
        rust = n.math("MULTIPLY", n.math("MAXIMUM", n.fit(n.noise(1.2, 9, 0.72, twist=0.4), 0.54, 0.68), n.math("MULTIPLY", pits, 0.7)), rusty)
        rust = n.math("MULTIPLY", rust, n.math("SUBTRACT", 1.0, n.math("MAXIMUM", cut, gold)), clamp=True)
        colour = n.mix(colour, n.mix((0.105, 0.050, 0.026), (0.040, 0.021, 0.013), n.fit(mid, 0.35, 0.65)), rust)
        dirt = n.math("MULTIPLY", dirty, 0.92)
        colour = n.mix(colour, (0.016, 0.011, 0.008), dirt)
        metal = n.math("MULTIPLY", n.math("SUBTRACT", 1.0, n.math("MULTIPLY", rust, 0.85)), n.math("SUBTRACT", 1.0, n.math("MULTIPLY", dirt, 0.8)))
        rough = n.math("ADD", rough0, n.fit(mid, 0.3, 0.7, -0.08, 0.12))
        rough = n.math("ADD", rough, n.math("MULTIPLY", n.math("MAXIMUM", rust, dirt), 0.32))
        rough = n.math("SUBTRACT", rough, n.math("MULTIPLY", n.math("MAXIMUM", cut, worn), 0.12))
        bump = n.bump(n.noise(0.75, 1.5, 0.5), hammer * 2.4)
        bump = n.bump(small, 0.005 if rusty > 0.5 else 0.004, bump)
        bump = n.bump(n.math("SUBTRACT", 1.0, n.math("MAXIMUM", pits, n.math("MULTIPLY", lines, 0.3))), 0.014 * max(rusty, 0.25), bump)
        n.set(Base_Color=colour, Metallic=metal, Roughness=rough, Normal=bump)
    else:
        dark, light, rough0, size, deep, stretch, bare = SOFT[look]
        way = (1, 1, stretch)
        grain = n.noise(size * (3 if look == "wood" else 1), 7, 0.7, stretch=way, twist=0.6 if look == "wood" else 0.0)
        colour = n.mix(dark, light, n.fit(n.math("ADD", n.math("MULTIPLY", grain, 0.6), n.math("MULTIPLY", big, 0.4)), 0.36, 0.66))
        if "tint" in masks:
            colour = n.mix(colour, dark, n.math("MULTIPLY", mask["tint"], -1.0, clamp=True))
            colour = n.mix(colour, light, n.math("MULTIPLY", mask["tint"], 0.75, clamp=True))
        worn = n.math("MULTIPLY", edge, n.fit(mid, 0.35, 0.6, 0.25, 0.85))
        colour = n.mix(colour, bare, worn)
        if look == "bone":
            crack = n.fit(n.cells(0.75, stretch=(1, 1, 0.3)), 0.022, 0.0)
            colour = n.mix(colour, (0.045, 0.026, 0.014), n.math("MULTIPLY", crack, n.fit(mid, 0.45, 0.6)))
        gold = n.math("MULTIPLY", mask["gold"], n.fit(mid, 0.68, 0.80, 1.0, 0.3), clamp=True)
        colour = n.mix(colour, n.mix(n.mix(times(METALS["gold"][0], 0.8), METALS["gold"][0], n.fit(mid, 0.35, 0.6)), METALS["gold"][5], worn), gold)
        colour = n.mix(colour, times(dark, 0.45), dirty)
        if "blood" in masks:
            wet = n.math("MULTIPLY", mask["blood"], n.fit(mid, 0.38, 0.55), clamp=True)
            colour = n.mix(colour, (0.050, 0.006, 0.004), wet)
        rough = n.math("ADD", rough0, n.fit(mid, 0.3, 0.7, -0.08, 0.12))
        rough = n.math("SUBTRACT", rough, n.math("MULTIPLY", worn, 0.12))
        rough = n.math("ADD", n.math("MULTIPLY", rough, n.math("SUBTRACT", 1.0, gold)), n.math("MULTIPLY", gold, 0.36))
        bump = n.bump(grain, deep * 2.0) if deep else None
        if look in ("linen", "sacking"):                                    # threads over and under, a sack's coarse and a shroud's fine
            apart = n.tree.nodes.new("ShaderNodeSeparateXYZ")
            n.put(apart.inputs[0], n.place((1, 1, 1)))
            over, under = (n.math("SINE", n.math("MULTIPLY", n.math("ADD", apart.outputs[k], n.math("MULTIPLY", n.noise(0.8, 3), 0.25)), 58.0 if look == "sacking" else 105.0)) for k in (0, 2))
            weave = n.math("MULTIPLY", over, under)
            bump = n.bump(weave, 0.020 if look == "sacking" else 0.006, bump)
            colour = n.mix(colour, times(dark, 0.8), n.fit(weave, -0.95, -0.25, 0.45 if look == "sacking" else 0.15, 0.0))
        if look == "black stone":
            bump = n.bump(n.noise(0.9, 3, 0.55), 0.05, bump)
        n.set(Base_Color=colour, Metallic=n.math("MULTIPLY", gold, 1.0), Roughness=rough)
        if bump is not None:
            n.set(Normal=bump)
    _MADE[look, masks] = n.material
    return n.material


# the picture ---------------------------------------------------------------------------------------------------------


def fresh():
    kit.fresh_scene()
    _MADE.clear()


def shot(path, turn=0.0, lean=0.0, roll=0.0, size=1024, fill=0.955, samples=160):
    """Turns all there is in the scene about the upright (`turn`), its top toward the eye (`lean`), and in the picture (`roll`, clockwise), and
    photographs it in the lamps of the weapons' pictures (`weapon_models.items`), as large as the square."""
    scene = bpy.context.scene
    kit.use_graphics_card(samples)
    scene.cycles.max_bounces, scene.cycles.transmission_bounces, scene.cycles.caustics_refractive = 12, 10, True
    scene.render.film_transparent = True
    scene.view_settings.view_transform = "ACES 1.3"
    around = kit.Matrix.Rotation(math.radians(roll), 4, "Y") @ kit.Matrix.Rotation(math.radians(lean), 4, "X") @ kit.Matrix.Rotation(math.radians(turn), 4, "Z")
    things = [thing for thing in scene.objects if thing.type == "MESH"]
    for thing in things:
        thing.matrix_world = around @ thing.matrix_world
    bpy.context.view_layer.update()
    at = []
    for thing in things:
        p = np.empty(len(thing.data.vertices) * 3, np.float32)
        thing.data.vertices.foreach_get("co", p)
        m = np.array(thing.matrix_world)
        at.append(p.reshape(-1, 3) @ m[:3, :3].T + m[:3, 3])
    at = np.vstack(at)
    middle = (at.min(0) + at.max(0)) / 2
    for thing in things:
        thing.matrix_world = kit.Matrix.Translation(-middle) @ thing.matrix_world
    at = at - middle
    far = 3.2 * float(np.ptp(at, axis=0).max())
    near = far / (far + at[:, 1])
    x, z = at[:, 0] * near, at[:, 2] * near
    half = 0.5 * max(np.ptp(x), np.ptp(z)) / fill
    k = half / 50.0
    kit.background((0.30, 0.33, 0.40), 0.5)
    kit.lamp((-70 * k, -90 * k, 95 * k), (0, 0, 0), 55 * k, 60 * k * k, (1.0, 0.80, 0.55))
    kit.lamp((95 * k, 40 * k, -40 * k), (0, 0, 0), 60 * k, 42 * k * k, (0.50, 0.66, 1.0))
    kit.lamp((0, -160 * k, 10 * k), (0, 0, 0), 120 * k, 26 * k * k, (1.0, 0.92, 0.82))
    kit.lamp((30 * k, -20 * k, 165 * k), (0, 0, 0), 70 * k, 26 * k * k, (1.0, 0.93, 0.84))      # what a round thing shows along its upper edge
    view = kit.camera((0, -far, 0), (0, 0, 0), 2 * math.degrees(math.atan(half / far)))
    view.data.clip_start, view.data.clip_end = far / 50.0, far * 4.0
    view.data.shift_x, view.data.shift_y = (x.min() + x.max()) / 4 / half, (z.min() + z.max()) / 4 / half
    scene.render.image_settings.color_mode = "RGBA"
    kit.picture(path, (size, size), look="None")


__all__ = ["Drum", "Field", "carved", "chain", "circle", "even", "feather", "frames", "fresh", "hoop", "lathe", "mesh", "nail", "noise", "read", "real_bone",
           "rags", "rope", "shot", "skull", "smoothed", "spline", "stone", "strands", "sweep", "turned", "unit"]
