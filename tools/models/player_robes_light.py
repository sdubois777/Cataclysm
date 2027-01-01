"""The robes' light meshes: what the game draws, cut out of the fine model so that a bake lies on it place for place.

    nets(told, body, pieces)   [Net, ...]: every light piece on one body, with the same points in the same order on all ten

EVERY PIECE OF THE ROBES IS A GRID, so its light net is some of its rows and columns and its place in the picture is a rectangle (`Chart`)
as broad and as long as it is in centimetres on the middle body. The coat is one net and nine rectangles: front and back from the sash to
the neck, the strips under the arms, the sleeves and the four tails; borders, seams, hems and the star have no net of their own, they are in
the coat's pictures. The tails have an inner side and a cut edge, since one looks into them in a run.

Runs inside Blender and outside it. Lengths are centimetres, front -Y, left +X.
"""

from __future__ import annotations

import dataclasses
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_clothes_body as pb  # noqa: E402
import player_robes_laid as laid  # noqa: E402
from player_robes_folds import calm  # noqa: E402

SOFT, SOLID = "Gear_Soft", "Gear_Solid"
SLOTS = ("Head", "Shoulders", "Chest", "Hands", "Belt", "Pants", "Boots")
MOST = 38308                    # triangles of a whole person: the first set's
LINED = 0.34                    # the inner side of a tail lies this far under its outer one


@dataclasses.dataclass
class Chart:
    """A rectangle of the picture: a grid of a net's points (the last column of a closed one is its first again)."""

    name: str
    grid: np.ndarray
    share: float = 1.0          # how many of the picture's points a centimetre of it gets, 1: as many as the rest


@dataclasses.dataclass
class Net:
    name: str
    slot: str
    material: str
    points: np.ndarray
    charts: list
    fine: tuple                 # the fine pieces its pictures are taken from
    source: np.ndarray | None = None        # the fine points its points are, for the coat and the trousers


def slot_of(name):
    """(slot, material place) of a fine piece."""
    if name in ("circlet", "stone", "setting"):
        return "Head", SOLID
    if name == "clasp":
        return "Belt", SOLID
    for slot, begins in (("Shoulders", ("amice",)), ("Belt", ("sash", "knot", "end")), ("Hands", ("wrap_",)), ("Boots", ("slipper", "shaft")), ("Pants", ("trousers", "stitch"))):
        if name.startswith(begins):
            return slot, SOFT
    return "Chest", SOFT


def shape_of(points, faces):
    """(rows, columns, closed) of a piece that is a grid of `player_robes_laid.grid_faces`."""
    columns = sorted(int(k) for k in faces[0])[2]
    first = np.asarray(faces[:columns])
    return len(points) // columns, columns, bool(((first == 0).any(1) & (first == columns - 1).any(1)).any())


def sampled(points, faces, rows, columns):
    """Some places of a grid as a net: `rows` and `columns` are shares of its length and breadth (0 to 1), a closed one's columns without 1."""
    r, c, closed = shape_of(points, faces)
    q = np.asarray(points).reshape(r, c, 3)
    if closed:
        q = np.concatenate([q, q[:, :1]], 1)
    u, v = np.asarray(rows, float) * (r - 1), np.asarray(columns, float) * (q.shape[1] - 1)
    a, b = np.minimum(u.astype(int), r - 2), np.minimum(v.astype(int), q.shape[1] - 2)
    s, t = (u - a)[:, None, None], (v - b)[None, :, None]
    out = (q[a][:, b] * (1 - t) + q[a][:, b + 1] * t) * (1 - s) + (q[a + 1][:, b] * (1 - t) + q[a + 1][:, b + 1] * t) * s
    n = np.arange(len(u) * len(v)).reshape(len(u), len(v))
    return out.reshape(-1, 3), np.column_stack([n, n[:, 0]]) if closed else n


