"""A horse of bare bones for one of Death's skills: the model, its gallop, and the pictures that show both.

    blender --background --factory-startup --python horse.py -- build     the mesh, horse.fbx and turns.json
    blender --background --factory-startup --python horse.py -- shape     sheet_shape.jpg   (grey: side, front, above, the game's camera)
    blender --background --factory-startup --python horse.py -- move      sheet_move.jpg    (eight phases from the game's camera and from the side)
    blender --background --factory-startup --python horse.py -- game      game_camera.jpg   (1280 x 720 with a figure of 180 cm)
    blender --background --factory-startup --python horse.py -- near      near.jpg          (three near views, for the maker's own eye)

Centimetres, +X is the front, +Z is up, +Y is the horse's left. One mesh, one material, no armature: each corner says which of its group's three
points it turns about. Every picture is made from the EXPORTED file, moved by the numbers it carries, in the way the game's material will do it.

HOW THE BONES ARE MADE: each bone is a sum of rounded, tapering limbs and eggs that flow into each other, with hollows taken out of it (a distance
field), skinned, and thinned to a number of triangles. Ribs, hooves, teeth, sinew and linen are drawn directly.
"""
# ruff: noqa -- as its maker wrote it (2026-12-26); it is run by hand, in a folder of its own.

import json
import math
import pathlib
import subprocess
import sys

import bpy
import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
PICTURES = pathlib.Path("C:/om2_shots/pictures")  # death_things_*.png: what the game holds as T_Death_Things_*
LONG_CM, EDGE = 200.0, 0.004  # the shared pictures are 200 cm wide; a strip's edge is kept free
STRIPS = {"bone": (0.00, 0.20), "iron": (0.46, 0.57), "earth": (0.71, 0.81), "linen": (0.81, 0.91), "hide": (0.95, 1.00)}
MOST = 25000
SPEED, STRIDE_S = 930.0, 0.52

#: The turning points at rest (x, z): A, B, C.
FORE = ((72.0, 100.0), (54.0, 42.0), (55.0, 17.0))
HIND = ((-80.0, 108.0), (-58.0, 78.0), (-90.0, 52.0))
POINTS = {0: ((0.0, 110.0),) * 3, 36: ((72.0, 128.0), (135.0, 165.0), (135.0, 165.0)), 72: ((-84.0, 124.0), (-108.0, 117.0), (-108.0, 117.0)),
          108: FORE, 144: FORE, 180: HIND, 216: HIND}
NAMES = {36: "neck_and_skull", 72: "tail", 108: "left_fore", 144: "right_fore", 180: "left_hind", 216: "right_hind"}
PIVOT = (0.0, 110.0)  # the trunk pitches about this point
TRUNK, NECK, TAIL = 0, 36, 72

rng = np.random.default_rng(4107)


def unit(a):
    a = np.asarray(a, float)
    return a / np.maximum(np.linalg.norm(a, axis=-1, keepdims=True), 1e-9)


# limbs, eggs and how they join ------------------------------------------------------------------------------------------------


def _egg(q, r):
    k0 = np.sqrt(((q / r) ** 2).sum(-1))
    k1 = np.sqrt(((q / (r * r)) ** 2).sum(-1))
    return k0 * (k0 - 1) / np.maximum(k1, 1e-6)


def seg(a, b, ra, rb=None, side=(0, 1, 0), k=0.8, cut=False):
    """A limb from a to b. A radius is a number or (along `side`, across it)."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    ra = np.array(ra if np.ndim(ra) else (ra, ra), float)
    rb = ra if rb is None else np.array(rb if np.ndim(rb) else (rb, rb), float)
    way = b - a
    long = np.linalg.norm(way)
    e = way / long
    s = np.asarray(side, float)
    s = s - e * (s @ e)
    s = unit(s) if np.linalg.norm(s) > 1e-3 else unit(np.cross(e, (0.3, 0.2, 0.9)))
    t3 = np.cross(e, s)

    def d(p):
        q = p - a
        at = q @ e
        t = np.clip(at / long, 0, 1)
        r = ra + (rb - ra) * t[:, None]
        own = np.stack((q @ s, q @ t3, at - t * long), 1)
        return _egg(own, np.column_stack((r, r.min(1))))

    top = max(ra.max(), rb.max())
    return d, np.minimum(a, b) - top, np.maximum(a, b) + top, k, cut


def egg(c, r, k=0.8, cut=False, turned=0.0):
    """An egg; `turned` degrees about the sideways axis."""
    c, r = np.asarray(c, float), np.asarray(r if np.ndim(r) else (r,) * 3, float)
    co, si = math.cos(math.radians(turned)), math.sin(math.radians(turned))
    m = np.array(((co, 0, -si), (0, 1, 0), (si, 0, co)))
    return (lambda p: _egg((p - c) @ m, r)), c - r.max(), c + r.max(), k, cut


def way(points, radii, side=(0, 1, 0), k=0.8, cut=False):
    return [seg(points[n], points[n + 1], radii[n], radii[n + 1], side, k, cut) for n in range(len(points) - 1)]


def flat(parts):
    out = []
    for p in parts:
        out.extend(flat(p) if isinstance(p, list) else [p])
    return out


WAVES = [(unit(rng.normal(size=3)) * 2 * np.pi / wide, rng.uniform(0, 6.28), high) for wide, high in ((9, 0.10), (7, 0.10), (4.5, 0.07), (3.5, 0.06), (2.6, 0.04))]


def field(parts, p, seed, wear):
    d = np.full(len(p), 1e3)
    for how, _, _, k, cut in parts:
        o = how(p)
        if cut:
            h = np.maximum(k - np.abs(-o - d), 0) / k
            d = np.maximum(d, -o) + h * h * k / 4
        else:
            h = np.maximum(k - np.abs(o - d), 0) / k
            d = np.minimum(d, o) - h * h * k / 4
    for n, (dir_, start, high) in enumerate(WAVES):
        d = d + wear * high * np.sin(p @ dir_ + start + seed * (n + 1.7))
    return d


def skin(parts, step, seed, wear):
    """Corner points and triangles of the field's surface: one corner in every cell that it crosses."""
    low = np.min([p[1] for p in parts if not p[4]], 0) - 1.5 * step
    high = np.max([p[2] for p in parts if not p[4]], 0) + 1.5 * step
    axes = [np.arange(a, b + step, step) for a, b in zip(low, high)]
    grid = np.stack(np.meshgrid(*axes, indexing="ij"), -1)
    d = field(parts, grid.reshape(-1, 3), seed, wear).reshape(grid.shape[:3])
    inside = d < 0
    n = np.array(d.shape) - 1
    total, count = np.zeros((*n, 3)), np.zeros(n)
    corner = lambda o: tuple(slice(o[a], n[a] + o[a]) for a in range(3))  # noqa: E731
    for axis in range(3):
        for u in (0, 1):
            for v in (0, 1):
                o = [0, 0, 0]
                o[(axis + 1) % 3], o[(axis + 2) % 3] = u, v
                f = list(o)
                f[axis] = 1
                d0, d1 = d[corner(o)], d[corner(f)]
                cross = inside[corner(o)] != inside[corner(f)]
                t = np.where(cross, d0 / np.where(cross, d0 - d1, 1), 0)
                at = np.zeros((*n, 3))
                at[..., :] = o
                at[..., axis] = t
                total += at * cross[..., None]
                count += cross
    used = count > 0
    index = np.full(n, -1)
    index[used] = np.arange(used.sum())
    cells = np.argwhere(used)
    spots = low + step * (cells + total[used] / count[used][:, None])
    faces = []
    for axis in range(3):
        b, c = (axis + 1) % 3, (axis + 2) % 3
        first = [slice(None)] * 3
        first[axis] = slice(0, -1)
        second = [slice(None)] * 3
        second[axis] = slice(1, None)
        at = np.argwhere(inside[tuple(first)] != inside[tuple(second)])
        at = at[(at[:, b] > 0) & (at[:, c] > 0) & (at[:, b] < n[b]) & (at[:, c] < n[c])]
        eb, ec = np.eye(3, dtype=int)[b], np.eye(3, dtype=int)[c]
        q = np.stack([index[tuple((at - o).T)] for o in (eb + ec, ec, 0 * eb, eb)], 1)
        out = inside[tuple(at.T)]
        q[~out] = q[~out][:, ::-1]
        faces.append(q)
    q = np.vstack(faces)
    return spots, np.vstack((q[:, [0, 1, 2]], q[:, [0, 2, 3]]))


def thinned(spots, tris, most):
    mesh = bpy.data.meshes.new("one")
    mesh.from_pydata(spots.tolist(), [], tris.tolist())
    thing = bpy.data.objects.new("one", mesh)
    bpy.context.scene.collection.objects.link(thing)
    if most < len(tris):
        change = thing.modifiers.new("fewer", "DECIMATE")
        change.ratio, change.use_collapse_triangulate = most / len(tris), True
    made = thing.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    made.calc_loop_triangles()
    out = np.array([v.co[:] for v in made.vertices]), np.array([t.vertices[:] for t in made.loop_triangles])
    bpy.data.objects.remove(thing)
    bpy.data.meshes.remove(mesh)
    # A CRUMB that the hollows left beside the bone goes: pieces of less than a dozen triangles.
    spots, tris = out
    own = np.arange(len(spots))
    while True:
        new = own.copy()
        for k in range(3):
            np.minimum.at(new, tris[:, k], own[tris].min(1))
        if (new == own).all():
            break
        own = new
    many = np.bincount(own[tris[:, 0]], minlength=len(spots))
    tris = tris[many[own[tris[:, 0]]] >= min(12, len(tris))]
    used, tris = np.unique(tris, return_inverse=True)
    return spots[used], tris.reshape(-1, 3)


# the whole horse as it grows ---------------------------------------------------------------------------------------------------

SPOTS, TRIS, LOOKS, PLACES, GROUP, TURNS, LUCK, PIECE = [], [], [], [], [], [], [], []
TALLY = {}
COUNT = 0
SCALE = 0.775  # all budgets of triangles go by this


def places_on(strip, corners, looks, along, side):
    """The picture's own place for each corner of each triangle: laid flat along the bone, by the way the triangle looks."""
    e = unit(along)
    s = np.asarray(side, float) - e * (np.asarray(side, float) @ e)
    s = unit(s) if np.linalg.norm(s) > 1e-3 else unit(np.cross(e, (0.31, 0.2, 0.9)))
    own = corners @ np.stack((e, s, np.cross(e, s)), 1)
    face = np.abs(looks @ np.stack((e, s, np.cross(e, s)), 1)).argmax(1)
    u = np.where((face == 0)[:, None], own[..., 1], own[..., 0])
    v = np.where((face == 1)[:, None], own[..., 2], np.where((face == 0)[:, None], own[..., 2], own[..., 1]))
    low, high = STRIPS[strip]
    room = (high - low - 2 * EDGE) * LONG_CM
    tall = max(np.ptp(v), 1e-3)
    size = min(1.0, room / tall)
    v = (v - v.min()) * size + rng.uniform(0, max(room - tall * size, 0))
    return np.stack(((u * size) / LONG_CM + rng.uniform(0, 1), low + EDGE + v / LONG_CM), -1)


