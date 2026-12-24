"""The two devils' heads on the corners of the Rift's altar: carved fine, thinned, and the fine ones photographed onto the light ones.

    blender --background --factory-startup -t 4 --python altar_heads.py -- <folder>

writes `rift_colour.png`, `rift_normal.png` (Unreal's way round) and `rift_orm.png`, 2048 each way: open, rough, and in blue how hot a place is.
A HEAD'S OWN DIRECTIONS: x to its left, y up its face, z out of it; nought is the middle of the skull; lengths are centimetres. `altar_shapes.py` puts it into
its corner. The two are not alike: the first bares its teeth, the second gapes, and a blow took one of its horns with a corner of the skull.
WHAT BURNS IN THEM is no stone in a hole: the sockets are deep hollows, their walls glow at the bottom and are black at the rim.
"""

from __future__ import annotations

import functools
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from field import Ball, Cone, Field, Tube, noise, ridges, shards  # noqa: E402

STEP, SIZE = 0.36, 2048
#: How many triangles a light head and a light horn have.
HEAD, HORN = 2100, 320
#: The first head's mouth is nearly shut, the second's wide open; which horn was struck off: 1 its left, -1 its right, 0 none.
KINDS = ((0.35, 0, 60), (1.0, 1, 70))


def both(put, shape):
    for k in (-1, 1):
        put(shape(k))