def spread(count, *more):
    """`count` even shares from 0 to 1, and some more."""
    return np.unique(np.round(np.concatenate([np.linspace(0, 1, count), more]), 5))


def once_round(count):
    return np.arange(count) / count


def coat_net(told, f):
    """The coat: every fourth row and column of its fine net, drawn even first, so that no single fold's top is taken for its middle."""
    p, faces = told["coat"], told["coat_faces"]
    even = calm(p, faces, 3)
    even = even + pb.normals_of(even, faces) * 0.32                      # the wool's outer side
    half, around = told["coat_front"].shape[1] // 2, told["coat_ring"].shape[1]
    ring = told["coat_ring"]
    quarter = around // 4
    grids = {"front": laid.trunk(told), "back": laid.back_of(told), "side_left": ring[:, half: 2 * quarter - half + 1], "side_right": ring[:, 2 * quarter + half: around - half + 1]}
    grids |= {f"sleeve_{s}": np.column_stack([told[f"coat_sleeve_{s}"], told[f"coat_sleeve_{s}"][:, 0]]) for s in ("left", "right")}
    grids |= {k: told[f"coat_{k}"] for k in laid.TAILS}
    grids = {k: g[::f, ::f] for k, g in grids.items()}
    own = np.unique(np.concatenate([g.ravel() for g in grids.values()]))
    number = np.full(len(p), -1)
    number[own] = np.arange(len(own))
    charts = [Chart(k, number[g]) for k, g in grids.items()]
    points, source = [even[own]], [own]
    count = len(own)
    normals = pb.normals_of(even, faces)
    for k in laid.TAILS:                                                # the inner side, and the cut edge between the two
        g = grids[k][1:]
        n = np.arange(g.size).reshape(g.shape) + count
        points.append(even[g].reshape(-1, 3) - normals[g].reshape(-1, 3) * LINED)
        source.append(g.ravel())
        count += g.size
        charts.append(Chart(f"{k}_inside", n[:, ::-1], 0.35))
        rim = lambda a: np.concatenate([a[:, 0], a[-1, 1:-1], a[::-1, -1]])  # noqa: E731
        charts.append(Chart(f"{k}_edge", np.stack([rim(number[g]), rim(n)], 1), 0.35))
    return Net("coat", "Chest", SOFT, np.vstack(points), charts, ("coat", "wrap", "seam_", "hem_", "edge_", "star"), np.concatenate(source))


def trousers_net(told, f):
    p, faces = told["trousers"], told["trousers_faces"]
    even = calm(p, faces, 3)
    even = even + pb.normals_of(even, faces) * 0.20
    grids = {k: np.column_stack([g, g[:, 0]])[::f, ::f] for k, g in ((k, told[f"trousers_{k}"]) for k in ("ring", "left", "right"))}
    own = np.unique(np.concatenate([g.ravel() for g in grids.values()]))
    number = np.full(len(p), -1)
    number[own] = np.arange(len(own))
    return Net("trousers", "Pants", SOFT, even[own], [Chart(k, number[g]) for k, g in grids.items()], ("trousers", "stitch_"), own)