def add(spots, tris, group, turns, along, side=(0, 1, 0), strip="bone", looks=None, luck=None, kind="", flat_shaded=False, piece=None):
    global COUNT
    spots, tris = np.asarray(spots, float), np.asarray(tris, int)
    a, b, c = (spots[tris[:, k]] for k in range(3))
    flat_look = np.cross(b - a, c - a)
    keep = np.linalg.norm(flat_look, axis=1) > 1e-5
    tris, flat_look = tris[keep], flat_look[keep]
    if looks is None:
        looks = np.zeros_like(spots)
        for k in range(3):
            np.add.at(looks, tris[:, k], flat_look)
        looks = unit(looks)
    corner_looks = np.repeat(unit(flat_look)[:, None], 3, 1) if flat_shaded else looks[tris]
    SPOTS.append(spots)
    TRIS.append(tris + COUNT)
    LOOKS.append(corner_looks)
    PLACES.append(places_on(strip, spots[tris], unit(flat_look), along, side))
    luck = rng.uniform(0.02, 0.98) if luck is None else luck
    GROUP.append(np.full(len(spots), group))
    TURNS.append(np.full(len(spots), turns))
    LUCK.append(np.full(len(spots), luck))
    COUNT += len(spots)
    TALLY[kind] = TALLY.get(kind, 0) + len(tris)
    return luck


def bone(parts, most, group, turns, along, side=(0, 1, 0), step=0.5, wear=1.0, strip="bone", kind="", put=None, luck=None, fat=0.0, stretch=(1, 1, 1)):
    """`put` = (origin, 3 directions as rows): the parts are then given in the bone's own directions, and `stretch` widens them. `fat`: so much thicker all round."""
    parts, seed = flat(parts), float(rng.uniform(0, 50))
    if fat:
        own_d = parts
        parts = [(lambda q, d=d: d(q) - fat, a - fat, b + fat, k, cut) if not cut else (d, a, b, k, cut) for d, a, b, k, cut in own_d]
    spots, tris = skin(parts, step, seed, wear)
    spots, tris = thinned(spots, tris, max(8, round(most * SCALE)))
    eps = 0.12
    f = lambda p: field(parts, p, seed, wear)  # noqa: E731
    way_ = lambda p: np.stack([f(p + eps * o) - f(p - eps * o) for o in np.eye(3)], 1) / (2 * eps)  # noqa: E731
    look = way_(spots)
    size = np.maximum(np.linalg.norm(look, axis=1, keepdims=True), 0.3)
    spots = spots - look / size * np.clip(f(spots)[:, None] / size, -0.25, 0.25)
    look = unit(way_(spots))
    # WHERE THE FIELD FOLDS (a thin plate's edge) its own way is worth less than the triangles'.
    a, b, c = (spots[tris[:, k]] for k in range(3))
    own = np.zeros_like(spots)
    for k in range(3):
        np.add.at(own, tris[:, k], np.cross(b - a, c - a))
    look = unit(look + 0.6 * unit(own))
    if put is not None:
        origin, frame = put
        wider = np.array(stretch, float)
        spots, look, along, side = origin + (spots * wider) @ frame, unit(look / wider) @ frame, np.asarray(along, float) @ frame, np.asarray(side, float) @ frame
        if np.linalg.det(frame) < 0:
            tris = tris[:, ::-1]
    return add(spots, tris, group, turns, along, side, strip, look, luck, kind)


def tube(points, radii, sides, group, turns, side=(1, 0, 0), strip="bone", kind="", luck=None, torn=(0, 0), closed=(True, True), start=0.0):
    """A thing drawn along a line. A radius is a number or (along `side`, across it). `torn`: how ragged its two ends are."""
    points = np.asarray(points, float)
    n = len(points)
    r = np.array([q if np.ndim(q) else (q, q) for q in radii], float)
    e = unit(np.gradient(points, axis=0))
    s = np.broadcast_to(np.asarray(side, float), points.shape)
    s = unit(s - e * (s * e).sum(1, keepdims=True))
    o = np.cross(e, s)
    a = start + np.arange(sides) / sides * 2 * np.pi
    rings = points[:, None] + (np.cos(a)[None] * r[:, :1])[..., None] * s[:, None] + (np.sin(a)[None] * r[:, 1:])[..., None] * o[:, None]
    for end, rag in zip((0, -1), torn):
        if rag:
            rings[end] += e[end] * (rng.uniform(-0.4, 1.0, sides) * rag * (1 if end else -1))[:, None]
    spots = rings.reshape(-1, 3)
    tris = []
    for i in range(n - 1):
        for j in range(sides):
            p, q = i * sides + j, i * sides + (j + 1) % sides
            tris += [(p, q, q + sides), (p, q + sides, p + sides)]
    extra = []
    for end, shut in zip((0, n - 1), closed):
        if shut:
            rag = torn[1 if end else 0]
            out = (1 if end else -1) * (-1.2 if rag else 0.45) * r[end].min()
            extra.append(points[end] + e[end] * out)
            k = len(spots) + len(extra) - 1
            for j in range(sides):
                p, q = end * sides + j, end * sides + (j + 1) % sides
                tris.append((k, p, q) if end else (k, q, p))
    if extra:
        spots = np.vstack((spots, extra))
    return add(spots, tris, group, turns, points[-1] - points[0], side, strip, None, luck, kind)


def smooth(points, many):
    """`many` places evenly along a soft line through the points."""
    p = np.asarray(points, float)
    p = np.vstack((2 * p[0] - p[1], p, 2 * p[-1] - p[-2]))
    out = []
    for i in range(1, len(p) - 2):
        t = np.linspace(0, 1, 16, endpoint=False)[:, None]
        a, b, c, d = p[i - 1 : i + 3]
        out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t**2 + (3 * b - a - 3 * c + d) * t**3))
    out = np.vstack((*out, p[-2:-1]))
    far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(out, axis=0), axis=1))))
    return np.stack([np.interp(np.linspace(0, far[-1], many), far, out[:, k]) for k in range(3)], 1)


def frame_of(ahead, up=(0, 0, 1)):
    e = unit(ahead)
    y = unit(np.cross(up, e))
    return np.stack((e, y, np.cross(e, y)))


# skull and neck ----------------------------------------------------------------------------------------------------------------


def skull():
    poll, muzzle = np.array((135.0, 0, 165)), np.array((180.0, 0, 135))
    put = (poll, frame_of(muzzle - poll))
    both = lambda make: [make(1), make(-1)]  # noqa: E731
    ring = lambda s: [np.array((20.5 + 4.7 * math.cos(a), s * (8.3 - 1.1 * math.sin(a)), 2.9 + 4.4 * math.sin(a))) for a in np.linspace(0, 2 * np.pi, 9)]  # noqa: E731
    parts = [
        egg((8, 0, 2.2), (10, 5.4, 5.4)),
        seg((0.2, -4, 4.2), (0.2, 4, 4.2), 1.5), seg((1, 0, 6.4), (13, 0, 7.4), (0.9, 1.2)),
        both(lambda s: egg((-1.6, s * 2.3, -2.2), (2.2, 1.7, 2.3))),
        both(lambda s: seg((1.5, s * 4.2, -1), (0.8, s * 4.8, -8), (0.9, 1.5), (0.7, 1.0))),
        egg((21, 0, 3.0), (12, 7.8, 5.0), 1.5),
        seg((21, 0, 2.2), (34, 0, 1.0), (7.4, 5.3), (5.6, 5.0), k=2), seg((34, 0, 1.0), (45, 0, -0.4), (5.6, 5.0), (3.7, 3.9), k=1),
        seg((33, 0, 5.3), (50.0, 0, 4.0), (3.0, 1.6), (1.0, 0.9), k=1),
        both(lambda s: seg((24.5, s * 4.9, -3.4), (43, s * 3.4, -4.0), (1.9, 3.0), (1.4, 2.0), k=1)),
        both(lambda s: seg((39, s * 3.0, -1.6), (55.0, s * 2.9, -3.6), (1.4, 3.0), (1.5, 2.3), k=1)),
        egg((56.0, 0, -4.3), (3.2, 4.3, 2.4)),
        both(lambda s: way(ring(s), [0.95] * 9, k=1.8)),
        both(lambda s: seg((26, s * 7.6, -0.6), (37, s * 5.7, -1.9), 0.9, 0.6)),
        way([(27, 7.2, -1.2), (20, 9.9, -2.2), (12.5, 10.2, -0.6), (5.5, 7.0, 0.8)], [(1.3, 1.8), (1.1, 1.8), (1.1, 1.7), (1.4, 1.8)]),
        # THE RIGHT CHEEK'S ARCH is broken through: two stumps stand towards each other.
        seg((27, -7.2, -1.2), (20.5, -9.8, -2.1), (1.3, 1.8), (0.9, 1.4)), seg((5.5, -7.0, 0.8), (10.6, -9.6, -0.2), (1.4, 1.8), (0.8, 1.2)),
        both(lambda s: egg((20.6, s * 10.2, 3.0), (4.0, 6.0, 3.7), 0.5, True)),
        both(lambda s: egg((12.0, s * 8.2, 2.2), (4.6, 2.4, 4.8), 0.6, True)),
        egg((49.5, 0, 0.2), (8.0, 2.5, 2.7), 0.6, True), egg((57.5, 0, 2.6), (7.0, 5.0, 3.2), 0.6, True),
        egg((34, 0, -7.6), (12, 2.7, 3.6), 0.6, True),
        both(lambda s: egg((37.5, s * 6.2, 0.6), (1.5, 1.2, 0.8), 0.3, True)),
    ]
    luck = bone(parts, 2500, NECK, 170, (1, 0, 0), step=0.5, wear=0.8, kind="skull", put=put)
    for s in (1, -1):  # dried earth at the bottom of the eyes and of the nose
        bone([egg((20.6, s * 5.0, 2.9), (4.4, 2.3, 4.1))], 70, NECK, 170, (1, 0, 0), strip="earth", kind="skull", put=put, luck=luck)
    bone([egg((43.6, 0, 0.0), (3.6, 2.9, 2.9))], 40, NECK, 170, (1, 0, 0), strip="earth", kind="skull", put=put, luck=luck)

    def tooth(at, size, lean, put_, luck_, down):
        # A SQUARE PEG, wider at its root and worn slantwise at its end.
        x, y, z = size
        box = np.array([(i * x * f, j * y * f, k) for k, f in ((0, 1.0), (z * 0.75, 0.96), (z, 0.62)) for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))], float)
        box[8:, 2] += rng.uniform(-0.3, 0.3, 4)
        q = box * (1, 1, -1 if down else 1)
        c, si = math.cos(math.radians(lean)), math.sin(math.radians(lean))
        q = np.stack((q[:, 0] * c - q[:, 2] * si, q[:, 1], q[:, 0] * si + q[:, 2] * c), 1) + at
        t = []
        for i in range(2):
            for j in range(4):
                p, r = i * 4 + j, i * 4 + (j + 1) % 4
                t += [(p, r, r + 4), (p, r + 4, p + 4)]
        t += [(8, 9, 10), (8, 10, 11)]
        t = np.array(t)
        add(put_[0] + q @ put_[1], t[:, ::-1] if down else t, NECK, 170, put_[1][2], put_[1][0], luck=luck_, kind="teeth", flat_shaded=True)

    lost = {(1, 4), (-1, 1)}  # two cheek teeth and three front ones are missing
    for s in (1, -1):
        for i in range(6):
            if (s, i) not in lost:
                tooth((25.6 + 3.15 * i, s * (4.75 - 0.24 * i), -5.2), (1.42, 1.15, 3.0 + rng.uniform(-0.3, 0.3)), rng.uniform(-4, 4), put, luck, True)
    for i, a in enumerate(np.radians((-68, -40, -13, 13, 40, 68))):
        if i != 4:
            tooth((55.0 + 3.1 * math.cos(a), 3.3 * math.sin(a), -5.3), (0.85, 0.85, 4.0), 30, put, luck, True)

    # THE LOWER JAW hangs open by so many degrees about its hinge.
    hinge, open_ = np.array((8.6, 0, -1.6)), math.radians(-5.5)
    c, si = math.cos(open_), math.sin(open_)
    own = np.array(((c, 0, si), (0, 1, 0), (-si, 0, c)))  # rows: where the jaw's own directions go
    jput = (put[0] + (hinge - hinge @ own) @ put[1], own @ put[1])
    parts = [both(lambda s: [
        egg((8.6, s * 7.6, -2.6), (1.5, 2.0, 1.2)),
        seg((9.6, s * 7.3, -3.2), (12.4, s * 6.4, -13.0), (3.9, 1.0), (5.8, 1.1), side=(1, 0, 0), k=1),
        seg((10.8, s * 7.0, -4.0), (12.0, s * 6.9, 1.2), (1.3, 0.8), (0.8, 0.6), side=(1, 0, 0)),
        seg((9.4, s * 6.5, -14.2), (15.0, s * 6.0, -15.6), (1.1, 2.6), (1.1, 2.4)),
        way([(15, s * 6.0, -13.6), (29, s * 4.6, -12.6), (42, s * 2.9, -10.4), (53.5, s * 2.3, -9.0)], [(1.3, 4.5), (1.4, 3.6), (1.3, 2.4), (1.5, 1.8)], k=1)]),
        egg((50, 0, -9.7), (5.2, 2.6, 1.5)), egg((54.6, 0, -8.9), (2.4, 3.7, 1.5))]
    luck = bone(parts, 1050, NECK, 170, (1, 0, 0), step=0.5, wear=0.8, kind="jaw", put=jput)
    for s in (1, -1):
        for i in range(6):
            if (s, i) not in {(1, 1), (-1, 5)}:
                tooth((26.0 + 3.1 * i, s * (4.7 - 0.27 * i), -10.0 + 0.2 * i), (1.40, 1.0, 2.5 + rng.uniform(-0.3, 0.3)), rng.uniform(-4, 4), jput, luck, False)
    for i, a in enumerate(np.radians((-68, -40, -13, 13, 40, 68))):
        if i not in (0, 3):
            tooth((53.4 + 3.0 * math.cos(a), 3.0 * math.sin(a), -8.4), (0.80, 0.82, 3.2), -30, jput, luck, False)
    for s in (1, -1):  # black sinew at the hinge holds the jaw
        h = put[0] + np.array(((10.5, s * 7.8, 1.5), (9.6, s * 8.6, -2.0), (10.6, s * 7.7, -7.0))) @ put[1]
        tube(smooth(h, 5), [1.0, 1.2, 1.2, 1.1, 0.8], 6, NECK, 170, strip="hide", kind="sinew")


