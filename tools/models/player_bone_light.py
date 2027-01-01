"""Bone and grave linen FOR THE GAME: the light nets of the whole set, cut out of the fine pieces, their places in the pictures, their weights, and the
same nets on the other four bodies of the sex.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_bone_light.py --
    B <bodies' folder> <folder of worn_<Sex>.npz> <work folder> <Sex> [<the other sets' chests, `player_other_chests.py`>]

writes into `<work folder>`, under the names the other looks use: `light_<Sex>.npz` (triangles, places, weights), `light_<Sex>_<which>.npz` (the points on each
body) and `light_<Sex>_Flat.npz` (the points as they lie on the fine pieces: what the bake lies on).

BONES FIRST. A rib, a fan's bone, a point of the diadem is a tube of five to seven sides along its own straight block (`place` of the fine piece, where a
ray straight in to its middle finds its skin), so knob, neck, taper and broken end are its real outline; grain, pores, cracks and the sinew that is wound round it lie in its
pictures. A vertebra is a star round its middle with its two knobs and its blade. LINEN keeps its torn outline: the fine sheet made coarse by Blender's own
collapse, with its place in the flat cloth as its place in the picture. THE COAT is laid out anew in even four-sided places (Blender's Quadriflow), and every
open edge of it is turned in, so that nobody looks into a cuff. Threads, lacing, wires and ties have no net: they are in the pictures of what they lie on.

ONE SET, FIVE BODIES. All of it goes from the middle body to the four ends as the skin under it does, in one smooth field. A BONE NEVER BENDS WITH IT: a short one is
turned and moved as one thing; a rib, which goes half round the trunk, keeps each of its cross cuts as it is and is laid along the new back at the height over the leather it had.
In movement every bone has one hold for all its points.

Lengths are centimetres, front -Y, left +X.
"""

from __future__ import annotations

import dataclasses
import pathlib
import sys
import time

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import gear_look_bone as look  # noqa: E402
import player_bone as bones  # noqa: E402
import player_bone_worn as worn  # noqa: E402
import player_both_sliders as both  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_gear_export as export  # noqa: E402
import player_robes_light as light  # noqa: E402
import player_shell_light as sl  # noqa: E402
from player_shell import eased  # noqa: E402

SOFT, SOLID, MOST = light.SOFT, light.SOLID, light.MOST
UP = np.array((0.0, 0.0, 1.0))
#: The side of each picture while it is baked: twice what the game gets.
SIDES = {("Chest", SOLID): 2048, ("Chest", SOFT): 4096, ("Shoulders", SOFT): 4096, ("Shoulders", SOLID): 2048, ("Belt", SOLID): 512, ("Belt", SOFT): 2048}
SIDE = 2048
#: BONES THAT ARE TUBES: {how the name begins: (cm from cut to cut, the sides' directions in degrees: 90 is outward, 0 up, 180 down; picture points against the others')}
FLAT, ROUNDISH, SLIM = (90, 28, -35, 215, 152), (90, 35, -25, -90, 205, 145), (90, 0, -90, 180)
TUBES = {"rib": (2.1, FLAT, 1.0), "fan_bar": (2.6, FLAT, 0.8), "fan": (1.6, ROUNDISH, 1.0), "point": (1.5, ROUNDISH, 1.3), "pin": (1.2, ROUNDISH, 1.3), "tooth": (1.1, (90, 20, -60, 240, 160), 1.5), "hand_bone": (1.3, FLAT, 1.4),
         "shin_bone": (2.6, FLAT, 1.0)}
#: SHEETS THAT ARE GRIDS: {how the name begins: (rows, columns, picture points against the others')}
GRIDS = {"forearm": (13, 14, 0.8), "palm": (9, 16, 1.0), "thumb": (6, 7, 0.9), "index": (6, 7, 0.9), "middle": (6, 7, 0.9), "ring": (6, 7, 0.9), "pinky": (6, 7, 0.9), "winding": (7, 18, 0.8),
         "shin": (5, 16, 0.8), "shaft": (11, 15, 0.6), "foot": (17, 16, 0.8), "sole": (4, 26, 0.5), "roll": (50, 9, 0.9)}
#: LINEN AND LEATHER MADE COARSE, its outline kept: {how the name begins: (triangles on the middle body, points against the others')}
COARSE = {"linen_0": (1650, 0.9), "linen_1": (1050, 1.0), "linen_2": (620, 1.0), "nape": (280, 0.9), "outer": (110, 0.9), "strip_": (130, 0.8), "shin_end": (50, 0.8)}
#: cords: {name: (cm from cut to cut, how broad and how thick against the fine one's, sides' directions: 90 away from the body)}
CORDS = {"cord_end_": (3.4, (90, 30, -60, 240, 150)), "cord": (3.7, (90, 35, -30, 210, 145)), "teeth_cord": (1.0, (90, -30, 210))}
LEFT_OUT = ("coat_", "yoke_", "lacing", "tie_", "head_tie", "bound", "wire_", "point_wire", "band_thread", "fan_wire", "fan_ties", "pin_ties", "teeth_string", "hand_laces", "arm_cord", "shin_ties", "jaw_ties")
COAT_FACES, YOKE_FACES = 2900, 210


@dataclasses.dataclass
class Piece:
    """`uv`: each corner's place in cm of its own chart; `chart`: which chart a triangle belongs to."""

    name: str
    slot: str
    material: str
    points: np.ndarray
    corners: np.ndarray
    uv: np.ndarray
    chart: np.ndarray
    share: float
    fine: tuple
    sections: np.ndarray | None = None          # a tube's: which cut along it each point belongs to


def begins(name, table):
    return sl.begins(name, table)


def slot_of(part):
    return part["slot"].capitalize()


def of_grids(name, slot, material, points, grids, share, fine, sections=None):
    """A piece out of grids of its points (the last column of a closed one is its first again)."""
    net = light.Net(name, slot, material, points, [light.Chart(str(k), g) for k, g in enumerate(grids)], fine)
    corners, which, places = light.corners_of(net)
    sizes, lines, uv = light.sizes(net), light.places_in(net), np.zeros((*places.shape[:2], 2))
    for k, chart in enumerate(net.charts):
        here, (across, up), (wide, tall) = which == k, lines[chart.name], sizes[chart.name]
        uv[here] = np.stack([across[places[here][..., 1]] * wide, up[places[here][..., 0]] * tall], -1)
    return Piece(name, slot, material, points, corners, uv, which, share, fine, sections)


def parted(grid, rows):
    """A long grid in pieces of `rows` rows, each beginning with the last one's end."""
    return [grid[k:k + rows + 1] for k in range(0, len(grid) - 1, rows)]


# ---------------------------------------------------------------- bones


def tree_of(points, faces):
    from mathutils.bvhtree import BVHTree

    return BVHTree.FromPolygons(np.asarray(points).tolist(), np.asarray(faces).tolist())