def circlet_columns(points, faces):
    """The band's columns: each point's tip and its two feet, and places between them."""
    r, c, _ = shape_of(points, faces)
    top = np.asarray(points).reshape(r, c, 3)[51, :, 2] - np.asarray(points).reshape(r, c, 3)[39, :, 2]
    tips = np.flatnonzero((top > np.roll(top, 1)) & (top >= np.roll(top, -1)) & (top > 0.6))
    feet = np.array([c * 0.082 / (2 * np.pi)] * len(tips))
    feet[tips == tips[np.minimum(tips, c - tips).argmin()]] = c * 0.107 / (2 * np.pi)
    ends = np.sort(np.concatenate([tips, tips - feet, tips + feet]) % c)
    between = []
    for a, b in zip(ends, np.roll(ends, -1), strict=True):
        gap = (b - a) % c
        between += [(a + gap * k / (n + 1)) % c for n in [int(gap // 9)] for k in range(1, n + 1)]
    return np.sort(np.concatenate([ends, between])) / c


def nets(told, pieces, counts=None):
    """Every light piece of one body. `pieces`: the fine ones. `counts`: {strip: rows} of the middle body, which every other body takes; a
    dictionary that is given empty is filled."""
    f = int(told["fine"])
    counts = {} if counts is None else counts
    out = [coat_net(told, f), trousers_net(told, f)]

    def add(name, rows, columns, share=1.0):
        points, faces = np.asarray(pieces[name][0]), np.asarray(pieces[name][1])
        q, grid = sampled(points, faces, rows, columns)
        slot, material = slot_of(name)
        out.append(Net(name, slot, material, q, [Chart(name, grid, share)], (name,)))
        return out[-1]

    add("collar", spread(44), (0, 0.02, 0.26, 0.5, 0.74, 0.98, 1))
    q = out[-1]                                                         # its inner side, towards the neck
    grid = q.charts[0].grid[:, 1:-1]
    middle = q.points.mean(0) * (1, 1, 0)
    way = laid.unit((q.points[grid] - middle) * (1, 1, 0))
    n = np.arange(grid.size).reshape(grid.shape) + len(q.points)
    q.charts += [Chart("collar_inside", n[:, ::-1], 0.35), Chart("collar_edge", np.stack([grid[:, -1], n[:, -1]], 1))]
    q.points = np.vstack([q.points, (q.points[grid] - way * 0.45).reshape(-1, 3)])
    add("undercollar", spread(29), (0, 0.1, 0.4, 0.7, 1), 0.6)
    for side in ("left", "right"):
        add(f"cuff_{side}", np.array([0, 2, 4, 20, 38, 54, 63, 65, 66, 68]) / 68, once_round(22))
    add("amice", np.array([0, 1, 12, 40, 68, 96, 124, 148, 166, 175, 179, 180]) / 180, spread(64, 0.001, 0.999))
    for k in (0, 1):
        add(f"sash{k}", spread(11, 0.03, 0.97), once_round(48))
        add(f"end{k}", spread(13), spread(12), 1.0)
    add("knot", spread(9), once_round(16))
    add("clasp", (0, 0.36, 0.5, 0.72, 0.86, 1), once_round(16))
    for side in (1, -1):
        for name, turn, share in (("wrap_hand", 12, 1.0), ("wrap_cross", 11, 1.0), ("wrap_leather", 11, 1.0), ("shaft", 11, 1.0), ("shaft_ankle", 11, 1.0), ("shaft_cross", 11, 1.0)):
            name = f"{name}{side}"
            rows = counts.setdefault(name, int(round(shape_of(*pieces[name][:2])[0] / 64 * turn)) + 1)
            add(name, spread(rows), (0, 0.1, 0.5, 0.9, 1) if name.startswith(("wrap_hand", "shaft1", "shaft-", "wrap_cross")) else (0, 0.1, 0.9, 1), share)
        add(f"slipper{side}", np.concatenate([[0, 0.012], np.linspace(0.03, 0.95, 20), [0.975, 0.99, 1]]), once_round(18))
    add("circlet", np.array([0, 12, 25, 26, 39, 51, 52]) / 52, circlet_columns(*pieces["circlet"][:2]), 1.6)
    add("setting", spread(6), once_round(16), 1.6)
    add("stone", spread(4), once_round(8), 1.6)
    return out


#: What lies over what on a limb, from the inside out; the gap in cm. Eleven sections a turn cut 2 mm off a round, more than the layers lie apart.
OVER = (("shaft{0}", "shaft_ankle{0}", 0.10), ("shaft{0}", "shaft_cross{0}", 0.12), ("wrap_hand{0}", "wrap_cross{0}", 0.08), ("wrap_hand{0}", "wrap_leather{0}", 0.14),
        ("wrap_cross{0}", "wrap_leather{0}", 0.08), ("long_wrap_hand{0}", "long_wrap_cross{0}", 0.08), ("long_wrap_hand{0}", "long_wrap_leather{0}", 0.14),
        ("long_wrap_cross{0}", "long_wrap_leather{0}", 0.08))
#: places in a triangle where a layer is asked how far it lies from the other
ASKED = np.array([(a, b, 4 - a - b) for a in range(5) for b in range(5 - a)]) / 4


def set_apart(points, corners, other, others, line, gap, inwards=False, below=None, rounds=14):
    """`points` of a layer moved until it lies `gap` over the layer `other` (its triangles `others`), or under it (`inwards`), at its corners
    and between them. Measured straight out from the limb: `line` is (a point of its bone, the bone's way), and the limb's middle is taken
    anew at every height. What stands above the height `below` is left, and what is more than 1.5 cm wrong: that is no layer, but an end."""
    from mathutils.bvhtree import BVHTree

    points, other = np.array(points, float), np.asarray(other, float)
    tree = BVHTree.FromPolygons(other.tolist(), np.asarray(others).tolist())
    start, along = np.asarray(line[0], float), laid.unit(np.asarray(line[1], float))
    heights = (other - start) @ along
    side = other - start - heights[:, None] * along
    steps = np.arange(heights.min(), heights.max() + 1.0, 1.0)
    middles = []
    for h in steps:
        ring = side[np.abs(heights - h) < 2.5]
        middles.append((ring.min(0) + ring.max(0)) / 2 if len(ring) > 8 else np.full(3, np.nan))
    middles = np.array(middles)
    known = ~np.isnan(middles[:, 0])
    middles = np.stack([np.interp(steps, steps[known], middles[known, k]) for k in range(3)], 1)
    corners = [c for c in corners if ((points[c] - start) @ along > steps[0] - 1).all() and ((points[c] - start) @ along < steps[-1] + 1).all()]
    for _ in range(rounds):
        most, way = np.zeros(len(points)), np.zeros_like(points)
        for corner in corners:
            for share in ASKED:
                q = share @ points[corner]
                if below is not None and q[2] > below:
                    continue
                h = float((q - start) @ along)
                middle = start + h * along + np.array([np.interp(h, steps, middles[:, k]) for k in range(3)])
                out = q - middle
                far = float(np.linalg.norm(out))
                out /= max(far, 1e-6)
                if inwards:
                    hit = tree.ray_cast(middle.tolist(), out.tolist(), 20.0)[3]
                    short = 0.0 if hit is None else far + gap - hit
                else:
                    hit = tree.ray_cast((middle + 20.0 * out).tolist(), (-out).tolist(), 20.0)[3]
                    short = 0.0 if hit is None else 20.0 - hit + gap - far
                if not 0 < short < 1.5:
                    continue
                for v, w in zip(corner, share, strict=True):
                    if w >= 0.25 and short > most[v]:
                        most[v], way[v] = short, -out if inwards else out
        if most.max() < 0.01:
            break
        points += way * most[:, None] * 0.7
    return points


def layered(some, bones):
    """The nets with the bands over the wraps and the trousers under the shin wraps, none through another; answers how far a point went at
    most. `bones`: {("leg" or "arm", 1 left, -1 right): (a point of the bone, its way)}."""
    named, far = {net.name: net for net in some}, 0.0
    for side in (1, -1):
        for under, over, gap in OVER:
            low, high = named[under.format(side)], named[over.format(side)]
            moved = set_apart(high.points, corners_of(high)[0], low.points, corners_of(low)[0], bones["leg" if under.startswith("shaft") else "arm", side], gap)
            far, high.points = max(far, np.linalg.norm(moved - high.points, axis=1).max()), moved
        shaft, legs = named[f"shaft{side}"], named["trousers"]
        corners = corners_of(legs)[0]
        corners = corners[(np.sign(legs.points[corners][:, :, 0]) == np.sign(shaft.points[:, 0].mean())).all(1)]
        moved = set_apart(legs.points, corners, shaft.points, corners_of(shaft)[0], bones["leg", side], 0.25, True, shaft.points[:, 2].max() - 0.6)
        far, legs.points = max(far, np.linalg.norm(moved - legs.points, axis=1).max()), moved
    return far


def corners_of(net):
    """(triangles [t, 3] of the net's points, the chart of each, their places in the chart [t, 3, 2] as row and column numbers)."""
    corners, which, places = [], [], []
    for k, chart in enumerate(net.charts):
        g = chart.grid
        r, c = np.meshgrid(np.arange(g.shape[0] - 1), np.arange(g.shape[1] - 1), indexing="ij")
        r, c = r.ravel(), c.ravel()
        for ways in (((0, 0), (0, 1), (1, 1)), ((0, 0), (1, 1), (1, 0))):
            corners.append(np.stack([g[r + a, c + b] for a, b in ways], 1))
            places.append(np.stack([np.stack([r + a, c + b], -1) for a, b in ways], 1))
            which.append(np.full(len(r), k))
    corners, which, places = np.concatenate(corners), np.concatenate(which), np.concatenate(places)
    p = net.points[corners]
    whole = np.linalg.norm(np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), axis=1) > 1e-6
    whole &= (corners[:, 0] != corners[:, 1]) & (corners[:, 1] != corners[:, 2]) & (corners[:, 0] != corners[:, 2])
    return corners[whole], which[whole], places[whole]


def turned_out(net, corners, which, fine):
    """`corners` with each chart turned the way the fine surface looks. `fine`: (points, normals) of the pieces the net is taken from;
    an inside looks the other way, a cut edge away from its own piece's middle. Also which triangles were turned."""
    from mathutils.kdtree import KDTree

    tree = KDTree(len(fine[0]))
    for i, q in enumerate(fine[0]):
        tree.insert(q, i)
    tree.balance()
    corners, turned = corners.copy(), np.zeros(len(corners), bool)
    p = net.points[corners]
    way, middle = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), p.mean(1)
    named = {chart.name: chart for chart in net.charts}
    for k, chart in enumerate(net.charts):
        own = np.flatnonzero(which == k)
        some = own[:: max(1, len(own) // 200)]
        if chart.name.endswith("_edge"):
            out = middle[some] - net.points[named[chart.name[:-5]].grid].reshape(-1, 3).mean(0)
        else:
            out = np.array([fine[1][tree.find(q)[1]] for q in middle[some]]) * (-1 if chart.name.endswith("_inside") else 1)
        if len(own) and (way[some] * out).sum() < 0:
            corners[own] = corners[own][:, ::-1]
            turned[own] = True
    return corners, turned


def sizes(net):
    """{chart: (wide, tall) in cm}: columns run across the rectangle, rows up it; each as long as it is at most places."""
    out = {}
    for chart in net.charts:
        p = net.points[chart.grid]
        across, along = (np.linalg.norm(np.diff(p, axis=k), axis=2) for k in (1, 0))
        out[chart.name] = (np.percentile(across.sum(1), 80) * chart.share, np.percentile(along.sum(0), 80) * chart.share)
    return out


def places_in(net):
    """{chart: (across [columns], up [rows])}, 0 to 1: where each column and row lies in the rectangle, by the mean way along the net."""
    out = {}
    for chart in net.charts:
        p = net.points[chart.grid]
        both = []
        for k in (1, 0):
            step = np.linalg.norm(np.diff(p, axis=k), axis=2).mean(1 - k)
            way = np.concatenate([[0], np.cumsum(np.maximum(step, 1e-3 * step.max()))])
            both.append(way / way[-1])
        out[chart.name] = tuple(both)
    return out