def neck():
    line = smooth([(132.5, 0, 163.0), (122, 0, 161), (111, 0, 154.5), (100, 0, 145), (90, 0, 136), (80.5, 0, 130), (72, 0, 128)], 8)
    for i in range(7):
        a, b = line[i], line[i + 1]
        long = np.linalg.norm(b - a) / 2
        put = ((a + b) / 2, frame_of(a - b))
        s_ = lambda make: [make(1), make(-1)]  # noqa: E731
        h = long - 0.5
        if i == 0:  # the atlas: hardly a body, two broad wings
            parts = [seg((-h, 0, 0), (h, 0, 0), (4.2, 3.6), (4.6, 3.8)), s_(lambda s: seg((h - 1.5, s * 5, 0.4), (-h - 0.8, s * 7.4, -0.8), (3.6, 1.0), (3.2, 0.9), k=1.2)), egg((0, 0, 3.4), (2.6, 1.4, 1.6))]
        else:
            tall = (0, 5.2, 3.0, 2.4, 2.6, 3.6, 6.2)[i]
            wing = (0, 5.6, 7.2, 7.6, 7.6, 7.4, 6.4)[i]
            parts = [seg((-h, 0, 0), (0, 0, 0), (3.7, 3.7), (2.7, 2.8)), seg((0, 0, 0), (h, 0, 0), (2.7, 2.8), (3.3, 3.3)), egg((h, 0, 0), (1.8, 2.4, 2.5)),
                     egg((0, 0, 3.0), (h * 0.85, 2.9, 2.2), 1.2),
                     s_(lambda s: seg((h - 1.4, s * 3.0, 2.6), (h + 0.6, s * 3.6, 3.4), 1.5, 1.2)), s_(lambda s: seg((-h + 1.8, s * 3.0, 3.0), (-h - 0.4, s * 4.0, 4.0), 1.6, 1.3)),
                     s_(lambda s: seg((h * 0.5, s * 3.4, -1.4), (h * 0.7, s * wing, -3.0), (2.0, 1.1), (1.5, 0.9), side=(1, 0, 0), k=1.2)),
                     s_(lambda s: seg((-h * 0.2, s * 3.2, -1.2), (-h * 0.9, s * wing * 1.02, -2.4), (2.4, 1.1), (1.7, 0.9), side=(1, 0, 0), k=1.2)),
                     seg((h * (1.0 if i == 1 else 0.3), 0, 3.5), (-h * 0.7, 0, 3.2 + tall), (0.9, 1.7), (0.8, 1.4), k=1.0)]
        bone(parts, 340 if i < 2 else 315, NECK, 85, (1, 0, 0), step=0.5, kind="neck", put=put, stretch=(1, 1.22, 1.22))
    # ONE BLACK CORD of dried gristle runs through all bodies of the neck, a little under their middle, and holds them.
    tube(line + (0, 0, -0.6), [3.1] * 8, 7, NECK, 85, side=(0, 1, 0), strip="hide", kind="sinew")
    for s, j in ((1, 1), (-1, 3), (1, 4), (-1, 5)):  # and strands from wing to wing
        p = smooth([line[j] * 0.45 + line[j + 1] * 0.55 + (0, s * 3.4, 0.6), line[j + 1] + (0, s * 5.0, 1.4), line[j + 1] * 0.5 + line[j + 2] * 0.5 + (0, s * 3.4, 0.4)], 5)
        tube(p, [0.5, 0.8, 0.7, 0.8, 0.5], 5, NECK, 85, side=(0, 1, 0), strip="hide", kind="sinew")
    bone([egg((71.5, 0, 128), (4.2, 3.6, 3.6))], 60, TRUNK, 0, (1, 0, 0), strip="hide", kind="sinew")


# trunk -------------------------------------------------------------------------------------------------------------------------

BACK = np.column_stack((np.linspace(69.0, -36.0, 18), np.zeros(18), np.interp(np.linspace(69.0, -36.0, 18), (-38, -10, 25, 72), (132.0, 129.6, 127.6, 128.0))))
#: How high the upright spine of each back bone reaches.
TIPS = np.interp(BACK[:, 0], (-38, -20, 0, 18, 34, 44, 52, 58, 64, 70), (142.5, 141.5, 142.0, 144.5, 147.6, 149.2, 150.0, 149.0, 145.0, 139.0))


def back():
    s_ = lambda make: [make(1), make(-1)]  # noqa: E731
    for i in range(18):
        x, _, z = BACK[i]
        lean = np.interp(i, (0, 3, 8, 13, 15, 17), (-1.0, -3.0, -6.0, -4.5, 0.0, 1.5))
        tip = TIPS[i]
        if i == 6:
            tip -= 6.5  # one broke off
        if i == 11:
            tip -= 3.5
        wide = 1.75 if i < 11 else 2.1
        out = -1.3 if i == 9 else 0.0  # and one is bent aside
        parts = [seg((x - 2.3, 0, z - 1.6), (x + 2.3, 0, z - 1.6), (2.7, 2.7), (2.8, 2.6)), egg((x, 0, z + 1.4), (2.6, 2.3, 2.0), 1.2),
                 s_(lambda s: seg((x, s * 1.8, z + 1.4), (x - 0.4, s * 5.0, z + 2.6), (1.6, 1.2), (1.3, 1.3), side=(1, 0, 0))),
                 seg((x - 0.2, 0, z + 2), (x + lean, out, tip - 1.4), (wide, 0.85), (wide * 0.86, 0.75), side=(1, 0, 0), k=1.2)]
        if i not in (6, 11):
            parts.append(egg((x + lean, out, tip - 1.2), (1.9, 1.15, 1.3), 0.8))
        bone(parts, 215, TRUNK, 0, (0, 0, 1), (1, 0, 0), step=0.45, kind="back")
    loins = np.column_stack((np.linspace(-41.6, -61.5, 6), np.zeros(6), np.linspace(132.4, 134.0, 6)))
    for i, (x, _, z) in enumerate(loins):
        half = (10.6, 11.6, 12.0, 12.0, 11.4, 9.6)[i]
        ends = {1: half, -1: half}
        if i == 2:
            ends[-1] = 6.2  # broken wings: one right, one left
        if i == 4:
            ends[1] = 8.0
        sweep = (-0.6, -0.3, 0.2, 0.6, 1.0, 1.6)[i]
        parts = [seg((x - 1.4, 0, z - 1.8), (x + 1.4, 0, z - 1.8), (3.0, 2.6)), egg((x, 0, z + 1.4), (2.0, 2.6, 2.0), 1.2),
                 [seg((x, s * 2, z + 0.2), (x + sweep, s * (ends[s] - 1.0), z + 0.2 - (0.9 if s > 0 else 0.4)), (1.45, 0.85), (1.5, 0.75), side=(1, 0, 0), k=1.0) for s in (1, -1)],
                 s_(lambda s: egg((x + 1.0, s * 2.6, z + 2.6), (1.3, 1.0, 1.5))),
                 seg((x, 0, z + 2), (x + 1.2, 0, z + 9.0 - 0.3 * i), (1.5, 0.85), (1.35, 0.8), side=(1, 0, 0), k=1.0)]
        bone(parts, 250, TRUNK, 0, (0, 1, 0), (1, 0, 0), step=0.45, kind="loins")
    parts = [seg((-65, 0, 131.6), (-82, 0, 126.6), (4.6, 2.4), (2.4, 1.8)), s_(lambda s: seg((-65.5, s * 3, 132), (-69, s * 9.0, 132.6), (3.0, 1.5), (3.6, 1.2), side=(1, 0, 0), k=1.5)),
             s_(lambda s: seg((-70, s * 6.0, 131.4), (-82, s * 2.4, 127), (2.6, 1.1), (1.4, 1.0), k=1.2))]
    parts += [seg((-66.5 - 3.6 * j, 0, 132 - j), (-68.6 - 3.9 * j, 0, 140.5 - 2.1 * j), (1.4, 0.8), (1.2, 0.8), side=(1, 0, 0)) for j in range(5)]
    parts += [egg((-71.5 - 4 * j, s * (4.4 - 0.8 * j), 131.6 - 1.2 * j), (1.0, 0.9, 2.2), 0.4, True) for j in range(3) for s in (1, -1)]
    bone(parts, 430, TRUNK, 0, (1, 0, 0), step=0.45, kind="sacrum")
    # THE CORD that holds the back: gristle between all bodies.
    line = np.vstack(((71.5, 0, 126.8), BACK[::3] - (0, 0, 1.4), loins[::3] - (0, 0, 1.6), (-64, 0, 131.8), (-83, 0, 125.4)))
    tube(line, [2.4] * (len(line) - 1) + [1.6], 7, TRUNK, 0, side=(0, 1, 0), strip="hide", kind="sinew")