def carve(gape, lost, seed, step=STEP):
    """One head as a field."""
    f = Field((-31, -46, -37), (31, 27, 27), step)
    rng = np.random.default_rng(seed)
    put, cut = (lambda shape, soft=0.8: f.add(shape, soft)), (lambda shape, soft=0.4: f.cut(shape, soft))
    low = -5.5 * gape
    # THE SKULL, and the neck that goes into the altar's corner.
    put(Cone((0, 8, -19), (0, 6, -3), 17.5, 14.5), 1.0)
    put(Cone((0, 2, -18), (0, -8, -34), 16.5, 15.5), 4.0)
    put(Cone((0, -1, 0), (0, -8, 11), 11, 7.6), 2.5)
    for k in (-1, 1):
        # CHEEKBONES run from under the ear to the nose, the temples behind them are hollow.
        put(Tube([(19 * k, 3, -5), (16.5 * k, -2.5, 4), (10 * k, -6.5, 10.5), (5 * k, -7, 14)], [5.0, 4.9, 3.6, 2.2]), 1.6)
        cut(Ball((20 * k, 8, 3.5), (4.0, 5.0, 5.0)), 3.0)
        # THE BROW, two heavy folds that run down to the nose: it overhangs the sockets and that is what makes it look angry from above.
        put(Tube([(1.4 * k, 1.8, 15.6), (6 * k, 5.4, 15.6), (13 * k, 10.5, 11.8), (20.5 * k, 16.5, 2.5)], [3.0, 4.1, 4.4, 2.6]), 1.2)
        put(Tube([(2.6 * k, 8.0, 13.4), (8 * k, 12.0, 11.5), (14.5 * k, 17.0, 5.5)], [1.7, 2.3, 1.7]), 0.9)
        put(Tube([(2.2 * k, 12.8, 11.0), (7 * k, 16.4, 8.0), (11 * k, 20.0, 3.0)], [1.2, 1.7, 1.2]), 0.9)
        # THE SOCKET: narrow and slanted in front, wide and deep behind.
        cut(Cone((5.4 * k, -1.0, 17), (13.6 * k, 3.6, 13), 2.0, 2.4), 0.5)
        cut(Tube([(5.6 * k, -0.8, 11), (9.6 * k, 1.8, 9.4), (13.4 * k, 4.0, 7.4)], [2.9, 4.0, 3.2]), 0.5)
        cut(Ball((9.8 * k, 1.6, 4.2), (4.6, 3.9, 5.2)), 0.8)
        # LIDS: the upper one a thick edge under the brow, the lower one a bag with a crease beneath.
        put(Tube([(4.4 * k, 0.6, 14.4), (9.4 * k, 4.6, 13.2), (15.2 * k, 7.6, 7.6)], [0.75, 1.15, 0.8]), 0.5)
        put(Tube([(5.0 * k, -3.2, 14.4), (10.2 * k, -2.4, 13.0), (15.6 * k, 2.4, 8.2)], [0.8, 1.35, 0.8]), 0.6)
        put(Tube([(6.2 * k, -5.6, 14.6), (11.2 * k, -5.0, 12.6), (16.0 * k, -1.0, 7.6)], [0.6, 1.2, 0.6]), 0.8)
        # THE SNARL: folds from the nostrils round the mouth.
        put(Tube([(3.6 * k, -6.2, 17.2), (8.4 * k, -9.4, 14.8), (12.6 * k, -15.0, 9.6), (13.4 * k, -21 + low * 0.5, 6.0)], [1.7, 2.1, 1.9, 1.0]), 0.9)
        put(Tube([(8.6 * k, -7.6, 14.0), (13.6 * k, -11.6, 9.4), (16.0 * k, -18, 4.4)], [0.9, 1.4, 0.8]), 0.9)
        # EARS lie back against the skull, torn at their rims.
        put(Tube([(18.0 * k, 4.0, -7), (24.5 * k, 7.0, -10.5), (29.0 * k, 12.5 + 1.5 * k, -15.5)], [4.4, 3.2, 0.7]), 1.0)
        cut(Tube([(20.0 * k, 4.6, -3.6), (25.2 * k, 7.8, -7.6), (28.6 * k, 12.4, -13.5)], [1.7, 1.6, 0.4]), 0.6)
        # THE JAW, heavy at its corner, with thorns along its edge.
        put(Tube([(17.0 * k, -5, -5), (16.0 * k, -16 + low * 0.5, -2), (10.0 * k, -26 + low, 6.5), (0, -29 + low, 12.6)], [5.4, 5.2, 4.3, 4.6]), 1.6)
        for n, (x, y, z, long) in enumerate(((17.5, -17, -4, 6.5), (14.6, -23, 1.6, 5.6), (9.6, -29, 6.6, 4.8))):
            y += low * (0.5 + 0.25 * n)
            put(Cone((x * k, y, z), (x * k * 1.18 + rng.uniform(-1, 1), y - long * 0.85, z - 1.2 + rng.uniform(-1, 1)), 2.1, 0.35), 0.9)
        # ROUGH SKIN swells round the root of each horn.
        put(Ball((12.5 * k, 15.0, -5.5), (8.4, 6.6, 8.2)), 2.0)
    # THE NOSE: a short broad snout with wrinkles over its bridge.
    put(Cone((0, 3.0, 13.2), (0, -5.4, 18.6), 2.9, 3.9), 1.4)
    for n, y in enumerate((2.6, 0.2, -2.0)):
        put(Tube([(-3.6, y + 1.4, 14.4 + 0.8 * n), (0, y, 16.8 + 0.8 * n), (3.6, y + 1.5, 14.4 + 0.8 * n)], [0.5, 1.0, 0.5]), 0.6)
    for k in (-1, 1):
        put(Ball((3.5 * k, -7.6, 17.4), (2.7, 2.3, 2.9)), 0.8)
        cut(Cone((2.7 * k, -9.4, 20.5), (2.2 * k, -6.8, 15.6), 1.35, 0.7), 0.4)
    # THE UPPER LIP drawn up over the teeth, the mouth behind it a cave.
    put(Tube([(-13.4, -16.5, 6.6), (-7.6, -12.6, 14.6), (0, -11.6, 17.6), (7.6, -12.9, 14.6), (13.4, -16.8, 6.6)], [1.5, 2.3, 2.1, 2.3, 1.5]), 0.9)
    mouth = -19.4 + low * 0.55
    cut(Tube([(-13.5, mouth + 1.0, 6.5), (-7, mouth, 14), (0, mouth + 0.3, 18), (7, mouth, 14), (13.5, mouth + 1.0, 6.5)], [2.0 + gape, 3.3 + 1.7 * gape, 3.6 + 2.1 * gape, 3.3 + 1.7 * gape, 2.0 + gape]), 0.5)
    cut(Tube([(-8.5, mouth, 4), (0, mouth, 4), (8.5, mouth, 4)], [3.4 + 1.2 * gape, 4.6 + 1.6 * gape, 3.4 + 1.2 * gape]), 0.8)
    put(Tube([(-12.6, -23.6 + low, 6.0), (-6.6, -25.4 + low, 13.0), (0, -25.8 + low, 16.0), (6.6, -25.3 + low, 13.0), (12.6, -23.4 + low, 6.0)], [1.2, 1.8, 1.9, 1.8, 1.2]), 0.9)
    # THE CHIN'S thorns, the middle one the longest.
    for x, long in ((-4.6, 5.0), (0.3, 8.5), (4.8, 4.2)):
        put(Cone((x, -31 + low, 12.0), (x * 1.25, -31 + low - long, 13.0), 2.4, 0.4), 1.0)
    # A CREST of blunt bones over the middle of the skull.
    for y, z, big in ((9.5, 13.6, 2.2), (15.2, 9.8, 2.8), (20.0, 3.8, 3.2), (22.6, -4.2, 3.0), (22.8, -12.0, 2.6)):
        put(Cone((rng.uniform(-0.6, 0.6), y - 1, z - 1), (rng.uniform(-0.8, 0.8), y + 1.6, z + 2.0), big, big * 0.45), 1.0)
    if lost:
        # AN OLD BLOW: the horn is gone and the skull lies open in flat breaks.
        for at, wide in (((19, 23, -3), 8.5), ((24, 15, 2), 7.0), ((13, 26, -10), 7.0)):
            cut(Ball((at[0] * lost, *at[1:]), (wide,) * 3), 0.2)
    teeth(put, gape, low, rng, lost)
    # NOBODY'S FACE IS EVEN.
    axes = [f.low[i] + step * np.arange(f.size[i]) for i in range(3)]
    p = np.stack(np.meshgrid(*axes, indexing="ij"), -1)
    near = np.abs(f.d) < 3
    f.d[near] += (0.55 * noise(p[near], 13, seed) + 0.22 * noise(p[near], 5, seed + 1)).astype(np.float32)
    return f