class Straight:
    """A carved bone in its straight block, where every ray to its middle finds its skin, and where that place lies on the body."""

    def __init__(self, part):
        self.q, self.p = part["place"] - (part["place"][:, 0].min(), 0, 0), part["points"]
        f = part["faces"]
        self.f = np.vstack([f[:, [0, 1, 2]], f[:, [0, 2, 3]]])
        self.tree = tree_of(self.q, self.f)

    def hit(self, start, way, reach=40.0):
        """The world's place where a ray in the block meets the bone, or None."""
        from mathutils import Vector

        at = self.tree.ray_cast(Vector(start), Vector(way), reach)
        if at[0] is None:
            return None
        face = self.f[at[2]]
        share = both.closest(np.array(at[0])[None], *(self.q[face[k]][None] for k in range(3)))[0]
        return share @ self.p[face]


def tube(name, part, apart, sides, share, fine):
    """A bone as a tube with both its ends closed."""
    own = Straight(part)
    x, long = own.q[:, 0], float(own.q[:, 0].max())
    at = np.linspace(0, long, max(int(round(long / apart)), 3) + 1)
    if name.startswith(("rib", "fan_0", "fan_1", "fan_2", "fan_3", "point")):          # the knob, the neck behind it
        at = np.concatenate([[0.0, 0.55, 1.7], np.linspace(3.0, long, max(int(round((long - 3.0) / apart)), 3) + 1)])
    if name.startswith(("hand_bone", "pin")):
        at = np.concatenate([[0.0, 0.45, 1.1], np.linspace(1.9, long - 1.5, 3), [long - 0.9, long - 0.35, long]])
    at[0], at[-1] = 0.07, long - 0.10
    a = np.radians(np.array(sides, float))
    rows, caps = [], []
    for k, s in enumerate(at):
        near = own.q[np.abs(x - s) < 0.12]
        low, high = near[:, 1:].min(0), near[:, 1:].max(0)
        middle, half = (low + high) / 2, np.maximum((high - low) / 2, 0.02)
        row = []
        for angle in a:
            out = np.array((0.0, np.cos(angle) * half[0], np.sin(angle) * half[1]))
            start = np.array((s, *middle)) + out / np.linalg.norm(out) * 4.0
            found = own.hit(start, -out / np.linalg.norm(out), 4.5)
            row.append(found if found is not None else own.p[np.linalg.norm(own.q - (np.array((s, *middle)) + out), axis=1).argmin()])
        rows.append(row)
        if k in (0, len(at) - 1):
            way = -1.0 if k == 0 else 1.0
            found = own.hit((s + way * 3.0, *middle), (-way, 0, 0), 3.5)
            caps.append(found if found is not None else np.mean(row, 0))
    points = np.vstack([np.array(rows).reshape(-1, 3), caps])
    count, r, c = len(points), len(at), len(a)
    n = np.arange(r * c).reshape(r, c)
    grid = np.vstack([np.full(c, count - 2), n, np.full(c, count - 1)])
    grid = np.column_stack([grid, grid[:, 0]])
    return of_grids(name, slot_of(part), SOLID, points, [grid], share, fine, np.concatenate([np.repeat(np.arange(r), c), [0, r - 1]]))


#: a vertebra's corners round its middle, degrees from its left over its top: the two knobs, the top, the blade
STAR = (-22, 2, 12, 24, 52, 90, 128, 156, 168, 178, 202, 232, 255, 265, 275, 285, 308)