#: Which ribs end early (where along them, 0 to 1) and which are gone altogether: (side, number from 1).
BROKEN = {(1, 7): 0.46, (1, 12): 0.62, (-1, 10): 0.36, (-1, 11): 0.55}
GONE = {(-1, 15), (1, 16)}
HALF = np.interp(np.arange(1, 19), (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 13, 16, 18), (8, 10, 12, 13.6, 15.4, 18.2, 22.2, 25.6, 27, 27, 26.2, 23.6, 20.5))


def rib_line(i, s):
    """Rib number i (1 to 18) on side s, as a function of nothing: its points from the back bone to its lower end."""
    x, _, z = BACK[i - 1]
    w = HALF[i - 1]
    f = (i - 1) / 17
    if i <= 8:  # down to the breastbone
        t = (i - 1) / 7
        ex, ey, ez = 68 - 56 * t, 2.6 + 0.6 * t, 85.5 - 16.5 * t
        low = 1.0
    else:
        t = (i - 9) / 9
        ex, ey, ez = 3.0 - 61 * t, w * (0.50 + 0.38 * t), 66 + 29 * t**0.9
        low = 0.0
    back_ = x - ex
    drop = z - ez
    pts = [(x + 0.6, 2.6, z + 1.6), (x - 0.6 - 0.02 * back_, 0.36 * w + 1.6, z + 3.0 - 1.2 * (1 - f)), (x - 0.10 * back_ - 1.0, 0.78 * w, z - 0.10 * drop), (x - 0.30 * back_ - 1.0, w, z - 0.40 * drop),
           (x - 0.62 * back_, 0.93 * w, z - 0.72 * drop)]
    pts.append((ex + 0.10 * back_, 0.62 * w + 0.2 * low, ez + 0.10 * drop) if low else (ex, ey + 0.10 * w, ez))
    if low:
        pts.append((ex, ey, ez))
    return np.array(pts) * (1, s, 1)


def ribs():
    lines = {}
    for i in range(1, 19):
        for s in (1, -1):
            if (s, i) in GONE:
                continue
            fine = smooth(rib_line(i, s), 60)
            fine[:, 0] += rng.normal(0, 0.25) + rng.normal(0, 0.5) * np.linspace(0, 1, 60) ** 2
            fine[:, 1] += s * rng.normal(0, 0.35) * np.sin(np.linspace(0, np.pi, 60))
            end = BROKEN.get((s, i))
            part = fine[: round(60 * end)] if end else fine
            rings = max(5, round(8.7 * (end or 1) * (0.8 if i < 4 else 1)))
            t = np.linspace(0, 1, rings)
            at = part[np.round(t**0.9 * (len(part) - 1)).astype(int)]
            big = 1.12 if 4 < i < 14 else 0.98
            w = np.interp(t * (end or 1), (0, 0.10, 0.25, 0.6, 0.9, 1.0), (1.35, 1.25, 1.35, 1.65, 1.60, 1.35)) * big
            h = np.interp(t * (end or 1), (0, 0.10, 0.25, 0.6, 1.0), (1.35, 1.10, 0.90, 0.85, 0.95)) * big
            tube(at, np.column_stack((w, h)), 7, TRUNK, 0, side=(1, 0, 0), kind="ribs", torn=(0, 2.4 if end else 0), start=0.3)
            lines[s, i] = part
    # THE BREASTBONE: a keel in front, flat behind, in pieces that have grown together.
    keel = [(70, 0, 87), (62, 0, 82.4), (50, 0, 77.6), (38, 0, 73.8), (24, 0, 70.2), (10, 0, 67.6)]
    parts = [way(keel, [(1.4, 2.6), (1.5, 3.2), (1.8, 3.0), (2.4, 2.3), (3.0, 1.7), (3.0, 1.3)], k=0.8), egg((6, 0, 67.2), (3.4, 2.6, 0.9))]
    parts += [egg((x, s * 3.0, z), (0.8, 1.5, 3.6), 0.5, True) for x, z in ((56, 80), (44, 75.6), (31, 72), (17, 69)) for s in (1, -1)]
    bone(parts, 330, TRUNK, 0, (1, 0, 0), step=0.5, kind="breastbone")
    # BLACK STRIPS of what once lay between the ribs hold them to each other, also the free and the broken ones.
    webs = [(1, 1, 2, 0.45), (1, 3, 4, 0.7), (1, 7, 8, 0.40), (1, 8, 9, 0.80), (1, 9, 10, 0.86), (1, 11, 12, 0.5), (1, 12, 13, 0.55), (1, 13, 14, 0.88), (1, 17, 18, 0.7),
            (-1, 1, 2, 0.5), (-1, 3, 4, 0.6), (-1, 5, 6, 0.8), (-1, 8, 9, 0.84), (-1, 9, 10, 0.28), (-1, 10, 11, 0.30), (-1, 11, 12, 0.48), (-1, 13, 14, 0.7), (-1, 16, 17, 0.62), (-1, 17, 18, 0.8)]
    for s, i, j, t in webs:
        a, b = lines[s, i], lines[s, j]
        ti = min(t / BROKEN.get((s, i), 1.0), 0.92)
        tj = min(t / BROKEN.get((s, j), 1.0), 0.92)
        p, q = a[int(ti * (len(a) - 1))], b[int(tj * (len(b) - 1))]
        mid = (p + q) / 2 * (1, 0.985, 1) - (0, 0, rng.uniform(0.3, 1.4))
        tube(smooth([p, mid, q], 4), [(2.0, 0.75), (0.9, 0.5), (1.0, 0.5), (2.1, 0.75)], 5, TRUNK, 0, side=(0, 0, 1), strip="hide", kind="sinew")
    return lines


def blades():
    for s in (1, -1):
        top, joint = np.array((50.0, s * 14.6, 141.0)), np.array((71.0, s * 18.4, 103.0))
        e = unit(joint - top)
        across = unit(np.cross((0, s, 0), e))  # along the blade's upper edge
        across = across * np.sign(across[0])
        at = lambda t, w=0.0, o=0.0: top + (joint - top) * t + across * w + np.array((0, s * o, 0))  # noqa: E731
        parts = [seg(at(0.02), at(0.45), (10.2, 0.95), (6.2, 0.95), side=across, k=1.0), seg(at(0.45), at(0.92), (6.2, 0.95), (3.0, 1.7), side=across, k=1.0),
                 seg(at(0.10, 1.4, 1.2), at(0.78, 0.6, 2.2), (0.8, 1.7), (0.8, 1.9), side=across, k=0.8), egg(at(0.45, 1.0, 3.0), (1.6, 1.3, 2.6)),
                 egg(at(1.0), (3.9, 3.4, 3.4), 1.2), seg(at(0.90, 2.6, 0), at(0.96, 4.2, 0), 1.7, 1.5)]
        if s > 0:
            parts += [egg(at(-0.10, -8.5), (5.0, 3.0, 4.4), 0.4, True)]  # a corner is broken out of the left one
        else:
            parts += [egg(at(0.30, -3.6), (1.7, 3.0, 2.2), 0.4, True), egg(at(-0.12, 4.0), (2.4, 3.0, 3.4), 0.4, True)]  # the right one has a hole
        bone(parts, 370, TRUNK, 0, joint - top, across, step=0.5, kind="blades")
        # STRAPS of sinew from the blade's edge to the withers and inward to the ribs hold it.
        for w, x in ((-4.5, 42.0), (4.5, 57.0)):
            a, b = at(0.05, w), np.array((x, s * 1.0, 141.0))
            tube(smooth([a, (a + b) / 2 + (0, s * 1.0, 1.2), b], 4), [(2.2, 0.8), (1.0, 0.6), (1.0, 0.6), (1.9, 0.8)], 6, TRUNK, 0, side=(1, 0, 0), strip="hide", kind="sinew")


def pelvis():
    parts = []
    for s in (1, -1):
        # THE LEFT HIP POINT is chipped.
        tip = (-59.0, s * 23.0, 133.6) if s > 0 else (-58.0, s * 25.0, 133.6)
        joint = (-79.6, s * 14.0, 109.0)
        parts += [seg((-78, s * 13.4, 111.5), (-68.5, s * 14.5, 127.5), (3.0, 2.4), (5.6, 1.5), side=(0.4, 0.8, -0.3), k=1.5),
                  seg((-65.5, s * 7.0, 137.4), tip, (3.6, 1.2), (3.2, 1.7), side=(0.75, 0, 0.6), k=1.5),
                  seg((-62.6, s * 14.5, 135.2), (-74.0, s * 13.8, 119.0), (10.0, 1.25), (3.4, 2.1), side=(0.35, s * 0.93, -0.25), k=1.2),
                  egg((-65.5, s * 5.2, 138.6), (3.0, 1.8, 2.8)), egg(tip, (2.9, 2.4, 3.4) if s < 0 else (2.3, 1.8, 2.4)),
                  egg(joint, (5.2, 4.2, 5.2), 1.2), egg((-80.5, s * 18.4, 107.6), (3.6, 3.2, 3.6), 0.4, True),
                  seg((-81, s * 13.6, 110.5), (-102.5, s * 11.0, 112.6), (1.7, 2.6), (2.4, 2.2), k=1.2), seg((-101.5, s * 9.6, 112.6), (-105.0, s * 14.0, 113.4), (2.2, 2.4), (1.8, 1.8), side=(1, 0, 0)),
                  seg((-79, s * 11.6, 105.6), (-80.5, 0, 101.0), (2.0, 1.6), (2.6, 1.6), side=(1, 0, 0), k=1.2), seg((-99.5, s * 8.0, 110.4), (-94, 0, 103.6), (3.2, 1.3), (3.6, 1.4), side=(1, 0, 0), k=1.2),
                  seg((-80.5, s * 1.4, 101.2), (-94, s * 1.4, 103.6), (2.2, 1.3), k=1.0)]
    parts += [egg((-65.0, 17.0, 141.2), (2.4, 2.6, 3.2), 0.4, True)]
    bone(parts, 1150, TRUNK, 0, (0, 1, 0), (1, 0, 0), step=0.55, kind="pelvis")
    for s in (1, -1):  # the joint between pelvis and sacrum
        tube(smooth([(-64.5, s * 4.6, 137.0), (-67.0, s * 6.6, 134.6), (-70.0, s * 6.0, 132.0)], 4), [1.4, 1.7, 1.6, 1.2], 7, TRUNK, 0, side=(0, 1, 0), strip="hide", kind="sinew")