def rows_of_teeth(gape, low):
    """Each tooth: root, tip, how thick. Four of them are fangs; none stands straight."""
    up, down = -13.6, -24.6 + low
    for x, z, long, thick in ((1.7, 16.9, 2.8, 1.05), (4.6, 15.9, 3.2, 1.15), (7.7, 13.9, 7.2 + 2.2 * gape, 1.75), (10.3, 11.1, 3.0, 1.1), (12.2, 8.3, 2.4, 0.95)):
        for k in (-1, 1):
            yield (x * k, up - 0.10 * x, z), (x * k * 1.03, up - 0.10 * x - long, z + 0.5), thick
    for x, z, long, thick in ((1.5, 14.9, 2.4, 1.0), (4.0, 14.2, 2.8, 1.05), (9.4, 10.6, 8.2 + 2.0 * gape, 1.85), (6.5, 12.7, 2.6, 1.0), (11.8, 7.6, 2.6, 1.0)):
        for k in (-1, 1):
            yield (x * k, down + 0.12 * x, z), (x * k * 1.07, down + 0.12 * x + long, z + 0.9), thick


def teeth(put, gape, low, rng, lost):
    for n, (root, tip, thick) in enumerate(rows_of_teeth(gape, low)):
        root, tip = np.array(root), np.array(tip) + rng.uniform(-0.5, 0.5, 3)
        if n in ((7,) if not lost else (2, 16)):
            # BROKEN OFF halfway.
            tip = root + (tip - root) * 0.42
            put(Cone(root, tip, thick, thick * 0.8), 0.25)
        else:
            put(Cone(root, tip, thick, 0.22), 0.25)