def star(name, part, fine):
    """A vertebra: rings round its middle, out to its real outline, and from there straight in to the leather."""
    own = Straight(dict(part, place=part["place"][:, [1, 2, 0]]))             # x to the side, y outward, z up
    q = part["place"][:, [1, 2, 0]].astype(float)
    shift = np.array((q[:, 0].min(), 0, 0))
    q[:, 2] -= 31.0 * int(name.split("_")[1])
    own.q = own.q.copy()
    own.q[:, 2] -= 31.0 * int(name.split("_")[1])
    own.tree = tree_of(own.q, own.f)
    middle = np.array((0.0, -0.25))
    flat = q[:, [0, 2]] - middle
    turn, far = np.degrees(np.arctan2(flat[:, 1], flat[:, 0])), np.hypot(*flat.T)
    rings, base = [[] for _ in range(4)], own.p[(np.abs(q[:, [0, 2]] - middle).sum(1) + np.abs(q[:, 1] - q[:, 1].max())).argmin()]
    centre = own.hit(np.array((middle[0], 9.0, middle[1])) - shift, (0, -1, 0), 12)
    for degrees in STAR:
        off = np.abs((turn - degrees + 180) % 360 - 180)
        near = np.flatnonzero(off < 3.5)
        best = near[far[near] > far[near].max() - 0.05]
        edge = best[q[best, 1].argsort()[len(best) // 2]]
        for k, along in enumerate((0.42, 0.80)):
            at = middle + flat[edge] * along
            found = own.hit(np.array((at[0], 9.0, at[1])) - shift, (0, -1, 0), 12)
            rings[k].append(found if found is not None else own.p[edge])
        rings[2].append(own.p[edge])
        at = middle + flat[edge] * 0.86
        rings[3].append(own.p[np.linalg.norm(q - (at[0], min(q[edge, 1] - 0.45, 0.2), at[1]), axis=1).argmin()])
    points = np.vstack([np.array(rings).reshape(-1, 3), centre if centre is not None else base])
    c = len(STAR)
    grid = np.vstack([np.full(c, 4 * c), np.arange(4 * c).reshape(4, c)])
    return of_grids(name, slot_of(part), SOLID, points, [np.column_stack([grid, grid[:, 0]])], 1.0, fine)


# ---------------------------------------------------------------- what Blender makes coarse or lays out


def thing_of(points, faces):
    import bpy

    mesh = bpy.data.meshes.new("own")
    mesh.from_pydata(np.asarray(points, float).tolist(), [], np.asarray(faces).tolist())
    thing = bpy.data.objects.new("own", mesh)
    bpy.context.scene.collection.objects.link(thing)
    for other in bpy.data.objects:
        other.select_set(other is thing)
    bpy.context.view_layer.objects.active = thing
    return thing


def taken(thing, keep=False):
    """(points, triangles) of a thing, which goes."""
    import bpy

    mesh = thing.data
    mesh.calc_loop_triangles()
    points, faces = np.array([v.co for v in mesh.vertices]), np.array([t.vertices for t in mesh.loop_triangles])
    if not keep:
        bpy.data.objects.remove(thing)
    return points, faces


def collapsed(points, faces, many):
    import bpy

    thing = thing_of(points, faces)
    change = thing.modifiers.new("fewer", "DECIMATE")
    change.ratio = min(1.0, many / (2 * len(faces) if np.asarray(faces).shape[1] == 4 else len(faces)))
    bpy.ops.object.modifier_apply(modifier="fewer")
    return taken(thing)


def even_places(points, faces, many):
    """The surface laid out anew in `many` even four-sided places, its border kept; its points lie on the given surface."""
    import bpy
    from mathutils import Vector

    thing = thing_of(*collapsed(points, faces, 24 * many))
    bpy.ops.object.quadriflow_remesh(use_mesh_symmetry=False, use_preserve_sharp=False, use_preserve_boundary=True, mode="FACES", target_faces=many, seed=1)
    new, corners = taken(thing)
    tree = tree_of(points, faces)
    return np.array([tree.find_nearest(Vector(q))[0] for q in new]), corners


def on_fine(points, part, what="place"):
    from mathutils.kdtree import KDTree

    tree = KDTree(len(part["points"]))
    for i, q in enumerate(part["points"]):
        tree.insert(q, i)
    tree.balance()
    return np.asarray(part[what])[[tree.find(q)[1] for q in points]]


def unwrapped(points, corners, panel):
    """({corner: place in cm}, chart of each triangle): Blender's own unwrapping, cut where the panels meet and along open edges."""
    import bpy

    thing = thing_of(points, corners)
    mesh = thing.data
    of_edge = {}
    for face, its in enumerate(corners.tolist()):
        for k in range(3):
            of_edge.setdefault(tuple(sorted((its[k], its[k - 1]))), []).append(face)
    for edge in mesh.edges:
        faces = of_edge[tuple(sorted(edge.vertices))]
        edge.use_seam = bool(len(faces) == 1 or panel[faces[0]] != panel[faces[1]])
    mesh.uv_layers.new(name="UVMap")
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.unwrap(method="ANGLE_BASED", margin=0.001)
    bpy.ops.object.mode_set(mode="OBJECT")
    flat = np.zeros(len(mesh.loops) * 2)
    mesh.uv_layers.active.data.foreach_get("uv", flat)
    uv = flat.reshape(-1, 3, 2)
    bpy.data.objects.remove(thing)
    chart = islands(corners, {edge: faces for edge, faces in of_edge.items() if len(faces) == 2 and panel[faces[0]] == panel[faces[1]]})
    p = points[corners]
    real = np.linalg.norm(np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), axis=1)
    there = np.abs(np.cross(np.append(uv[:, 1] - uv[:, 0], np.zeros((len(uv), 1)), 1), np.append(uv[:, 2] - uv[:, 0], np.zeros((len(uv), 1)), 1))[:, 2])
    for k in range(chart.max() + 1):
        uv[chart == k] *= np.sqrt(real[chart == k].sum() / max(there[chart == k].sum(), 1e-12))
    return uv, chart


def islands(corners, joins):
    number = np.arange(len(corners))

    def root(k):
        while number[k] != k:
            number[k] = number[number[k]]
            k = number[k]
        return k
    for a, b in joins.values():
        number[root(a)] = root(b)
    return np.unique([root(k) for k in range(len(corners))], return_inverse=True)[1]


def turned_in(piece, deep=0.5, under=0.35):
    """The piece with every open edge carried on inward: `deep` cm along the surface and `under` cm below it. It reads the picture beside the edge."""
    sides = np.concatenate([np.stack([piece.corners[:, k], piece.corners[:, (k + 1) % 3]], 1) for k in range(3)])
    places = np.concatenate([np.stack([piece.uv[:, k], piece.uv[:, (k + 1) % 3]], 1) for k in range(3)])
    opposite, whose = np.concatenate([piece.uv[:, (k + 2) % 3] for k in range(3)]), np.tile(piece.chart, 3)
    there = {(a, b) for a, b in sides.tolist()}
    rim = np.array([k for k, (a, b) in enumerate(sides.tolist()) if (b, a) not in there])
    looks = both.normals_of(piece.points, piece.corners)
    held = np.unique(sides[rim])
    number = np.full(len(piece.points), -1)
    number[held] = np.arange(len(held)) + len(piece.points)
    inward = np.zeros((len(piece.points), 3))
    along = piece.points[sides[rim, 1]] - piece.points[sides[rim, 0]]
    for k in (0, 1):
        np.add.at(inward, sides[rim, k], np.cross(looks[sides[rim, k]], along))
    inward = inward[held] / (np.linalg.norm(inward[held], axis=1)[:, None] + 1e-9)
    points = np.vstack([piece.points, piece.points[held] - under * looks[held] + 0.4 * deep * inward])
    a, b = sides[rim].T
    in_ = opposite[rim] - places[rim].mean(1)
    in_ = 0.35 * in_ / (np.linalg.norm(in_, axis=1)[:, None] + 1e-9)
    pa, pb_ = places[rim, 0], places[rim, 1]
    corners = np.vstack([piece.corners, np.column_stack([b, a, number[a]]), np.column_stack([b, number[a], number[b]])])
    uv = np.concatenate([piece.uv, np.stack([pb_, pa, pa + in_], 1), np.stack([pb_, pa + in_, pb_ + in_], 1)])
    return dataclasses.replace(piece, points=points, corners=corners, uv=uv, chart=np.concatenate([piece.chart, whose[rim], whose[rim]])), held


# ---------------------------------------------------------------- piece by piece


def sheet(name, part, rows, columns, share, fine):
    """A winding, a shaft, a shoe: some rows and columns of its grid, each the mean of those beside it, with its own two ends."""
    points = np.asarray(part["points"], float)
    tall, wide, closed = light.shape_of(points, part["faces"])
    flat = points[:tall * wide].reshape(tall, wide, 3)
    seam = not closed and np.linalg.norm(flat[:, 0] - flat[:, -1], axis=1).max() < 1e-3
    round_ = closed or seam
    its = flat[:, :-1] if seam else flat
    calm = its.copy()
    if name.startswith(("foot", "shaft", "forearm", "palm", "shin", "winding", "roll")):
        for _ in range(3):
            calm = (np.roll(calm, 1, 1) + 2 * calm + np.roll(calm, -1, 1)) / 4
    r = sl.even(tall, rows)
    if name.startswith("foot"):
        r = np.unique(np.concatenate([[0], sl.even(tall - 2, rows - 2) + 1, [tall - 1]]))
    elif tall > 20 and not name.startswith("roll"):                       # what is tucked in at both ends is one row
        r = np.unique(np.concatenate([[0], sl.even(tall - 2 * (k := max(tall // 30, 2)), rows - 2) + k, [tall - 1]]))
    c = np.unique(np.round(np.arange(columns) * its.shape[1] / columns).astype(int)) if round_ else sl.even(its.shape[1], columns)
    new = calm[r][:, c]
    n = np.arange(new.shape[0] * new.shape[1]).reshape(new.shape[:2])
    if name.startswith(("foot", "roll")):
        new[[0, -1]] = new[[0, -1]].mean(1, keepdims=True)
        n[0], n[-1] = n[0, 0], n[-1, 0]
    if round_:
        n = np.column_stack([n, n[:, 0]])
    return of_grids(name, slot_of(part), SOFT, new.reshape(-1, 3), parted(n, 14) if name.startswith("roll") else [n], share, fine)


def band(part, fine):
    """The diadem's band: eight rows round its four edges."""
    flat = np.asarray(part["points"], float).reshape(43, 481, 3)
    r, c = np.array((0, 20, 21, 24, 31, 38, 41)), np.round(np.arange(40) * 12).astype(int)
    new = flat[r][:, c]
    n = np.arange(new.shape[0] * new.shape[1]).reshape(new.shape[:2])
    n = np.vstack([n, n[:1]])
    return of_grids("band", "Head", SOFT, new.reshape(-1, 3), [np.column_stack([n, n[:, 0]])[:, k:k + 21] for k in (0, 20)], 1.3, fine)


def cord(name, part, apart, sides, fine, body):
    """A plaited or twisted cord along the line of its own strands."""
    points = np.asarray(part["points"], float).reshape(-1, 12, 3)
    many = 1 if name == "teeth_cord" else 3
    strands = points.reshape(many, -1, 12, 3)
    line = bones.calm(strands.mean((0, 2)), 30)
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
    along = bones.unit(np.gradient(line, axis=0))
    axis = np.array((0.0, body.corners[(body.arm < 0.3) & (np.abs(body.corners[:, 2] - line[:, 2].mean()) < 3)][:, 1].mean(), 0.0))
    out = np.tile((0.12, -1.0, 0.0), (len(line), 1)) if name != "cord" else (line - axis) * (1, 1, 0)
    out = bones.unit(out - along * (out * along).sum(1, keepdims=True))
    beside = np.cross(along, out)
    off = strands - line[None, :, None]
    half = [np.percentile(np.abs((off * v[None, :, None]).sum(-1)), 97) for v in (beside, out)]
    at = np.linspace(0, run[-1], int(round(run[-1] / apart)) + 1)
    its = [np.stack([np.interp(at, run, v[:, k]) for k in range(3)], 1) for v in (line, beside, out)]
    a = np.radians(np.array(sides, float))
    squarer = 1.0 / np.maximum(np.abs(np.cos(a)), np.abs(np.sin(a))) ** 0.5
    new = its[0][:, None] + its[1][:, None] * (np.cos(a) * half[0] * squarer)[None, :, None] + its[2][:, None] * (np.sin(a) * half[1] * squarer)[None, :, None]
    n = np.arange(len(at) * len(a)).reshape(len(at), len(a))
    if name != "teeth_cord":                                              # its back, towards the body, is never seen
        grids = parted(np.roll(n, 2, 1), 12)
    else:
        grids = [np.column_stack([n, n[:, 0]])]
    return of_grids(name, slot_of(part), SOFT, new.reshape(-1, 3), grids, 1.0, fine)


def tassel(name, part, fine):
    p = np.asarray(part["points"], float)
    top, low = p[:, 2].max(), p[:, 2].min()
    rows = []
    for share, tight in ((0.0, 0.3), (0.12, 1.0), (0.26, 0.9), (0.6, 0.8), (0.97, 0.85)):
        z = top + (low - top) * share
        near = p[np.abs(p[:, 2] - z) < 0.35]
        middle, half = near[:, :2].mean(0), np.percentile(np.abs(near[:, :2] - near[:, :2].mean(0)), 85, axis=0) * tight
        rows.append([(middle[0] + np.cos(a) * half[0] * 1.2, middle[1] + np.sin(a) * half[1] * 1.2, z) for a in np.linspace(0, 2 * np.pi, 7)[:-1]])
    n = np.arange(30).reshape(5, 6)
    return of_grids(name, "Belt", SOFT, np.array(rows).reshape(-1, 3), [np.column_stack([n, n[:, 0]])], 1.0, fine)


def jaw(part, fine, many=330):
    """The clasp, without the side that lies on the cord."""
    points, corners = collapsed(part["points"], part["faces"], int(many * 1.5))
    place = on_fine(points, part)
    off = place[corners]
    way = np.cross(off[:, 1] - off[:, 0], off[:, 2] - off[:, 0])
    corners = corners[way[:, 2] > -0.35 * np.linalg.norm(way, axis=1)]
    corners = corners[np.sort(np.unique(np.sort(corners, 1), axis=0, return_index=True)[1])]          # a tooth pressed flat leaves two triangles on the same three points
    held, corners = np.unique(corners, return_inverse=True)
    corners = corners.reshape(-1, 3)
    return Piece("jaw", "Belt", SOLID, points[held], corners, place[held][corners][..., :2], np.zeros(len(corners), int), 1.0, fine)


def linen(name, part, many, share, fine):
    points, corners = collapsed(part["points"], part["faces"], many)
    flat = on_fine(points, part)[:, :2] * (1, -1)
    return Piece(name, slot_of(part), SOFT, points, corners, flat[corners], np.zeros(len(corners), int), share, fine)


def coat(part, body, middle, fine):
    """The coat in even places, cut for the picture at the sides, over the shoulders and along the inner side of the sleeves."""
    import player_bone_cloth as bc

    points, corners = even_places(part["points"], part["faces"], COAT_FACES)
    q = points[corners].mean(1)
    arm = bc.Arm(body, q)
    trunk = arm.trunk(0.0) > 0
    front = q[:, 1] < middle(q[:, 2]) + 1.0
    joint, elbow = body.at["upperarm_l"], body.at["lowerarm_l"]
    own = q * np.column_stack([np.where(q[:, :1] < 0, -1, 1), np.ones((len(q), 2))])
    lies = own[:, 1] - (joint[1] + (elbow[1] - joint[1]) * np.clip((own[:, 0] - joint[0]) / (elbow[0] - joint[0]), 0, 1.8))
    panel = np.where(trunk, np.where(front, 1, 2), np.where(lies < 0, 3, 4)) + 10 * ((q[:, 0] > 0) & ~(trunk & ~front))
    for _ in range(4):                                                # no single triangle of one panel inside another
        panel = evened(corners, panel)
    uv, chart = unwrapped(points, corners, panel)
    return turned_in(Piece("coat", "Chest", SOFT, points, corners, uv, chart, 1.0, fine))[0]


def evened(corners, panel):
    """Each triangle of the panel most of its neighbours have."""
    of_edge = {}
    for face, its in enumerate(corners.tolist()):
        for k in range(3):
            of_edge.setdefault(tuple(sorted((its[k], its[k - 1]))), []).append(face)
    beside = [[] for _ in corners]
    for faces in of_edge.values():
        if len(faces) == 2:
            beside[faces[0]].append(panel[faces[1]])
            beside[faces[1]].append(panel[faces[0]])
    return np.array([max(set(b), key=b.count) if b and b.count(own) < 2 and max(b.count(v) for v in b) >= 2 else own for b, own in zip(beside, panel.tolist(), strict=True)])


def yoke(part, fine):
    points, corners = even_places(part["points"], part["faces"], YOKE_FACES)
    uv, chart = unwrapped(points, corners, (points[corners].mean(1)[:, 0] > 0).astype(int) + 2 * (points[corners].mean(1)[:, 1] > 1.5))
    return turned_in(Piece("yoke", "Shoulders", SOFT, points, corners, uv, chart, 0.5, fine))[0]


def placket(parts, fine, rows=18, columns=5):
    """The dark leather behind the open front: a strip a little off the skin, lower than the opening."""
    from mathutils import Vector

    p = parts["placket"]["points"]
    over, skin = tree_of(parts["coat"]["points"], parts["coat"]["faces"]), tree_of(p, parts["placket"]["faces"])
    zs = np.linspace(p[:, 2].max() - 0.3, p[:, 2].min() - 1.0, rows)
    rows_ = []
    for z in zs:
        line = []
        for x in np.linspace(-4.0, 4.0, columns):
            start, way = Vector((x, -40, z)), Vector((0, 1, 0))
            lies, above = skin.ray_cast(start, way), over.ray_cast(start, way)
            y = lies[0].y if lies[0] is not None and lies[0].y < 0 else np.nan
            line.append((x, y - 0.14 if above[0] is None or above[0].y > -1 else max(y - 0.14, above[0].y + 0.12) if y == y else above[0].y + 0.25, z))
        rows_.append(line)
    p = np.array(rows_)
    for k in range(columns):
        good = ~np.isnan(p[:, k, 1])
        p[:, k, 1] = bones.calm(np.interp(np.arange(rows), np.flatnonzero(good), p[good, k, 1]), 1)
    return of_grids("placket", "Chest", SOFT, p.reshape(-1, 3), [np.arange(rows * columns).reshape(rows, columns)], 1.0, fine)


#: WHAT LIES ON A PIECE AND IS IN ITS PICTURES, by how the names begin: {a light piece: fine pieces; "{n}" its number, "{side}" its side}
ON_IT = {"rib_": ("tie_{n}_{side}", "wire_{n}_{side}", "head_tie_{n}_{side}"), "coat": ("coat_", "lacing", "placket", "tie_", "head_tie_", "bound_"), "placket": ("coat", "lacing"),
         "fan_bar": ("fan_ties_{side}",), "fan_": ("fan_ties_{side}", "fan_wire_{n}_{side}"), "band": ("band_thread", "point_wire_"), "point_": ("point_wire_{side}",), "yoke": ("yoke_edge",),
         "pin": ("pin_ties",), "roll": ("pin_ties",), "jaw": ("jaw_ties",), "tooth_": ("teeth_string",), "hand_bone": ("hand_laces_{side}",), "palm": ("hand_laces_{side}",), "forearm": ("arm_cord_0_{side}", "arm_cord_1_{side}"),
         "shin_bone": ("shin_ties_{side}",), "shin_end": (), "shin_": ("shin_ties_{side}",), "shaft": ("shin_ties_{side}",)}


def fine_of(name, parts):
    """The fine pieces a light one's pictures are taken from: itself, and what lies on it. A name that ends in a number or a side is meant whole."""
    words = name.split("_")
    want = [v.format(n=words[1] if len(words) > 1 else "", side=words[-1]) for v in ON_IT.get(begins(name, ON_IT), ())]
    if name.startswith("vertebra_"):
        k = int(words[1])
        want = [f"bound_{k}"] + ([f"head_tie_{k // 2}_"] if k % 2 == 0 else [])
    return tuple(k for k in parts if k == name or any(k == v or k.startswith(v if v.endswith("_") else v + "_") for v in want))


def nets(parts, body, told, middle):
    out = []
    for name, part in parts.items():
        fine = fine_of(name, parts)
        if name.startswith(LEFT_OUT) or name.endswith("_threads"):
            continue
        if name == "coat":
            out.append(coat(part, body, middle, fine))
        elif name == "placket":
            out.append(placket(parts, fine))
        elif name == "yoke":
            out.append(yoke(part, fine))
        elif name == "trousers":
            points, charts, _ = sl.trousers_net(np.asarray(part["points"], float), told)
            out.append(of_grids(name, "Pants", SOFT, points, [chart.grid for chart in charts], 0.55, fine))
        elif name == "band":
            out.append(band(part, fine))
        elif name == "jaw":
            out.append(jaw(part, fine))
        elif name.startswith("vertebra"):
            out.append(star(name, part, fine))
        elif name.startswith("cord_tassel"):
            out.append(tassel(name, part, fine))
        elif key := begins(name, CORDS):
            out.append(cord(name, part, *CORDS[key], fine, body))
        elif part["kind"] == "bone":
            out.append(tube(name, part, *TUBES[begins(name, TUBES)], fine))
        elif key := begins(name, COARSE):
            out.append(linen(name, part, *COARSE[key], fine))
        else:
            out.append(sheet(name, part, *GRIDS[begins(name, GRIDS)], fine))
    for piece in out:
        facing(piece, parts)
    return out


def facing(piece, parts):
    """Turns each chart the way the fine piece looks."""
    own = parts["coat" if piece.name == "placket" else piece.name]
    normals = pb.normals_of(np.asarray(own["points"]), np.asarray(own["faces"]))
    p = piece.points[piece.corners]
    way = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    seen = on_fine(p.mean(1), dict(own, n=normals), "n") if piece.name != "placket" else np.tile((0, -1.0, 0), (len(p), 1))
    for k in range(piece.chart.max() + 1):
        here = piece.chart == k
        if here.any() and (way[here] * seen[here]).sum() < 0:
            piece.corners[here], piece.uv[here] = piece.corners[here][:, ::-1], piece.uv[here][:, ::-1]


# ---------------------------------------------------------------- the pictures' places


def placed(some):
    """{piece: uv, 0 to 1 from below left}, {(slot, material): side}"""
    out, sides = {}, {}
    for key in dict.fromkeys((piece.slot, piece.material) for piece in some):
        side, groups = SIDES.get(key, SIDE), []
        for piece in (piece for piece in some if (piece.slot, piece.material) == key):
            out[piece.name] = np.zeros_like(piece.uv)
            for k in np.unique(piece.chart):
                uv = piece.uv[piece.chart == k]
                turned = np.ptp(uv[..., 0]) > 1.6 * np.ptp(uv[..., 1]) and len(groups) >= 0 and piece.name.startswith(("rib", "fan", "cord"))
                uv = uv[..., ::-1] * (1, -1) if turned else uv
                low, size = uv.reshape(-1, 2).min(0), np.ptp(uv.reshape(-1, 2), axis=0)
                groups.append({"key": ("net", piece.name, k), "cm": tuple(size * piece.share), "most": (10 ** 6, 10 ** 6), "uv": (uv - low) / np.maximum(size, 1e-9), "piece": piece})
        before, export.DENSEST, export.PAD = (export.DENSEST, export.PAD), 200.0, 8 * side // 2048 + 2
        try:
            dense = export.packed(groups, side)
        finally:
            export.DENSEST, export.PAD = before
        for group in groups:
            x, y, wide, tall = group["rect"]
            out[group["piece"].name][group["piece"].chart == group["key"][2]] = np.stack([(x + group["uv"][..., 0] * wide) / side, 1 - (y + (1 - group["uv"][..., 1]) * tall) / side], -1)
        sides[key] = side
        print(f"## {key[0]} {key[1]}: {side} points, {len(groups)} rectangles, {dense:.1f} a cm, {sum(g['rect'][2] * g['rect'][3] for g in groups) / side ** 2:.0%} used", flush=True)
    return out, sides


# ---------------------------------------------------------------- what moves it


def near_weights(points, skin, held, many=16, soft=2.0):
    import player_mail_light as mail

    return mail.weights_near(np.asarray(points), skin, held, many, soft)


def weights_of(some, body):
    """{piece: [points, bones]}. CLOTH goes as the skin under it, softly, all layers of the shawl by one and the same field. A BONE has one hold: a rib and a vertebra that of
    the back at the height of the rib's head; a fan, seven parts collar bone and three upper arm (with half of each it leaned into the neck beside a raised arm)."""
    import player_clothes_worn as pw

    bone = {b: i for i, b in enumerate(body.bones)}
    eye, out = np.eye(len(bone)), {}
    legs, arms = body.held(("thigh", "calf", "foot", "ball")) > 0.5, body.arm > 0.5
    trunk = ~arms & (np.abs(body.corners[:, 0]) < 14) & (body.corners[:, 2] > 88)
    spine = [i for b, i in bone.items() if b.startswith(("spine", "pelvis"))]
    heights = np.arange(88.0, 152.0, 2.0)
    by_height = np.zeros((len(heights), len(bone)))
    for k, z in enumerate(heights):
        near = trunk & (np.abs(body.corners[:, 2] - z) < 4.0) & (body.corners[:, 1] > 2.0)
        by_height[k, spine] = body.weights[near][:, spine].mean(0)
    by_height /= by_height.sum(1, keepdims=True)

    def at_height(z):
        return np.stack([np.interp(z, heights, by_height[:, k]) for k in range(len(bone))], -1)
    belt = at_height(np.array([look.BELT[body.sex]]))
    for piece in some:
        p, name = piece.points, piece.name
        left = p[:, 0].mean() > 0
        side, own_side = "_l" if left else "_r", np.sign(body.corners[:, 0]) == (1 if left else -1)
        if piece.slot == "Head":
            w = eye[np.full(len(p), bone["head"])]
        elif name.startswith(("rib", "vertebra")):
            head = p[np.abs(p[:, 0]).argsort()[:8]][:, 2].mean() if name.startswith("rib") else p[:, 2].mean()
            low = p[:, 2].mean()
            w = np.repeat(at_height(np.array([0.65 * head + 0.35 * low])), len(p), 0)
        elif name.startswith("fan"):
            w = np.repeat((0.7 * eye[bone[f"clavicle{side}"]] + 0.3 * eye[bone[f"upperarm{side}"]])[None], len(p), 0)
        elif name == "pin" or name.startswith(("tooth", "teeth_cord")):
            w = np.repeat(at_height(np.array([150.0])), len(p), 0)
        elif name.startswith(("cord_end", "cord_tassel")):
            share = 0.55 * eased(look.BELT[body.sex] - 4 - p[:, 2], 0.0, 20.0)[:, None]
            near = near_weights(p, body.corners[legs & own_side], body.weights[legs & own_side], 24, 3.0)
            w = (1 - share) * belt + share * near
        elif piece.slot == "Belt":
            w = np.repeat(belt, len(p), 0)
        elif piece.slot == "Hands":
            held = arms & own_side
            if finger := begins(name, FINGERS):                            # a finger's binding goes with its own finger, not with the one beside it
                held &= body.held(tuple(f"{other}_0" for other in FINGERS if other != finger)) < 0.1
            w = near_weights(p, body.corners[held], body.weights[held], 10 if finger else 16, 0.8)
            if name.startswith("hand_bone"):
                w = np.repeat(eye[bone[f"hand{side}"]][None], len(p), 0)
        elif piece.slot == "Boots":
            w = near_weights(p, body.corners[legs & own_side], body.weights[legs & own_side], 12, 1.2)
            if name.startswith("shin_bone"):
                w = np.repeat(eye[bone[f"calf{side}"]][None], len(p), 0)
        elif name.startswith("strip_"):
            top = p[:, 2].max()
            skin = ~arms & (body.corners[:, 2] < top + 4)
            near = near_weights(p, body.corners[skin], body.weights[skin], 24, 2.6)
            share = eased(top - p[:, 2], 2.0, 12.0)[:, None]
            w = (1 - share) * near_weights(p[p[:, 2] > top - 2], body.corners[skin], body.weights[skin], 24, 2.6).mean(0) + share * near
        elif piece.slot == "Shoulders":
            w = near_weights(p, body.corners, body.weights, 48, 3.4)
            if name.startswith("outer"):
                w = near_weights(p, body.corners[arms & own_side], body.weights[arms & own_side], 32, 3.4) * 0.8 + 0.2 * w
        else:
            limb = np.ones(len(body.corners), bool) if piece.slot == "Chest" else ~arms
            w = near_weights(p, body.corners[limb], body.weights[limb], 12, 1.3)
            if name == "coat":
                w = pw.evened(w, np.column_stack([piece.corners, piece.corners[:, 0]]), 3)
        out[name] = pw.fewest(w / w.sum(1, keepdims=True))
    return out


FINGERS = ("thumb", "index", "middle", "ring", "pinky")
STIFF = ("rib", "vertebra", "fan", "tooth", "hand_bone", "shin_bone", "jaw", "point")


def carried(some, body, new, hands):
    """{piece: its points} on another body, `new` its skin."""
    out = {}
    for soft, own in ((0.6, True), (2.4, False)):
        named = [piece for piece in some if piece.slot != "Head" and (piece.slot == "Hands" and not piece.name.startswith("forearm")) == own]
        start = np.cumsum([0] + [len(piece.points) for piece in named])
        faces = body.faces[hands[body.faces].all(1)] if own else body.faces
        moved = both.following({both.MIDDLE: np.vstack([piece.points for piece in named])}, {both.MIDDLE: body.corners}, {both.MIDDLE: new}, faces, full=9.0, fade=9.0, soft=soft)[both.MIDDLE]
        for piece, points in zip(named, np.split(moved, start[1:-1]), strict=True):
            out[piece.name] = stiff(piece, points) if piece.name.startswith(STIFF) or piece.name == "pin" else points
    return out | {piece.name: piece.points.copy() for piece in some if piece.slot == "Head"}


#: cm over the floor: the middle of the sole.
SOLE = 1.4


def apart(some, points, body, step=0.30):
    """The layers on the shins stand clear of each other, which cut through each other once they are made of few places: the rounds of linen off the boots' shafts, and the
    trousers, where the shafts cover them, close on the skin."""
    from mathutils import Vector

    for piece in some:
        if piece.name.startswith(("shin_0", "shin_1", "shin_2")):
            points[piece.name] = points[piece.name] + step * both.normals_of(points[piece.name], piece.corners)
            net = points[piece.name].reshape(-1, GRIDS["shin"][1], 3)           # its two ends meet at the back: the slit between them showed what lies under it
            net[:, [0, -1]] = net[:, [0, -1]].mean(1, keepdims=True)
        if piece.slot == "Hands" and piece.name.startswith(("palm", *FINGERS)):      # a fist stretches the skin under the bindings further than their few points follow
            points[piece.name] = points[piece.name] + (0.16 if piece.name.startswith("palm") else 0.09) * both.normals_of(points[piece.name], piece.corners)
        if piece.name.startswith("foot"):                                     # under the arch the shoe comes down on its sole: one could look in between
            its = points[piece.name]
            for pole, ring in ((slice(0, 16), slice(16, 32)), (slice(-16, None), slice(-32, -16))):       # the heel's last point was tucked in, a dark hole from behind
                middle = its[ring].mean(0)
                out = bones.unit((middle - its.mean(0))[None])[0]
                if (its[pole][0] - middle) @ out < 0.15:
                    its[pole] = middle + 0.15 * out
            share = eased(-both.normals_of(its, piece.corners)[:, 2], 0.05, 0.35) * eased(its[:, 1].max() - its[:, 1], 2.5, 5.0) * (1 - eased(its[:, 2], 3.5, 6.0))      # not the heel, which stands on it
            points[piece.name] = its - np.outer(share * np.maximum(its[:, 2] - SOLE, 0.0), UP)
    skin, trousers = tree_of(body.corners, body.faces), points["trousers"].copy()
    for i in np.flatnonzero(trousers[:, 2] < 40.0):
        at, way, _, _ = skin.find_nearest(Vector(trousers[i]))
        trousers[i] += eased(40.0 - trousers[i, 2], 0.0, 4.0) * (np.array(at) + 0.22 * np.array(way) - trousers[i])
    points["trousers"] = trousers


def on_todays_shoulders(some, fine, sex):
    """{piece: its points} on the middle body as the game has it: the fine set was made on the shoulder tops of before 2026-12-31, up to 2.4 cm from today's; the head's file has the same points in both."""
    import player_bone_cloth as bc
    import player_worn_on_heads as on_heads

    old = bc.Person(worn.BODIES, fine, sex)
    new, head = old.corners.copy(), on_heads.head(on_heads.WHOSE[sex])
    below = old.corners[old.of_body:, 2] < old.at["head"][2] - 2.0                       # above it both are one and the same
    new[old.of_body:][below] = head[below]
    return carried(some, old, new, old.held(("hand", *pb.ARM[3:])) > 0.3)


#: By what share of its length a rib is longer or shorter on another body: on a broad back it ends sooner, for it is a bone.
GROWS = 0.06


#: cm the shawl stands over the other sets' chest pieces, at most how far it is moved for that, and how broad each step is evened.
OVER, FURTHEST, BROAD = 0.25, 1.6, 2.6


def over_others(some, points, others, which, skin, skin_faces):
    """THE SHAWL IS WORN OVER THE OTHER SETS' CHESTS TOO: where one of them comes through its outermost layer, all layers go outward together, in one smooth field that is the same
    for all of them; a fan goes as one thing. `others`: {name: (faces, {body: points})}. Answers the furthest step, cm."""
    cloth = [piece for piece in some if piece.slot == "Shoulders" and piece.name.startswith(("linen", "nape", "outer", "tooth", "teeth_cord"))]
    at = np.vstack([points[piece.name] for piece in cloth])
    need, out, skins = np.zeros(len(at)), np.zeros_like(at), both.normals_of(skin, skin_faces)
    for rows in np.array_split(np.arange(len(at)), len(at) // 100 + 1):                           # outward is away from the skin under it: a chest's nearest place may be the flank beside an arm
        far = ((at[rows, None] - skin[None]) ** 2).sum(2)
        share = np.exp(-(far - far.min(1, keepdims=True)) / 2.0)
        out[rows] = share @ skins
    way = bones.unit(out)
    for faces, its in others.values():
        chest = its[which]
        ways = both.normals_of(chest, faces)
        for rows in np.array_split(np.arange(len(at)), len(at) // 200 + 1):
            far = ((at[rows, None] - chest[None]) ** 2).sum(2)
            near = far.argmin(1)
            short = OVER - ((at[rows] - chest[near]) * ways[near]).sum(1)
            short[(far.min(1) > 2.5 ** 2) | (short > 3.0) | ((ways[near] * way[rows]).sum(1) < 0.5)] = 0      # the far side of a collar, or a fold of the chest's own
            need[rows] = np.maximum(need[rows], short)
    for i in np.flatnonzero(need > 0):                                                              # a layer under another one is not seen
        off = at - at[i]
        up = off @ way[i]
        if ((up > 0.3) & (up < 4.0) & ((off ** 2).sum(1) - up ** 2 < 1.0)).any():
            need[i] = 0
    step = np.minimum(need, FURTHEST)[:, None] * way

    def field(places):
        out = np.zeros_like(places)
        pushed = np.flatnonzero(need > 0)
        for rows in np.array_split(np.arange(len(places)), len(places) // 200 + 1):
            if not len(pushed):
                break
            far = np.sqrt(((places[rows, None] - at[pushed][None]) ** 2).sum(2))
            reach = np.exp(-np.maximum(far - 1.0, 0) ** 2 / (2 * BROAD ** 2))                # whole within 1 cm of a place that needs it, fading round it
            share = reach ** 3
            out[rows] = (share @ step[pushed]) / np.maximum(share.sum(1), 1e-9)[:, None] * reach.max(1)[:, None]
        return out

    for piece in some:
        if piece.slot == "Shoulders":
            own = field(points[piece.name])
            points[piece.name] = points[piece.name] + (own.mean(0) if piece.material == SOLID else own)
    return float(np.linalg.norm(field(at), axis=1).max())


def stiff(piece, moved):
    """A short bone turned and moved as one; of a rib each cut by itself, its turn read from a hand's breadth of it, so that it is laid along the new back and no cut changes."""
    if not piece.name.startswith("rib"):
        turn, shift = sl.stiffly(piece.points, moved)
        return piece.points @ turn.T + shift
    cuts = piece.sections.max() + 1
    was = np.array([piece.points[piece.sections == k].mean(0) for k in range(cuts)])
    now = bones.calm(np.array([moved[piece.sections == k].mean(0) for k in range(cuts)]), 2)
    turned = [sl.stiffly(piece.points[near], moved[near])[0] for near in (np.abs(piece.sections - k) <= 2 for k in range(cuts))]
    out = bones.unit((was - (0, was[:, 1].mean() - 8.0, 0)) * (1, 1, 0))                 # away from the trunk's middle
    looks = np.array([turn @ o for turn, o in zip(turned, out, strict=True)])
    old, new = (np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]) for line in (was, now))
    share = new[-1] / old[-1]
    at = np.minimum(old * (np.clip(share, 1 - GROWS, 1 + GROWS) if share > 1 - GROWS else share), new[-1])
    along = lambda line: np.stack([np.interp(at, new, line[:, k]) for k in range(3)], 1)                         # noqa: E731
    first, last = frames(was, out), frames(along(now), along(looks))
    done = np.zeros_like(moved)
    for k, middle in enumerate(along(now)):
        here = piece.sections == k
        done[here] = (piece.points[here] - was[k]) @ (last[k] @ first[k].T).T + middle
    return done


def frames(line, out):
    """[cut, 3, 3]: along the bone, outward, and across both, as columns."""
    along = bones.unit(np.gradient(line, axis=0))
    out = bones.unit(out - along * (out * along).sum(1, keepdims=True))
    return np.stack([along, out, np.cross(along, out)], 2)


def over_the_coat(some, shapes, base, rounds=3):
    """Every rib and vertebra as far over the leather as on the middle body, `base` {name: (foot points' gaps)}; answers the largest step."""
    if rounds > 1:
        return max(over_the_coat(some, shapes, base, 1) for _ in range(rounds))
    told, most = gaps_over_coat(some, shapes), 0.0
    for piece in some:
        if piece.name not in told:
            continue
        gap, way = told[piece.name]
        step = base[piece.name][0] - gap
        if piece.name.startswith("rib"):
            step = bones.calm(step, 2)
            shapes[piece.name] = shapes[piece.name] + (way * step[:, None])[piece.sections]
        else:
            shapes[piece.name] = shapes[piece.name] + way * step[:, None]
        most = max(most, float(np.abs(step).max()))
    return most


def gaps_over_coat(some, shapes):
    """{rib or vertebra: (how far each cut's nearest point lies over the coat, cm; the way out there)}"""
    from mathutils import Vector

    leather = next(piece for piece in some if piece.name == "coat")
    tree, out = tree_of(shapes["coat"], leather.corners), {}
    for piece in some:
        if not piece.name.startswith(("rib", "vertebra")):
            continue
        p, gap, ways = shapes[piece.name], [], []
        which = piece.sections if piece.name.startswith("rib") else np.zeros(len(p), int)
        for k in range(which.max() + 1):
            own = []
            for q in p[which == k]:
                at, look_, _, _ = tree.find_nearest(Vector(q))
                own.append((float((Vector(q) - at) @ look_), *look_))
            own = np.array(own)
            own = own[own[:, 0].argsort()]
            gap.append(own[:2, 0].mean())
            ways.append(bones.unit(own[:, 1:].mean(0)))
        out[piece.name] = np.array(gap), np.array(ways)
    return out


def main(words):
    bodies, fine_, work, sex, *chests = words
    start, work = time.time(), pathlib.Path(work)
    parts, _ = worn.parts_of(pathlib.Path(fine_) / f"worn_{sex}.npz")
    with np.load(worn.TROUSERS.format(sex)) as told:
        told = {k: told[k] for k in told.files}
    body = look.body(sex, "Middle")
    import player_shell as ps

    m = ps.Measured(body, 1, over=(np.asarray(told["trousers"], float), np.asarray(told["trousers_faces"])))
    some = nets(parts, body, told, lambda z: np.interp(z, m.zs, m.middle))
    uv, _ = placed(some)
    count = {}
    for piece in some:
        count.setdefault(piece.slot, {})[piece.name] = len(piece.corners)
    total = {slot: sum(own.values()) for slot, own in count.items()}
    print(f"## {sex}: {sum(total.values())} triangles of at most {MOST}: {total}", flush=True)
    print("##   the largest:", sorted(((v, k) for own in count.values() for k, v in own.items()), reverse=True)[:24], flush=True)
    flat = {piece.name: piece.points.copy() for piece in some}
    np.savez_compressed(work / f"light_{sex}_Flat.npz", **{k: v.astype(np.float32) for k, v in flat.items()})
    held = weights_of(some, body)
    kept = {}
    for piece in some:
        kept |= {f"{piece.name}/corners": piece.corners, f"{piece.name}/uv": uv[piece.name].astype(np.float32), f"{piece.name}/weights": held[piece.name].astype(np.float32),
                 f"{piece.name}/slot": np.array([piece.slot, piece.material]), f"{piece.name}/fine": np.array(piece.fine)}
        if piece.sections is not None:
            kept[f"{piece.name}/sections"] = piece.sections
    np.savez_compressed(work / f"light_{sex}.npz", names=np.array([piece.name for piece in some]), bones=np.array(body.bones), **kept)
    hands, base = body.held(("hand", *pb.ARM[3:])) > 0.3, gaps_over_coat(some, flat)
    shapes = {both.MIDDLE: on_todays_shoulders(some, pathlib.Path(fine_), sex)}
    print(f"## {sex}: laid on the shoulder tops of the game's heads, by at most {max(np.linalg.norm(shapes[both.MIDDLE][k] - flat[k], axis=1).max() for k in flat):.1f} cm; "
          f"bones laid back over the leather by at most {over_the_coat(some, shapes[both.MIDDLE], base):.2f} cm", flush=True)
    apart(some, shapes[both.MIDDLE], body)
    for piece in some:
        piece.points = shapes[both.MIDDLE][piece.name]
    print("## bones over the leather, as made: %.2f to %.2f cm" % (min(g.min() for g, _ in base.values()), max(g.max() for g, _ in base.values())), flush=True)
    for which in both.ENDS:
        shapes[which] = carried(some, body, look.body(sex, which).corners, hands)
        print(f"## {sex} {which}: furthest moved {max(np.linalg.norm(shapes[which][k] - shapes[both.MIDDLE][k], axis=1).max() for k in flat):.1f} cm; bones laid back over the leather by at most {over_the_coat(some, shapes[which], base):.2f} cm", flush=True)
    if chests:
        with np.load(chests[0]) as told:
            sets = {name[:-6]: (told[name], {which: told[f"{name[:-6]}/{which}"].astype(float) for which in shapes}) for name in told.files if name.endswith(f"_{sex}/faces")}
        skin_faces = both.triangles_of(body.faces)
        print(f"## {sex}: the shawl goes outward over the chests of {', '.join(sets)} by at most", {which: round(over_others(some, points, sets, which, look.body(sex, which).corners.astype(float), skin_faces), 2) for which, points in shapes.items()}, flush=True)
    for which, points in shapes.items():
        np.savez_compressed(work / f"light_{sex}_{which}.npz", **{k: v.astype(np.float32) for k, v in points.items()})
    print(f"## nets {sex}: {time.time() - start:.0f} s", flush=True)


if __name__ == "__main__" and "--" in sys.argv:
    main(sys.argv[sys.argv.index("--") + 1:])