def tail():
    line = smooth([(-83.5, 0, 125.0), (-90, 0.4, 123.6), (-98, 0.8, 120.6), (-107, 0.6, 117.4), (-114, -0.8, 114.0), (-122, -3.0, 109.6), (-131, -4.4, 105.0)], 15)
    for i in range(14):
        a, b = line[i], line[i + 1]
        half, r = np.linalg.norm(b - a) / 2 - 0.12, 2.0 - 0.092 * i
        put = ((a + b) / 2, frame_of(a - b))
        parts = [seg((-half, 0, 0), (half, 0, 0), r * 0.70), egg((-half + 0.35, 0, 0), (0.9, r * 1.04, r)), egg((half - 0.35, 0, 0), (0.9, r * 1.08, r))]
        if i < 7:
            parts += [seg((0, 0, 0), (-0.4, s * (4.8 - 0.42 * i), 0), (1.2, 0.8), (0.8, 0.7), side=(1, 0, 0)) for s in (1, -1)] + [seg((0, 0, 0), (-0.6, 0, r + 1.9 - 0.2 * i), (1.0, 0.7), (0.8, 0.6), side=(1, 0, 0))]
        middle = a[0] <= POINTS[TAIL][1][0] + 1.0
        bone(parts, 76 if i < 7 else 46, TAIL, 170 if middle else 85, (1, 0, 0), step=0.33, wear=0.5, kind="tail", put=put)
    for part, turns in ((line[:9], 85), (line[7:], 170)):
        tube(part[:: 2] if len(part) % 2 else np.vstack((part[::2], part[-1:])), np.linspace(1.1, 0.8, len(part[::2]) + (0 if len(part) % 2 else 1)), 6, TAIL, turns, side=(0, 1, 0), strip="hide", kind="sinew")


# legs --------------------------------------------------------------------------------------------------------------------------


def hoof(cx, y, s, group, chip, luck):
    """Dark horn, thick, hollow below, with a piece broken out of its edge (`chip`: at which angle)."""
    n = 12
    a = np.arange(n) / n * 2 * np.pi
    rag = np.clip(1.6 - np.abs((a - chip + np.pi) % (2 * np.pi) - np.pi) / 0.42, 0, 1)
    rings = []
    for size, back_, z in ((0.0, 0.6, 2.0), (0.66, 0.4, 1.5), (0.84, 0.1, 0.25), (1.0, 0.0, 0.0), (0.97, 0.3, 2.0), (0.80, 2.3, 7.6), (0.70, 2.7, 8.7), (0.0, 2.7, 8.9)):
        x = np.maximum(6.7 * np.cos(a), -5.4) * size - back_
        yy = 6.1 * np.sin(a) * size * (1 - 0.10 * np.cos(a))
        zz = z + (2.1 * rag if z in (0.0, 0.25) else 0) + (0.12 * np.sin(3 * a + chip) if z > 3 else 0)
        rings.append(np.column_stack((cx + x, y + yy, np.broadcast_to(zz, n))))
    spots = np.vstack(rings)
    tris = []
    for i in range(len(rings) - 1):
        for j in range(n):
            p, q = i * n + j, i * n + (j + 1) % n
            tris += [(p, q, q + n), (p, q + n, p + n)]
    add(spots, tris, group, 255, (0, 0, 1), (1, 0, 0), "hide", None, luck, "hooves")


def wraps(at, r, group, turns, line, many=2):
    """Dry black sinew round a joint: a lump in the gap, and strands that hug its outside along the leg."""
    at = np.asarray(at, float)
    bone([egg(at, (r * 0.86, r * 0.92, r * 0.86))], 30, group, turns, (0, 0, 1), strip="hide", kind="sinew", wear=2.0)
    e = unit(line)
    one = unit(np.cross(e, (0.2, 1, 0.1)))
    two = np.cross(e, one)
    for k in range(many):
        a = rng.uniform(-0.4, 0.4) + k * 2 * np.pi / many + 0.6
        o = lambda t: math.cos(t) * one + math.sin(t) * two  # noqa: E731
        p = smooth([at - e * r * 1.35 + o(a) * r * 0.62, at + o(a + 0.35) * r * 1.0, at + e * r * 1.35 + o(a + 0.7) * r * 0.60], 4)
        tube(p, [(0.8, 0.4), (1.5, 0.6), (1.5, 0.6), (0.7, 0.4)], 5, group, turns, side=np.cross(e, o(a)), strip="hide", kind="sinew")


def fore(s):
    g = 108 if s > 0 else 144
    y = lambda v: s * v  # noqa: E731
    bone([seg((70.5, y(18), 97), (61, y(17.7), 88), (3.6, 3.5), (2.7, 2.7)), seg((61, y(17.7), 88), (54, y(17.2), 81.5), (2.7, 2.7), (3.5, 3.0)),
          egg((69.0, y(17.6), 98.6), 4.4), egg((73.4, y(18.8), 97.0), (2.6, 3.8, 3.2)), seg((67.5, y(20.6), 95), (62.5, y(20.4), 90.5), (1.2, 1.4), (1.0, 1.0)),
          seg((53.0, y(14.2), 80.4), (53.0, y(20.0), 80.4), 3.3, 3.1), egg((49.6, y(17.0), 83.0), (1.8, 1.5, 2.0), 0.4, True)], 300, g, 85, (-0.7, 0, -0.7), step=0.5, kind="fore legs", fat=0.3)
    bone([seg((53, y(16.9), 76), (53.6, y(16.7), 60), (3.3, 2.6), (2.3, 2.0)), seg((53.6, y(16.7), 60), (54.0, y(16.2), 46.6), (2.3, 2.0), (3.2, 2.4)), egg((53.0, y(16.9), 76.6), (3.1, 4.3, 2.0)), egg((54.0, y(16.2), 46.4), (3.0, 3.9, 2.0)),
          seg((46.8, y(16.4), 86.4), (48.6, y(16.4), 76), (1.1, 2.7), (1.0, 2.0)), seg((48.6, y(16.4), 76), (51.6, y(16.6), 62), (1.0, 2.0), (0.7, 0.9)), egg((46.2, y(16.4), 87.4), (2.2, 1.6, 1.8))],
         330, g, 85, (0, 0, 1), step=0.5, kind="fore legs", fat=0.3)
    # THE KNEE: two rows of small bones, the pea bone behind.
    parts = [egg((54.2 + dx, y(16.1 + dy), z), (2.3, 1.75, 1.6), 0.35) for z in (43.2, 40.4) for dx, dy in ((0.7, 0.0), (0.0, 2.2), (0.0, -2.2), (-1.4, 0.6))]
    bone([parts, egg((49.6, y(17.0), 43.4), (2.2, 1.1, 2.2))], 190, g, 170, (0, 0, 1), step=0.42, wear=0.5, kind="fore legs", fat=0.3)
    bone([seg((54.2, y(16.0), 37.6), (54.6, y(15.8), 28), (2.7, 2.2), (2.0, 1.8)), seg((54.6, y(15.8), 28), (55.0, y(15.6), 19.0), (2.0, 1.8), (2.9, 2.2)), egg((54.2, y(16.0), 37.8), (2.5, 3.4, 1.5)),
          seg((55, y(13.6), 18.0), (55, y(17.6), 18.0), 2.3), [seg((51.9, y(16 + d), 37), (52.9, y(15.8 + d), 25), 0.85, 0.5) for d in (1.7, -1.7)], [egg((51.4, y(15.6 + d), 17.0), (1.3, 1.1, 1.8)) for d in (1.3, -1.3)]],
         220, g, 170, (0, 0, 1), step=0.42, wear=0.6, kind="fore legs", fat=0.3)
    bone([seg((56.0, y(15.6), 15.4), (59.2, y(15.6), 10.4), (2.8, 2.2), (2.2, 1.8)), seg((59.4, y(15.6), 10.2), (61.2, y(15.6), 7.4), (2.8, 2.1), (2.6, 2.0)), egg((55.9, y(15.6), 15.4), (2.2, 3.2, 1.9))],
         130, g, 255, (0.5, 0, -0.8), step=0.42, wear=0.6, kind="fore legs", fat=0.3)
    hoof(64.0, y(15.6), s, g, 1.2 if s > 0 else 4.4, None)
    wraps((71.6, y(18.2), 100.4), 4.1, g, 85, (0.5, 0, -0.8))
    wraps((52.4, y(16.8), 78.6), 3.7, g, 85, (0, 0, 1))
    wraps((54.0, y(16.1), 44.6), 3.2, g, 170, (0, 0, 1), 2)
    wraps((55.4, y(15.6), 16.6), 2.6, g, 255, (0, 0, 1), 1)


def hind(s):
    g = 180 if s > 0 else 216
    y = lambda v: s * v  # noqa: E731
    parts = [egg((-80.2, y(16.2), 107.4), 3.5), seg((-79.5, y(17.0), 107), (-80.0, y(20.0), 104.0), 2.5, 3.2), egg((-85.0, y(20.4), 109.0), (2.7, 2.2, 4.4)),
             seg((-79.6, y(19.8), 103.5), (-68, y(19.4), 90.5), (3.2, 3.1), (2.7, 2.7)), seg((-68, y(19.4), 90.5), (-59.6, y(18.2), 81.6), (2.7, 2.7), (3.9, 3.6)), seg((-75.0, y(22.0), 98.5), (-72.5, y(23.0), 95.0), (1.4, 1.5), (1.1, 1.0)),
             seg((-59.6, y(15.6), 79.8), (-59.6, y(20.8), 79.8), 3.8, 3.6), seg((-55.4, y(16.6), 83.4), (-54.4, y(16.6), 79.6), 1.6), seg((-55.4, y(19.6), 83.0), (-54.6, y(19.6), 79.6), 1.4), egg((-62.6, y(18.2), 77.4), (2.4, 1.1, 2.6), 0.4, True)]
    bone(parts, 400, g, 85, (0.6, 0, -0.8), step=0.5, kind="hind legs", fat=0.35)
    bone([egg((-52.0, y(18.2), 81.6), (1.6, 2.3, 2.6))], 44, g, 85, (0, 0, 1), kind="hind legs", fat=0.35)
    parts = [seg((-59.5, y(18.0), 74.4), (-72, y(17.4), 65.6), (4.0, 3.2), (2.4, 2.2)), seg((-72, y(17.4), 65.6), (-86.6, y(16.6), 55.4), (2.4, 2.2), (3.1, 2.4)), seg((-59.0, y(15.2), 75.2), (-59.0, y(20.8), 75.2), 2.6, 2.6), egg((-57.0, y(18.4), 73.0), (2.2, 1.7, 2.6)),
             egg((-87.2, y(16.6), 55.0), (2.3, 3.7, 2.4))]
    if s > 0:
        parts.append(seg((-63, y(21.6), 74), (-74, y(19.6), 65.5), 1.0, 0.5))  # the splint bone beside it is lost on the right
    bone(parts, 300, g, 170, (-0.8, 0, -0.6), step=0.5, kind="hind legs", fat=0.35)
    # THE HOCK with the heel bone standing up and back.
    bone([egg((-89.0, y(16.6), 51.8), (3.3, 3.2, 3.2)), seg((-90.6, y(17.4), 50.0), (-97.2, y(17.0), 60.2), (1.9, 2.6), (1.5, 1.9), k=1.2), egg((-97.8, y(17.0), 61.2), (2.3, 1.9, 1.9)), egg((-90.2, y(16.4), 47.4), (3.0, 3.4, 1.4), 0.5), egg((-90.4, y(16.4), 45.2), (2.9, 3.3, 1.1), 0.4)],
         250, g, 255, (0, 0, 1), step=0.45, wear=0.7, kind="hind legs", fat=0.35)
    bone([seg((-90.6, y(16.4), 42.6), (-91.2, y(16.2), 31), (2.6, 2.4), (2.0, 2.0)), seg((-91.2, y(16.2), 31), (-91.8, y(16.0), 20.4), (2.0, 2.0), (2.9, 2.3)), egg((-90.6, y(16.4), 43.0), (2.7, 3.2, 1.4)), seg((-91.8, y(14.0), 19.4), (-91.8, y(18.0), 19.4), 2.3),
          [seg((-93.2, y(16.3 + d), 42), (-93.4, y(16.0 + d), 28), 0.9, 0.5) for d in (1.8, -1.8)], [egg((-95.4, y(16.0 + d), 18.4), (1.3, 1.1, 1.8)) for d in (1.3, -1.3)]], 220, g, 255, (0, 0, 1), step=0.42, wear=0.6, kind="hind legs", fat=0.35)
    bone([seg((-90.8, y(16), 16.2), (-87.2, y(16), 10.6), (2.8, 2.2), (2.2, 1.8)), seg((-86.8, y(16), 10.2), (-85, y(16), 7.4), (2.8, 2.1), (2.6, 2.0)), egg((-90.9, y(16), 16.0), (2.2, 3.2, 1.9))], 130, g, 255, (0.5, 0, -0.8), step=0.42, wear=0.6, kind="hind legs", fat=0.35)
    hoof(-82.0, y(16.0), s, g, 5.0 if s > 0 else 1.7, None)
    wraps((-80.4, y(17.0), 107.6), 4.0, g, 85, (0.3, 0.3, -0.8))
    wraps((-58.4, y(18.0), 77.4), 4.3, g, 85, (0, 0, 1))
    wraps((-88.6, y(16.6), 53.4), 3.4, g, 255, (0, 0, 1), 1)
    wraps((-91.4, y(16.0), 17.8), 2.6, g, 255, (0, 0, 1), 1)