def horn(k, seed, step=0.4):
    """A bull's horn, wide and high, with the rings it grew in: horns are what tells a head from a stone at eight metres."""
    f = Field((min(6 * k, 47 * k), 5, -17), (max(6 * k, 47 * k), 59, 17), step)
    way = np.array([(10 * k, 13, -6), (17 * k, 16, -5), (24 * k, 18.6, -3), (31 * k, 22.4, -1), (36.4 * k, 28.4, 1), (39.2 * k, 36.5, 3.4), (38.0 * k, 45.0, 5.6), (33.4 * k, 53.0, 7.6)])
    radii = np.array((7.8, 7.5, 6.9, 6.1, 5.1, 3.9, 2.5, 0.6))
    f.add(Tube(way, radii), 0.5)
    # THE RINGS stand close at the root and lose themselves toward the tip.
    far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(way, axis=0), axis=1))))
    axes = [f.low[i] + step * np.arange(f.size[i]) for i in range(3)]
    p = np.stack(np.meshgrid(*axes, indexing="ij"), -1)
    near = np.abs(f.d) < 3
    q = p[near]
    best, along = np.full(len(q), 1e9), np.zeros(len(q))
    for a, b, s, e in zip(way[:-1], way[1:], far[:-1], far[1:], strict=True):
        t = np.clip((q - a) @ (b - a) / ((b - a) @ (b - a)), 0, 1)
        d = np.linalg.norm(q - a - t[:, None] * (b - a), axis=1)
        closer = d < best
        best, along = np.where(closer, d, best), np.where(closer, s + t * (e - s), along)
    ring = np.abs(((along + 0.7 * noise(q, 6, seed)) / 3.1) % 1 - 0.5) * 2
    f.d[near] += (0.42 * (ring**3) * np.clip(1.15 - along / far[-1], 0, 1) + 0.16 * noise(q * (1, 1, 1), 3.4, seed + 1)).astype(np.float32)
    # CHIPS out of it, and its tip is broken blunt.
    rng = np.random.default_rng(seed)
    for _ in range(3):
        s = rng.uniform(0.25, 0.85) * far[-1]
        at = np.array([np.interp(s, far, way[:, i]) for i in range(3)])
        side = rng.normal(size=3)
        side /= np.linalg.norm(side)
        wide = rng.uniform(1.6, 2.6)
        f.cut(Ball(at + side * (np.interp(s, far, radii) + wide * 0.45), (wide, wide * 1.6, wide)), 0.3)
    return f


def fine(field, seed, horned=False):
    """The fine shape as a mesh, with what the picture needs to know of each corner."""
    import blender_kit as kit
    from demon_parts import without_crumbs

    corners, faces = without_crumbs(*kit.quads_of(field), 0.02)
    away = field.slope(corners)
    open_ = field.shade(corners + 0.25 * away, away, (0.8, 2.0, 4.5))
    big, gap = shards(corners, 5.0, seed + 3)
    if horned:
        off = 0.08 * noise(corners, 1.1, seed + 4)
        crack = np.exp(-gap / 0.10) * (noise(corners, 9, seed + 5) > 0.25)
    else:
        # A CHISEL'S small flats on what is round, skin's fine folds across the brow, and cracks that the heat has opened.
        flats = np.clip(noise(corners, 11, seed + 6) + 0.35, 0, 1)
        folds = ridges(corners * (0.6, 1.7, 1.0), 3.2, seed + 7, 2) - 0.6
        off = 0.20 * big * flats + 0.26 * folds * np.clip(1.2 - flats, 0, 1) + 0.08 * noise(corners, 1.0, seed + 8)
        crack = np.exp(-gap / 0.12) * np.clip(noise(corners, 10, seed + 5) * 3 - 0.4, 0, 1)
    edge = np.clip(1.15 + field.at(corners - away * 1.5) / 1.3, 0, 1) * np.clip(open_ * 1.6 - 0.6, 0, 1)
    return corners + away * (off - 0.35 * crack)[:, None], faces, {"open": open_, "edge": edge, "crack": crack, "up": np.clip(away[:, 1] * 0.6 + away[:, 2] * 0.6, 0, 1)}


def heat(corners, gape, lost):
    """How hot a place of the head is, 0 to 1: the bottom of the sockets, the back of the mouth; both black at their rims."""
    hot = np.zeros(len(corners))
    for k in (-1, 1):
        far = np.linalg.norm((corners - (9.6 * k, 1.8, 3.2)) / (5.6, 5.0, 7.4), axis=1)
        hot = np.maximum(hot, np.clip(1.45 - far * 1.05, 0, 1) ** 1.3 * np.clip((10.2 - corners[:, 2]) / 5.0, 0, 1))
    mouth = -19.4 - 5.5 * gape * 0.55
    far = np.linalg.norm((corners - (0, mouth, 2.5)) / (11, 6.5, 6.5), axis=1)
    hot = np.maximum(hot, 0.62 * np.clip(1.5 - far, 0, 1) ** 1.3 * np.clip((8.5 - corners[:, 2]) / 5.0, 0, 1))
    return hot * np.clip(0.85 + 0.6 * noise(corners, 3.0, 9), 0.2, 1)


def tooth_share(corners, gape):
    low, out = -5.5 * gape, np.zeros(len(corners))
    for root, tip, thick in rows_of_teeth(gape, low):
        root, tip = np.array(root), np.array(tip)
        t = np.clip((corners - root) @ (tip - root) / ((tip - root) @ (tip - root)), 0, 1.2)
        far = np.linalg.norm(corners - root - t[:, None] * (tip - root), axis=1) - thick * (1.12 - 0.8 * np.minimum(t, 1))
        out = np.maximum(out, np.clip(1.6 - far / 0.35, 0, 1) * np.clip(t * 6 - 0.4, 0, 1))
    return out


# the light ones ----------------------------------------------------------------------------------------------------------------


@functools.cache
def carved():
    """The five fine shapes: which head each belongs to, and its corners, faces and layers."""
    rows = []
    for number, (gape, lost, seed) in enumerate(KINDS):
        corners, faces, layers = fine(carve(gape, lost, seed), seed)
        layers["hot"], layers["tooth"], layers["horn"] = heat(corners, gape, lost), tooth_share(corners, gape), np.zeros(len(corners))
        rows.append((number, corners, faces, layers))
        for k in (-1, 1):
            if k != lost:
                corners, faces, layers = fine(horn(k, seed + 5 + k), seed + 5 + k, True)
                layers["hot"], layers["tooth"], layers["horn"] = np.zeros(len(corners)), np.zeros(len(corners)), np.ones(len(corners))
                rows.append((number, corners, faces, layers))
    return rows