# what hangs and clings -------------------------------------------------------------------------------------------------------------


def linen(points, widths, looks, group, turns, seed, luck=None):
    """A torn strip, half a centimetre thick: its edges are ragged and its end hangs in two tongues."""
    r = np.random.default_rng(seed)
    n = len(widths)
    line = smooth(points, n)
    e = unit(np.gradient(line, axis=0))
    o = np.array([np.array(looks[0], float) * (1 - t) + np.array(looks[1], float) * t for t in np.linspace(0, 1, n)])
    side = unit(np.cross(e, o))
    out = np.cross(side, e)
    across = np.array((-1.0, -0.45, 0.1, 0.55, 1.0))
    m = len(across)
    fold = np.array((0.0, 0.8, -0.5, 0.7, -0.2)) * 1.1
    top = np.zeros((n, m, 3))
    for i in range(n):
        w = widths[i] * (across + np.r_[r.uniform(-0.05, 0.30), 0, 0, 0, -r.uniform(-0.05, 0.30)])
        top[i] = line[i] + w[:, None] * side[i] + (fold * np.sin(i * 0.9 + seed))[:, None] * out[i]
    top[-1] += e[-1] * (np.array((3.4, 1.0, -3.6, 0.2, 5.0)) * r.uniform(0.6, 1.2))[:, None]
    top[-2] += e[-1] * (np.array((0.8, 0.2, -2.2, 0.0, 1.0)))[:, None]
    low = top - out[:, None] * 0.55
    spots = np.vstack((top.reshape(-1, 3), low.reshape(-1, 3)))
    k, tris = n * m, []
    q = lambda a, b, c, d: tris.extend(((a, b, c), (a, c, d)))  # noqa: E731
    for i in range(n - 1):
        for j in range(m - 1):
            a, b, c, d = i * m + j, i * m + j + 1, (i + 1) * m + j + 1, (i + 1) * m + j
            q(a, b, c, d)
            q(k + a, k + d, k + c, k + b)
        a, d = i * m, (i + 1) * m
        q(a, d, k + d, k + a)
        a, d = i * m + m - 1, (i + 1) * m + m - 1
        q(a, k + a, k + d, d)
    for i in (0, n - 1):
        for j in range(m - 1):
            a, b = i * m + j, i * m + j + 1
            q(*((a, k + a, k + b, b) if i == 0 else (a, b, k + b, k + a)))
    # ITS FACES must look outward whichever way the strip runs.
    a, b, c = spots[tris[0][0]], spots[tris[0][1]], spots[tris[0][2]]
    if np.cross(b - a, c - a) @ out[0] < 0:
        tris = [t[::-1] for t in tris]
    add(spots, tris, group, turns, line[-1] - line[0], side[0], "linen", None, luck, "linen")


def hangings(lines):
    def over(s, i, t0, tail_, wide, seed):
        """Laid over a rib from inside, down its outside and back in the wind."""
        c = lines[s, i]
        p = c[int(t0 * 59)]
        o = unit((0, p[1], (p[2] - 104) * 0.7))
        start = p - o * 1.6 + (2.4, 0, 0)
        pts = [start + (0.6, 0, -4.0), start + (1.6, 0, 1.0) + o * 0.6, p + o * 1.7 + (0.4, 0, 1.2)] + [p + o * (1.9 + a * 0.10) + np.array(q) for a, q in zip(range(9), tail_)]
        linen(pts, np.interp(np.linspace(0, 1, 8), (0, 0.2, 0.7, 1), (wide * 0.7, wide, wide * 0.9, wide * 0.55)), (o, unit(o + (0, 0, 0.5))), TRUNK, 0, seed)

    over(1, 8, 0.52, [(-7, 0.2, -2), (-16, 0.4, -5), (-25, -0.2, -11), (-32, 0.6, -13)], 3.8, 3)
    over(-1, 6, 0.46, [(-6, -2.0, -3), (-14, -5.0, -8), (-22, -8.0, -12)], 3.4, 5)
    over(-1, 13, 0.60, [(-6, 0.5, -3), (-13, 1.0, -8), (-20, 1.0, -15), (-25, 0.5, -19)], 3.6, 8)
    # TWO ON THE NECK: each lies over a bone's back between its wings and streams away behind.
    linen([(113, -6.5, 150.0), (112.5, -5.0, 160.0), (110.5, 1.0, 162.8), (108, 7.0, 157.0), (104, 9.6, 149.0), (98, 10.6, 142.0), (91, 11.4, 138.5)], [2.3, 2.9, 3.0, 2.8, 2.5, 1.8], ((0, -0.8, 0.6), (0, 0.6, 0.8)), NECK, 85, 11)
    linen([(92, 6.0, 133.0), (91.5, 5.0, 141.5), (89.0, -1.0, 144.4), (87, -7.0, 139.0), (82, -9.6, 131.0), (75, -10.6, 125.5)], [1.8, 2.3, 2.5, 2.5, 2.3, 2.0, 1.4], ((0, 0.8, 0.6), (0, -0.6, 0.8)), NECK, 85, 14)
    # BLACK EARTH that came up with it: on the breastbone, between the ribs, on the pelvis.
    for c, r, most in (((33, 1.5, 76.6), (9.5, 5.0, 3.6), 120), ((14, -2.0, 72.4), (7.5, 5.5, 3.4), 110), ((52, 0.5, 82.4), (5.5, 3.6, 2.6), 70), ((-88, 1.0, 106.6), (5.0, 4.4, 2.6), 70)):
        c = np.array(c, float)
        lumps = [egg(c + rng.uniform(-0.75, 0.75, 3) * r, np.array(r) * rng.uniform(0.35, 0.6), 1.0) for _ in range(5)]
        bone([egg(c, r), lumps], most, TRUNK, 0, (1, 0, 0), step=0.7, wear=5.0, strip="earth", kind="earth")


# the gallop ----------------------------------------------------------------------------------------------------------------------


def turned(p, about, degrees):
    """Turn (x, z) about a point; positive carries what lies below the point forward."""
    a = np.radians(degrees)
    q = p - np.asarray(about)
    return np.stack((q[..., 0] * np.cos(a) - q[..., 1] * np.sin(a), q[..., 0] * np.sin(a) + q[..., 1] * np.cos(a)), -1) + np.asarray(about)


def leg_at(point, abc, points, height, pitch):
    p = np.broadcast_to(np.asarray(point, float), (len(height), 2))
    for k in (2, 1, 0):
        p = turned(p, points[k], abc[:, k])
    return turned(p, PIVOT, pitch) + np.stack((0 * height, height), 1)


LANDS = {180: 0, 216: 2, 108: 5, 144: 8}  # the phase at which each hoof lands; it stands until three phases later
SOLE = {108: (58.6, 70.7), 144: (58.6, 70.7), 180: (-87.4, -75.3), 216: (-87.4, -75.3)}
#: What each joint should be about at so many phases after landing (from 4 to 15; before that the ground decides).
WISH_FORE = {"A": ((4, -20), (6, 2), (8, 24), (10, 36), (12, 38), (14, 33)), "B": ((4, -42), (6, -80), (8, -82), (10, -56), (12, -22), (14, -3)), "C": ((4, -48), (6, -60), (8, -50), (10, -34), (12, -20), (14, -22))}
WISH_HIND = {"A": ((4, -22), (6, 2), (8, 28), (10, 44), (12, 48), (14, 40)), "B": ((4, 0), (6, -34), (8, -36), (10, -20), (12, -2), (14, 6)), "C": ((4, 4), (6, 34), (8, 40), (10, 26), (12, 4), (14, -14))}


def gallop():
    """The angles of all joints at 16 phases, found so that a standing hoof keeps its place on the ground while the body runs 930 cm a second."""
    phases = np.arange(16) / 16
    want_z = -5.0 + 6.0 * np.cos(2 * np.pi * (phases - 0.86))
    want_p = 0.6 + 4.6 * np.cos(2 * np.pi * (phases - 0.06))
    groups = list(LANDS)
    step = SPEED * STRIDE_S / 16

    def open_(v):
        return v[:16], v[16:32], {g: v[32 + 48 * n : 80 + 48 * n].reshape(16, 3) for n, g in enumerate(groups)}, v[224:]

    def residual(v):
        z, p, legs, places = open_(v)
        out = [(z - want_z) * 0.35, (p - want_p) * 0.45, (np.roll(z, 1) - 2 * z + np.roll(z, -1)) * 0.35, (np.roll(p, 1) - 2 * p + np.roll(p, -1)) * 0.35]
        for n, g in enumerate(groups):
            abc, points, (heel, toe) = legs[g], POINTS[g], SOLE[g]
            h, t = leg_at((heel, 0), abc, points, z, p), leg_at((toe, 0), abc, points, z, p)
            stand = (LANDS[g] + np.arange(4)) % 16
            out.append((t[stand, 0] + step * np.arange(4) - places[n]) * 2.0)  # it does not slide
            low = np.minimum(h[stand, 1], t[stand, 1])
            out.append((low - np.array((0.3, 0.0, 0.0, 0.0))) * 3.0)
            out.append(np.minimum(h[stand, 1], 0) * 4 + np.minimum(t[stand, 1], 0) * 4)
            tilt = np.degrees(np.arctan2(t[stand, 1] - h[stand, 1], t[stand, 0] - h[stand, 0]))
            out.append((tilt - np.array((2.0, 0.0, -8.0, -46.0) if g < 150 else (1.0, 0.0, -12.0, -44.0))) * np.array((0.25, 0.25, 0.12, 0.08)))
            rest = np.setdiff1d(np.arange(16), stand)
            after = (rest - LANDS[g]) % 16
            clear = np.interp(after, (4, 6, 13, 15), (6.0, 14.0, 12.0, 5.0))
            out.append(np.minimum(np.minimum(h[rest, 1], t[rest, 1]) - clear, 0) * 1.5)
            half = (abc + np.roll(abc, -1, 0)) / 2  # between two phases too
            hz, hp = (z + np.roll(z, -1)) / 2, (p + np.roll(p, -1)) / 2
            for end in (heel, toe):
                out.append(np.minimum(leg_at((end, 0), half, points, hz, hp)[:, 1] + 0.2, 0) * 3.0)
            wish = WISH_FORE if g < 150 else WISH_HIND
            for k, name in enumerate("ABC"):
                for m, angle in wish[name]:
                    out.append((abc[(LANDS[g] + m) % 16, k : k + 1] - angle) * 0.10)
            if g < 150:
                out.append(np.maximum(abc[:, 1] - 9, 0) * 1.0)  # a knee hardly bends forward
            out.append(((np.roll(abc, 1, 0) - 2 * abc + np.roll(abc, -1, 0)) * 0.045).ravel())
        return np.concatenate(out)

    v = np.zeros(228)
    v[:16], v[16:32] = want_z, want_p
    for n, g in enumerate(groups):
        wish = WISH_FORE if g < 150 else WISH_HIND
        first = {"A": (24, 8, -8, -24), "B": (0, 2, 2, -4), "C": (-22, -8, 4, -26)} if g < 150 else {"A": (34, 14, -4, -20), "B": (10, 4, 6, 14), "C": (-40, -20, -14, -30)}
        for k, name in enumerate("ABC"):
            keys = [*enumerate(first[name]), *wish[name], (16, first[name][0])]
            v[32 + 48 * n : 80 + 48 * n].reshape(16, 3)[:, k] = np.interp((np.arange(16) - LANDS[g]) % 16, *zip(*keys))
        v[224 + n] = SOLE[g][1] + 45
    damp = 1.0
    now = residual(v)
    for _ in range(120):
        jac = np.stack([(residual(v + 1e-4 * e) - now) / 1e-4 for e in np.eye(228)], 1)
        go = np.linalg.solve(jac.T @ jac + damp * 0.01 * np.eye(228), -jac.T @ now)
        other = residual(v + go)
        if other @ other < now @ now:
            better = now @ now - other @ other
            v, now, damp = v + go, other, max(damp * 0.4, 1e-3)
            if better < 1e-5:
                break
        else:
            damp *= 4
    z, p, legs, _ = open_(v)
    z = z + 0.15  # straight from one phase to the next a hoof dips by a millimetre or two more
    for n, g in enumerate(groups):
        t = leg_at((SOLE[g][1], 0), legs[g], POINTS[g], z, p)[(LANDS[g] + np.arange(4)) % 16]
        print("HORSE slides", NAMES[g], np.round(t[:, 0] + step * np.arange(4) - v[224 + n], 2), "height", np.round(t[:, 1], 2))
    turn_ = 2 * np.pi * phases
    # THE NECK reaches forward and down as the fore legs land, and comes up while all four are in the air; the skull holds against it, the tail follows late.
    neck_a = -3.0 - p * 0.6 - 7.0 * np.cos(turn_ - 2 * np.pi * 0.46)
    skull_b = 2.0 - p * 0.3 + 6.5 * np.cos(turn_ - 2 * np.pi * 0.50)
    tail_a = -5.0 + 9.0 * np.cos(turn_ - 2 * np.pi * 0.30)
    tail_b = -2.0 + 13.0 * np.cos(turn_ - 2 * np.pi * 0.50)
    angles = {NECK: np.column_stack((neck_a, skull_b, 0 * p)), TAIL: np.column_stack((tail_a, tail_b, 0 * p)), **{g: legs[g] for g in sorted(legs)}}
    return z, p, angles


def posed(spots, group, turns, points, z, p, angles):
    """What the game's material does: `points` holds A, B and C of every corner as the file carries them."""
    q = spots[:, [0, 2]].astype(float)
    level = np.round(turns / 85).astype(int)
    for g, abc in angles.items():
        for k in (2, 1, 0):
            m = (np.abs(group - g) < 5) & (level > k)
            q[m] = turned(q[m], points[k][m], abc[k])
    q = turned(q, PIVOT, p) + (0, z)
    return np.column_stack((q[:, 0], spots[:, 1], q[:, 1]))


# files -------------------------------------------------------------------------------------------------------------------------