@functools.cache
def light():
    """The light heads, unfolded beside each other in one picture: for each fine shape corners, faces, places and how each corner looks outward."""
    import blender_kit as kit

    bpy = kit.bpy
    parts = []
    for _, corners, faces, layers in carved():
        thing = kit.new_mesh("light", corners, faces)
        bpy.context.view_layer.objects.active = thing
        thing.select_set(True)
        group = thing.vertex_groups.new(name="thin")
        # MORE CORNERS STAY where the face is: round eyes, nose and mouth.
        keep = np.exp(-(np.linalg.norm((corners - (0, -6, 15)) / (17, 19, 11), axis=1) ** 2)) * (1 - layers["horn"])
        for level in range(4):
            group.add(np.flatnonzero(keep >= level * 0.2).tolist(), 1 - level * 0.28, "REPLACE")
        change = thing.modifiers.new("fewer", "DECIMATE")
        change.ratio, change.use_collapse_triangulate = (HORN if layers["horn"].any() else HEAD) / (2 * len(faces)), True
        change.vertex_group, change.vertex_group_factor = "thin", 0.5
        bpy.ops.object.modifier_apply(modifier=change.name)
        # A FEW FACES WITH FOUR CORNERS are left by the thinning: `loop_triangles` splits them.
        thing.data.calc_loop_triangles()
        parts.append((np.array([v.co[:] for v in thing.data.vertices]), np.array([three.vertices[:] for three in thing.data.loop_triangles])))
        bpy.data.objects.remove(thing)
    # ALL AT ONCE as one mesh whose order is known, so that the pieces of all five lie beside each other in the picture.
    first, ends = (np.cumsum([0] + [len(one[k]) for one in parts]) for k in (0, 1))
    whole = kit.new_mesh("light", np.vstack([one[0] for one in parts]), np.vstack([one[1] + at for one, at in zip(parts, first[:-1], strict=True)]))
    assert len(whole.data.polygons) == ends[-1], "a face was thrown away, so the order is lost"
    # NOTHING ELSE IS SELECTED: Blender would lay its faces into the same picture, and the places would not be those of the photograph.
    for one in [k for k in bpy.context.view_layer.objects if k]:
        one.select_set(one == whole)
    bpy.context.view_layer.objects.active = whole
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=np.radians(76), island_margin=0.004, margin_method="FRACTION", scale_to_bounds=False, correct_aspect=False)
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(margin=0.004, margin_method="FRACTION", rotate=True)
    bpy.ops.object.mode_set(mode="OBJECT")
    mesh = whole.data
    uv = np.empty(len(mesh.loops) * 2, np.float32)
    mesh.uv_layers.active.uv.foreach_get("vector", uv)
    uv = uv.reshape(-1, 3, 2).astype(float)
    corners = np.array([v.co[:] for v in mesh.vertices])
    away = np.array([v.normal[:] for v in mesh.vertices])
    faces = np.array([p.vertices[:] for p in mesh.polygons])
    bpy.data.objects.remove(whole)
    return [(corners[a:b], faces[c:d] - a, uv[c:d], away[a:b]) for a, b, c, d in zip(first[:-1], first[1:], ends[:-1], ends[1:], strict=True)]


def head(p, number):
    """A light head with its horns, in its own directions, as part of the pile `p`. Its own pictures say what is hot, so every corner lets them speak."""
    for (own, *_), (corners, faces, uv, away) in zip(carved(), light(), strict=True):
        if own == number:
            p.add(corners, [tuple(f) for f in faces], uv, shade=np.full(len(corners), 0.70), burn=np.ones(len(corners)))
            p.looks.append(away)
    return p


# photographing ------------------------------------------------------------------------------------------------------------------


def skin():
    """The stone they are carved from: sooty in its folds, rubbed on what stands out; horn a shade paler, teeth like old bone."""
    import blender_kit as kit

    n = kit.Nodes("carved_stone")
    open_, edge, crack, up, horned, tooth = (n.layer(k) for k in ("open", "edge", "crack", "up", "horn", "tooth"))
    grain, spots, wide = n.noise(0.35, 6), n.noise(2.2, 5), n.noise(9.0, 4)
    colour = n.mix((0.030, 0.027, 0.026), (0.092, 0.084, 0.079), n.fit(spots, 0.30, 0.70))
    colour = n.mix(colour, (0.074, 0.040, 0.030), n.math("MULTIPLY", n.fit(wide, 0.48, 0.66), 0.55))
    old_horn = n.mix((0.062, 0.050, 0.041), (0.175, 0.150, 0.122), n.fit(grain, 0.30, 0.72))
    colour = n.mix(colour, old_horn, n.math("MULTIPLY", horned, 0.85))
    colour = n.mix(colour, n.mix((0.13, 0.10, 0.070), (0.30, 0.26, 0.20), n.fit(spots, 0.35, 0.65)), tooth)
    # ASH on what looks up, soot in every fold, and the edges rubbed.
    colour = n.mix(colour, (0.150, 0.142, 0.134), n.math("MULTIPLY", n.math("MULTIPLY", up, n.fit(spots, 0.44, 0.60)), 0.42))
    colour = n.mix(colour, (0.205, 0.192, 0.178), n.math("MULTIPLY", n.math("MULTIPLY", edge, n.fit(grain, 0.36, 0.60)), 0.55))
    colour = n.mix((0.008, 0.007, 0.007), colour, n.fit(open_, 0.10, 0.72))
    colour = n.mix(colour, (0.005, 0.004, 0.004), n.math("MULTIPLY", crack, 0.9))
    n.set(Base_Color=colour, Roughness=n.fit(grain, 0.3, 0.7, 0.72, 0.94), Emission_Color=(1, 1, 1), Emission_Strength=n.layer("hot"))
    n.set(Normal=n.bump(grain, 0.05, n.bump(n.noise(1.1, 4), 0.06)))
    return n.material


def photograph(folder):
    import blender_kit as kit

    bpy = kit.bpy
    kit.fresh_scene()
    fine_ones, light_ones = carved(), light()
    kit.use_graphics_card(4)
    scene = bpy.context.scene
    stone, target = skin(), kit.plain("target", (1, 1, 1))
    node = target.node_tree.nodes.new("ShaderNodeTexImage")
    target.node_tree.nodes.active = node
    pairs = []
    for k, ((_, corners, faces, layers), (few, light_faces, uv, away)) in enumerate(zip(fine_ones, light_ones, strict=True)):
        high = kit.new_mesh(f"fine_{k}", corners, faces)
        for name, values in layers.items():
            kit.paint(high, name, values)
        high.data.materials.append(stone)
        low = kit.new_mesh(f"light_{k}", few, light_faces)
        low.data.uv_layers.new(name="UVMap").uv.foreach_set("vector", uv.astype(np.float32).ravel())
        low.data.normals_split_custom_set_from_vertices(away.tolist())
        low.data.materials.append(target)
        low.visible_shadow = low.visible_diffuse = False
        high.location = low.location = (300.0 * k, 0, 0)
        pairs.append((high, low))
        print("OM2 fine", len(faces), "light", len(light_faces))
    bpy.context.view_layer.update()
    data = {}
    for what in ("DIFFUSE", "NORMAL", "ROUGHNESS", "EMIT", "AO"):
        image = bpy.data.images.new(what, SIZE, SIZE, float_buffer=what == "NORMAL", is_data=what != "DIFFUSE")
        node.image = image
        scene.cycles.samples = 48 if what in ("AO", "NORMAL") else 16
        for high, low in pairs:
            bpy.ops.object.select_all(action="DESELECT")
            high.select_set(True)
            low.select_set(True)
            bpy.context.view_layer.objects.active = low
            bpy.ops.object.bake(type=what, pass_filter={"COLOR"} if what == "DIFFUSE" else set(), use_selected_to_active=True, cage_extrusion=1.6,
                                max_ray_distance=4.5, use_clear=False, margin=12, normal_g="NEG_Y", normal_space="TANGENT")
        flat = np.empty(SIZE * SIZE * 4, np.float32)
        image.pixels.foreach_get(flat)
        data[what] = flat.reshape(SIZE, SIZE, 4)
    data["NORMAL"][np.abs(data["NORMAL"][..., :3]).sum(-1) < 0.05] = (0.5, 0.5, 1, 1)
    packed = np.ones((SIZE, SIZE, 4), np.float32)
    packed[..., 0], packed[..., 1], packed[..., 2] = data["AO"][..., 0], data["ROUGHNESS"][..., 0], np.clip(data["EMIT"][..., 0], 0, 1)
    for name, pixels in (("colour", data["DIFFUSE"]), ("normal", data["NORMAL"]), ("orm", packed)):
        pixels[..., 3] = 1
        image = bpy.data.images.new(name, SIZE, SIZE, is_data=name != "colour")
        image.pixels.foreach_set(pixels.ravel())
        image.filepath_raw, image.file_format = str(folder / f"rift_{name}.png"), "PNG"
        image.save()
        print("wrote", folder / f"rift_{name}.png")


if __name__ == "__main__":
    photograph(pathlib.Path(sys.argv[sys.argv.index("--") + 1]))