def build():
    global SCALE
    skull(), neck(), back()
    lines = ribs()
    blades(), pelvis(), tail()
    fore(1), fore(-1), hind(1), hind(-1)
    hangings(lines)
    spots, tris, looks, places = np.vstack(SPOTS), np.vstack(TRIS), np.vstack(LOOKS), np.vstack(PLACES)
    group, turns, luck = np.concatenate(GROUP), np.concatenate(TURNS), np.concatenate(LUCK)
    print("HORSE triangles", len(tris), {k: v for k, v in sorted(TALLY.items(), key=lambda one: -one[1])})
    if len(tris) > MOST:
        raise SystemExit(f"{len(tris)} triangles, at most {MOST}")
    scene = bpy.context.scene
    scene.unit_settings.scale_length = 0.01
    mesh = bpy.data.meshes.new("horse")
    mesh.from_pydata(spots.tolist(), [], tris.tolist())
    mesh.polygons.foreach_set("use_smooth", [True] * len(tris))
    which = tris.ravel()
    mesh.uv_layers.new(name="UVMap").data.foreach_set("uv", places.reshape(-1, 2).astype(np.float32).ravel())
    table = {g: np.array(q) for g, q in POINTS.items()}
    points = np.array([table[g] for g in group])
    for k, name in enumerate(("PointA", "PointB", "PointC")):
        mesh.uv_layers.new(name=name).data.foreach_set("uv", points[which, k].astype(np.float32).ravel())
    mesh.uv_layers.active_index = 0
    colour = mesh.color_attributes.new("Col", "FLOAT_COLOR", "CORNER")
    colour.data.foreach_set("color", np.column_stack((turns / 255, group / 255, luck, np.ones(len(group))))[which].astype(np.float32).ravel())
    mesh.normals_split_custom_set(looks.reshape(-1, 3).tolist())
    mesh.materials.append(bpy.data.materials.new("death_things"))
    thing = bpy.data.objects.new("horse", mesh)
    scene.collection.objects.link(thing)
    bpy.ops.object.select_all(action="DESELECT")
    thing.select_set(True)
    bpy.context.view_layer.objects.active = thing
    bpy.ops.export_scene.fbx(filepath=str(HERE / "horse.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="FACE", axis_forward="-Z", axis_up="Y", colors_type="LINEAR")
    print("HORSE size", np.ptp(spots, 0).round(1), "from", spots.min(0).round(1), "to", spots.max(0).round(1))
    z, p, angles = gallop()
    near = spots[(np.abs(spots[:, 0] - 8) < 6) & (np.abs(spots[:, 1]) < 3)]
    seat = (8.0, round(float(near[:, 2].max()), 1))
    write_turns(z, p, angles, seat)
    lowest(spots, group, turns, points.transpose(1, 0, 2))


def lowest(spots, group, turns, points):
    z, p, angles = read_turns()
    worst, table = 9.0, {}
    for k in range(64):  # the sixteen phases, and three places between each two, straight from one to the next
        i, t = k // 4, (k % 4) / 4
        mix = lambda a: a[i] * (1 - t) + a[(i + 1) % 16] * t  # noqa: E731
        q = posed(spots, group, turns, points, mix(z), mix(p), {g: mix(a) for g, a in angles.items()})
        worst = min(worst, q[:, 2].min())
        if k % 4 == 0:
            table[i] = [round(float(q[np.abs(group - g) < 5, 2].min()), 2) for g in (108, 144, 180, 216)] + [round(float(q[(group < 100), 2].min()), 1)]
    print("HORSE lowest point of left fore, right fore, left hind, right hind, all else, in each phase:")
    for i, row in table.items():
        print("HORSE  ", i, row)
    print("HORSE lowest in the 16 phases", min(min(r) for r in table.values()), "and between them too", round(float(worst), 2))
    return worst


def write_turns(z, p, angles, seat):
    r = lambda a: [round(float(k), 2) for k in a]  # noqa: E731
    out = {
        "how": "Per corner: turn (x, z) by C about UV3 if R=255, then by B about UV2 if R>=170, then by A about UV1 if R>=85, then the trunk: pitch about trunk.pivot, then add trunk.height to z. "
               "Turning by angle a about (px, pz): x' = px + (x-px)*cos(a) - (z-pz)*sin(a), z' = pz + (x-px)*sin(a) + (z-pz)*cos(a). Positive carries what hangs below the point forward (+X), lifts the nose, lowers the tail. "
               "Between two phases go straight from one number to the next; phase 16 is phase 0. The fbx holds UV1 to UV3 as (x, z); an importer that turns pictures over makes 1 - z of the second number.",
        "phases": 16, "stride_length_cm": round(SPEED * STRIDE_S, 1), "stride_time_s": STRIDE_S, "speed_cm_s": SPEED, "seat": {"x": seat[0], "z": seat[1], "group": 0},
        "hooves_stand": {NAMES[g]: [at, (at + 3) % 16] for g, at in LANDS.items()},
        "trunk": {"group": 0, "pivot": list(PIVOT), "height": r(z), "pitch": r(p)},
        "groups": {NAMES[g]: {"group": g, "points": dict(zip("ABC", [list(q) for q in POINTS[g]])), **{name: r(abc[:, k]) for k, name in enumerate("ABC")}} for g, abc in angles.items()},
    }
    (HERE / "turns.json").write_text(json.dumps(out, indent=1), encoding="utf-8")


def read_turns():
    t = json.loads((HERE / "turns.json").read_text(encoding="utf-8"))
    return np.array(t["trunk"]["height"]), np.array(t["trunk"]["pitch"]), {g["group"]: np.array((g["A"], g["B"], g["C"])).T for g in t["groups"].values()}


# pictures -----------------------------------------------------------------------------------------------------------------------


def opened():
    """The horse as the file holds it, and what its corners carry."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.scale_length = 0.01
    bpy.ops.import_scene.fbx(filepath=str(HERE / "horse.fbx"), colors_type="LINEAR")
    thing = next(o for o in bpy.data.objects if o.type == "MESH")
    mesh = thing.data
    bpy.context.view_layer.update()
    spots = np.empty(len(mesh.vertices) * 3)
    mesh.vertices.foreach_get("co", spots)
    m = np.array(thing.matrix_world)
    spots = spots.reshape(-1, 3) @ m[:3, :3].T + m[:3, 3]
    thing.matrix_world.identity()
    mesh.vertices.foreach_set("co", spots.ravel())
    which = np.empty(len(mesh.loops), int)
    mesh.loops.foreach_get("vertex_index", which)
    values = np.empty(len(which) * 4)
    mesh.color_attributes[0].data.foreach_get("color", values)
    colour = np.zeros((len(spots), 4))
    colour[which] = values.reshape(-1, 4)
    points = np.zeros((3, len(spots), 2))
    for k in range(3):
        uv = np.empty(len(which) * 2)
        mesh.uv_layers[k + 1].data.foreach_get("uv", uv)
        points[k][which] = uv.reshape(-1, 2)
    print("HORSE file: triangles", len(mesh.polygons), "size", np.ptp(spots, 0).round(2), "from", spots.min(0).round(2), "to", spots.max(0).round(2), "uv rows", len(mesh.uv_layers), "materials", len(mesh.materials), "groups", sorted(set(np.round(colour[:, 1] * 255).astype(int))), "turns", sorted(set(np.round(colour[:, 0] * 255).astype(int))))
    return thing, spots, colour[:, 1] * 255, colour[:, 0] * 255, points


def look(name, colour, rough=0.8, bump=False, pictures=False):
    made = bpy.data.materials.new(name)
    made.use_nodes = True
    n, link = made.node_tree.nodes, made.node_tree.links
    main = n["Principled BSDF"]
    main.inputs["Base Color"].default_value = (*colour, 1)
    main.inputs["Roughness"].default_value = rough
    if pictures:
        kinds = {}
        for kind in ("colour", "normal", "orm"):
            t = n.new("ShaderNodeTexImage")
            t.image = bpy.data.images.load(str(PICTURES / f"death_things_{kind}.png"))
            if kind != "colour":
                t.image.colorspace_settings.name = "Non-Color"
            kinds[kind] = t
        parts = n.new("ShaderNodeSeparateColor")
        link.new(kinds["orm"].outputs[0], parts.inputs[0])
        link.new(kinds["colour"].outputs[0], main.inputs["Base Color"])
        link.new(parts.outputs[1], main.inputs["Roughness"])
        turn_ = n.new("ShaderNodeSeparateColor")
        back_ = n.new("ShaderNodeCombineColor")
        over = n.new("ShaderNodeMath")  # the pictures are Unreal's way round
        over.operation, over.inputs[0].default_value = "SUBTRACT", 1.0
        link.new(kinds["normal"].outputs[0], turn_.inputs[0])
        link.new(turn_.outputs[0], back_.inputs[0])
        link.new(turn_.outputs[1], over.inputs[1])
        link.new(over.outputs[0], back_.inputs[1])
        link.new(turn_.outputs[2], back_.inputs[2])
        normal = n.new("ShaderNodeNormalMap")
        normal.uv_map = "UVMap"
        link.new(back_.outputs[0], normal.inputs["Color"])
        link.new(normal.outputs[0], main.inputs["Normal"])
    if bump:
        noise = n.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value = 0.012
        noise.inputs["Detail"].default_value = 6
        where = n.new("ShaderNodeTexCoord")
        link.new(where.outputs["Object"], noise.inputs["Vector"])
        mix = n.new("ShaderNodeMapRange")
        mix.inputs["To Min"].default_value, mix.inputs["To Max"].default_value = colour[0] * 0.72, colour[0] * 1.28
        link.new(noise.outputs[0], mix.inputs["Value"])
        link.new(mix.outputs[0], main.inputs["Base Color"])
    return made


def stage(floor=0.079, width=960, height=540, samples=16):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 3
    scene.render.resolution_x, scene.render.resolution_y, scene.render.resolution_percentage = width, height, 100
    scene.render.image_settings.file_format = "PNG"
    scene.view_settings.view_transform = "Standard"
    mesh = bpy.data.meshes.new("floor")
    r = 3000
    mesh.from_pydata([(-r, -r, 0), (r, -r, 0), (r, r, 0), (-r, r, 0)], [], [(0, 1, 2, 3)])
    ground = bpy.data.objects.new("floor", mesh)
    mesh.materials.append(look("floor", (floor,) * 3, 0.9, bump=True))
    scene.collection.objects.link(ground)
    lamp = bpy.data.lights.new("sun", "SUN")
    lamp.energy, lamp.angle = 2.6, 0.08
    sun = bpy.data.objects.new("sun", lamp)
    sun.rotation_euler = (math.radians(38), math.radians(-22), 0)
    scene.collection.objects.link(sun)
    scene.world = bpy.data.worlds.new("world")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.24, 0.25, 0.27, 1)
    scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.45
    eye = bpy.data.objects.new("eye", bpy.data.cameras.new("eye"))
    eye.data.clip_end, eye.data.clip_start = 20000, 1
    scene.collection.objects.link(eye)
    scene.camera = eye
    return ground, eye


def seen(eye, at, from_, wide=None, angle=90.0):
    from mathutils import Vector

    eye.location = from_
    eye.rotation_euler = (Vector(at) - Vector(from_)).to_track_quat("-Z", "Y").to_euler()
    if wide:
        eye.data.type, eye.data.ortho_scale = "ORTHO", wide
    else:
        eye.data.type, eye.data.angle = "PERSP", math.radians(angle)


def from_the_game(eye, at=(0, 0, 0), yaw=0.0):
    """60 degrees from above, 800 cm away, 90 degrees wide."""
    f, y = math.radians(60), math.radians(yaw)
    seen(eye, at, (at[0] - 800 * math.cos(f) * math.cos(y), at[1] - 800 * math.cos(f) * math.sin(y), at[2] + 800 * math.sin(f)))


def shot(name, crop=None):
    render = bpy.context.scene.render
    render.use_border = render.use_crop_to_border = crop is not None
    if crop:
        render.border_min_x, render.border_max_x, render.border_min_y, render.border_max_y = crop
    render.filepath = str(HERE / "work" / name)
    bpy.ops.render.render(write_still=True)


def tiled(names, across, out, size=None):
    (HERE / "work").mkdir(exist_ok=True)
    scale = f"scale={size}:flags=lanczos" if size else "null"
    ins = [k for n in names for k in ("-i", str(HERE / "work" / f"{n}.png"))]
    chain = "".join(f"[{k}]{scale}[a{k}];" for k in range(len(names)))
    w, h = (int(k) for k in size.split(":")) if size else bpy.context.scene.render.resolution[:]
    grid = "|".join(f"{(k % across) * w}_{(k // across) * h}" for k in range(len(names)))
    subprocess.run(["ffmpeg", "-v", "error", "-y", *ins, "-filter_complex", chain + "".join(f"[a{k}]" for k in range(len(names))) + f"xstack=inputs={len(names)}:layout={grid}", "-q:v", "2", "-frames:v", "1", str(HERE / out)], check=True)


GREY = (0.60, 0.60, 0.60)


def shape():
    thing, *_ = opened()
    thing.data.materials.clear()
    thing.data.materials.append(look("grey", GREY))
    ground, eye = stage()
    bpy.data.objects["sun"].rotation_euler = (math.radians(48), math.radians(24), 0)  # from the right and a little from the front
    seen(eye, (25, 0, 84), (25, -2000, 84), 340)
    shot("s1")
    seen(eye, (0, 0, 88), (2000, 0, 88), 330)
    shot("s2")
    seen(eye, (25, 0, 0), (25, -1, 2000), 340)
    shot("s3")
    from_the_game(eye, (20, 0, 0), yaw=60)
    bpy.context.scene.render.resolution_x, bpy.context.scene.render.resolution_y = 1920, 1080
    shot("s4", (0.25, 0.75, 0.25, 0.75))
    bpy.context.scene.render.resolution_x, bpy.context.scene.render.resolution_y = 960, 540
    tiled(["s1", "s2", "s3", "s4"], 2, "sheet_shape.jpg", "960:540")


def near():
    thing, spots, group, turns, points = opened()
    dressed(thing)
    ground, eye = stage()
    seen(eye, (45, 0, 118), (150, -330, 235), None, 42)
    shot("n1")
    seen(eye, (150, 0, 148), (215, -100, 200), None, 48)
    shot("n2")
    seen(eye, (-55, 0, 95), (-210, 230, 235), None, 42)
    shot("n3")
    seen(eye, (15, 0, 110), (-30, 290, 210), None, 42)
    shot("n4")
    tiled(["n1", "n2", "n3", "n4"], 2, "near.jpg", "960:540")


def dressed(thing):
    thing.data.materials.clear()
    thing.data.materials.append(look("death", (0.2,) * 3, pictures=True))


def held(thing, spots, group, turns, points, k):
    z, p, angles = read_turns()
    thing.data.vertices.foreach_set("co", posed(spots, group, turns, points, z[k], p[k], {g: a[k] for g, a in angles.items()}).astype(np.float32).ravel())
    thing.data.update()


def move():
    thing, spots, group, turns, points = opened()
    lowest(spots, group, turns, points)
    dressed(thing)
    # THE FILE'S OWN WAYS OF LOOKING belong to the pose at rest; for these pictures each corner's way is taken anew.
    if "custom_normal" in thing.data.attributes:
        thing.data.attributes.remove(thing.data.attributes["custom_normal"])
    ground, eye = stage(width=960, height=540, samples=12)
    names = []
    for k in range(0, 16, 2):
        held(thing, spots, group, turns, points, k)
        bpy.context.scene.render.resolution_x, bpy.context.scene.render.resolution_y = 1778, 1000
        from_the_game(eye, (20, 0, 0), yaw=60)
        shot(f"g{k:02d}", (0.33, 0.69, 0.41, 0.77))
        bpy.context.scene.render.resolution_x, bpy.context.scene.render.resolution_y = 640, 360
        seen(eye, (27, 0, 88), (27, -2000, 88), 345)
        shot(f"m{k:02d}")
    order = [f"{a}{k:02d}" for part in ((0, 2, 4, 6), (8, 10, 12, 14)) for a in "gm" for k in part]
    tiled(order, 4, "sheet_move.jpg", "640:360")


def figure(x, y):
    """A grey standing figure, 180 cm tall."""
    parts = [egg((0, 0, 168), (9, 7.5, 12)), seg((0, 0, 150), (0, 0, 160), 5.5), seg((0, 0, 142), (0, 0, 100), (17, 10), (14, 9), k=4), seg((0, 0, 100), (0, 0, 90), (15, 10), k=4)]
    for s in (1, -1):
        parts += [seg((0, s * 18, 143), (2, s * 24, 114), 5, 4), seg((2, s * 24, 114), (8, s * 24, 88), 4, 3.2), seg((0, s * 8.5, 92), (1, s * 10, 50), 7.5, 5.5), seg((1, s * 10, 50), (0, s * 11, 8), 5.5, 4), seg((-4, s * 11, 4), (14, s * 12, 4), 4.0)]
    spots, tris = skin(flat(parts), 2.0, 0, 0)
    mesh = bpy.data.meshes.new("figure")
    mesh.from_pydata((spots * (1, 1, 180 / spots[:, 2].max()) + (x, y, 0)).tolist(), [], tris.tolist())
    mesh.polygons.foreach_set("use_smooth", [True] * len(tris))
    mesh.materials.append(look("figure", (0.17, 0.17, 0.17)))
    bpy.context.scene.collection.objects.link(bpy.data.objects.new("figure", mesh))


def game():
    thing, spots, group, turns, points = opened()
    dressed(thing)
    ground, eye = stage(width=1280, height=720, samples=24)
    if "custom_normal" in thing.data.attributes:
        thing.data.attributes.remove(thing.data.attributes["custom_normal"])
    held(thing, spots, group, turns, points, 2)
    figure(20, -130)
    from_the_game(eye, (20, -30, 0), yaw=60)
    shot("game")
    image = bpy.data.images.load(str(HERE / "work" / "game.png"))
    dots = np.array(image.pixels[:]).reshape(720, 1280, 4)
    print("HORSE floor in the picture, of 255:", (dots[[60, 60, 660, 660], [200, 1080, 200, 1080], :3].mean(-1) * 255).round(0), "mean", round(float(dots[40:120, 100:1180, :3].mean() * 255), 1))
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(HERE / "work" / "game.png"), "-q:v", "2", "-frames:v", "1", str(HERE / "game_camera.jpg")], check=True)


if __name__ == "__main__":
    asked = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else ["build"]
    (HERE / "work").mkdir(exist_ok=True)
    for one in asked:
        {"build": build, "shape": shape, "move": move, "game": game, "near": near}[one]()
