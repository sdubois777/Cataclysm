"""Death's silent village: every thing as a model of its own, light, with its origin on the ground, so that a plan can set it down turned and mixed.

The shapes are the look sample's (`village_scene.py`, `village_scene_things.py`), made on a bench of level ground with the light switch on
(`village_parts.LIGHT`). Needs numpy only, no Blender:

    python tools/models/village_pieces.py            every piece's name, kind, triangles and size

A piece's front: a house's door is on its own -y side and its long side lies along x; a grave, its stone and its lid look towards -x, where
the city lies on a floor; the chapel's door is at its -x end; a shed is open towards -y. Lengths are cm.
"""

from __future__ import annotations

import dataclasses
import functools
import zlib

import numpy as np
import village_parts as parts
import village_scene as scene
import village_scene_things as things
from field import noise

#: A house's form: width, length, height of its walls and of its roof in metres, and what the look sample calls it
FORMS = {
    "chimney": (6.8, 9.5, 2.9, 4.6, "chimney"), "prop": (7.4, 11.0, 3.1, 4.6, "prop"), "fallen": (7.6, 11.6, 3.3, 4.7, "fallen"),
    "barn": (8.0, 15.6, 3.5, 4.4, "barn"), "half": (7.0, 10.0, 3.0, 4.6, "half"), "small": (6.0, 7.4, 2.7, 4.0, "plain"),
}
#: Half the length of each shed in cm; it is 6 m deep
SHEDS = (680.0, 450.0, 300.0)
#: An open grave's own ground: a strip of 4 x 2 m, half a cell, in points of 12.5 cm. The stone stands at `STONE` in it, in metres.
STRIP, STRIP_STEP, STONE = (4.0, 2.0), 0.125, (1.4, -0.36)
#: The hole's middle lies this far before the stone, and it is this long and wide to each side and this deep (m, m, m, cm): the sample's
HOLE = (1.2, 1.02, 0.44, 165.0)


class Bench(scene.Village):
    """Level ground at height 0 on which one thing is made, light."""

    def __init__(self, seed):
        parts.light(True)
        self.rng, self.seed, self.heaps, self.graves, self.near = np.random.default_rng(seed), seed, {}, [], None
        self.bones = things.Bones(None)
        self.step, self.low = 16.0, np.zeros(2)

    def z(self, p):
        return np.zeros(np.shape(np.asarray(p, float))[:-1])

    def near_house(self, p):
        return np.full(len(p), 99.0)

    def rim(self, p):
        return np.full(np.shape(np.asarray(p, float))[:-1], 50.0)


@dataclasses.dataclass
class Piece:
    name: str
    #: look: corners (n, 3), faces (m, 4), each point's tone, each face corner's place on its picture in cm (m, 4, 2)
    meshes: dict
    #: for an open grave, its own ground: corners, faces, and for each point how fresh the earth is and how deep in the hole it lies
    ground: tuple | None = None
    #: where a lamp belongs (the lit window): two points, from and to
    lamp: np.ndarray | None = None

    def triangles(self):
        return sum(2 * len(faces) for _, faces, _, _ in self.meshes.values()) + (2 * len(self.ground[1]) if self.ground else 0)

    def box(self):
        every = np.vstack([corners for corners, *_ in self.meshes.values()])
        return every.min(0), every.max(0)


def spun(points, spin, anchor=(0.0, 0.0)):
    c, s = np.cos(spin), np.sin(spin)
    q = np.asarray(points, np.float64) - (100 * anchor[0], 100 * anchor[1], 0)
    return np.c_[c * q[:, 0] - s * q[:, 1], s * q[:, 0] + c * q[:, 1], q[:, 2]].astype(np.float32)


def taken(name, bench, spin=0.0, anchor=(0.0, 0.0), **more):
    """What lies on the bench as one piece: moved so that `anchor` (metres) is its origin, then turned by `spin`."""
    meshes = {}
    for look, heap in bench.heaps.items():
        if heap.count:
            corners, faces, tone = heap.all()
            meshes[look] = (spun(corners, spin, anchor), faces.astype(np.int32), tone.astype(np.float32), heap.laid_out().astype(np.float32))
    return Piece(name, meshes, **more)


def flat(angle):
    return parts.turns(np.zeros(1), np.zeros(1), np.array([angle]))[0]


# the ground of an open grave --------------------------------------------------------------------------------------------------------------


def dug_ground(seed, tilt, fallen):
    """The strip of an open grave: the hole with one side fallen in, the rim of crumbled earth and the heap beside it: the sample's `fine_ground`.

    At its border it is level, so that it meets the land. Returns corners in cm, faces, fresh earth 0 to 1, depth in the hole 0 to 1.
    """
    start, long, wide, deep = HOLE
    xs, ys = np.arange(-STRIP[0] / 2, STRIP[0] / 2 + 1e-6, STRIP_STEP), np.arange(-STRIP[1] / 2, STRIP[1] / 2 + 1e-6, STRIP_STEP)
    x, y = (g.ravel() for g in np.meshgrid(xs, ys, indexing="ij"))
    # The city's way, seen from the stone, is -x turned by the grave's own few degrees.
    c, k = -np.cos(tilt), -np.sin(tilt)
    qx, qy = x - STONE[0], y - STONE[1]
    u, v = qx * c + qy * k - start, -qx * k + qy * c
    place = np.c_[100 * x + 977.0 * seed, 100 * y, np.zeros(len(x))]
    lumps, clods, crumbs = noise(place, 21, 11), noise(place, 8.5, 12), noise(place, 3.6, 13)
    torn = 0.045 * lumps + 0.03 * clods + 0.012 * crumbs
    sides = [long - u + torn, long + u + torn, wide + v + torn, wide - v + torn]
    bite = np.ones(len(x))
    for side, d in enumerate(sides):
        bite = np.minimum(bite, scene.smooth(d / 0.58 + 0.25 + 0.5 * torn) if side == (0, 2, 1)[fallen] else scene.smooth(d / 0.17 + 0.35))
    off = np.minimum.reduce(sides)
    lip = np.exp(-(((off + 0.07) / 0.075) ** 2)) * (off < 0.05)
    heap = np.exp(-((u / (0.88 * long)) ** 2) - ((v - wide - 0.52) / 0.33) ** 2) * min(deep / 110, 1.15)
    down = deep * bite * (1 + 0.10 * lumps) - bite * (1 - bite) * 4 * (5 * clods + 3 * crumbs) - bite * bite * (4.5 * lumps + 5.0 * clods + 2.0 * crumbs)
    z = -down + lip * (3.0 + 2.6 * clods + 1.2 * crumbs) + (1 - bite) * heap * (30 + 9 * lumps + 7 * clods + 4 * crumbs)
    fresh = np.clip(1.9 * heap + 1.5 * bite + lip + 0.55 * np.exp(-((u / long) ** 2) * 0.8 - (v / wide) ** 2 * 0.35) * (1 + clods), 0, 1)
    edge = scene.smooth(np.minimum(STRIP[0] / 2 - np.abs(x), STRIP[1] / 2 - np.abs(y)) / 0.24)
    n = len(ys)
    i = np.arange((len(xs) - 1) * n).reshape(len(xs) - 1, n)[:, :-1].ravel()
    return np.c_[100 * x, 100 * y, z * edge].astype(np.float32), np.stack((i, i + n, i + n + 1, i + 1), 1).astype(np.int32), (fresh * edge).astype(np.float32), scene.smooth((down - 25) / 105).astype(np.float32)


# the pieces ---------------------------------------------------------------------------------------------------------------------------


def house(form, k):
    wide, long, walls, roof, kind = FORMS[form]
    bench = Bench(100 + 7 * k + zlib.crc32(form.encode()) % 89)
    bench.house(k, (0.0, 0.0, 0.0, wide, long, walls, roof, kind))
    # THE ONE LIT WINDOW of a dungeon: the room's lamp and the window's, each from where to where (`Village.lit_room`).
    return taken(f"house_{form}_{k}", bench, lamp=bench.lit if k == scene.LIT else None)


def shed(k):
    bench = Bench(200 + k)
    bench.shed(SHEDS[k], (0.0, 0.0, 0.0))
    return taken(f"shed_{k + 1}", bench)


def cart(k):
    bench = Bench(210 + k)
    bench.carts(((0.0, 0.0, 0.0),), k)
    return taken(f"cart_{k + 1}", bench)


def well():
    bench = Bench(220)
    bench.well((0.0, 0.0))
    return taken("well", bench)


def chapel():
    bench, kept = Bench(230), scene.CHAPEL
    scene.CHAPEL = np.zeros(2)
    try:
        bench.chapel()
    finally:
        scene.CHAPEL = kept
    # ITS DOOR, which the sample turns to the city, comes to the piece's -x end.
    return taken("chapel", bench, np.pi - np.arctan2(bench.door[1][1], bench.door[1][0]))


#: A tree's trunk at its foot, before it narrows: half its thickness in cm
THICK = 20.0


#: A GROWN tree's trunk is so thick, its radius in cm, which is December's own: 70 to 77 cm through at a man's breast at the sizes
#: 0.84 to 0.92 it is set down at, and its boughs with it (36 and 39 gave 46 to 67: in the picture of the whole village they stood
#: as thin sticks beside December's)
GROWN_THICK = 42.0


def tree(k, far):
    bench = Bench(240 + k)
    if k < 4:
        # DEAD AND GREY, 34 cm thick at breast height (25 to 45 with the size it is set down at), roots at its foot.
        bench.light_tree((0.0, 0.0, 0.0), 1.0, (1.0, 0.8, 1.25, 1.0)[k], far, thick=THICK, roots=0 if far else 4)
    else:
        # GROWN, as December's (step B7): forked low, 8.4 to 11.8 m high at the sizes it is set down at, a dense bare crown, its boughs round one split further than the thin ones'.
        bench.light_tree((0.0, 0.0, 0.0), 1.0, (1.0, 0.85, 1.2, 1.1)[k - 4], far, thick=GROWN_THICK, roots=0 if far else 5, grown=True)
    return taken(f"tree_{'far_' if far else ''}{k + 1}", bench)


def coffin(kind, k):
    bench = Bench(250 + 10 * k + len(kind))
    turn = flat(0.0)
    bench.coffin((0.0, 0.0, 2.0), turn, {"shut": 0.0, "ajar": 26.0, "open": None, "bones": None}[kind])
    if kind == "bones":
        # WHO LAY IN IT has not got up: a skull at the wide end and long bones along it.
        rng, n = bench.rng, 4
        bench.bones.put(bench.heap("bone"), "femur", rng, np.c_[rng.uniform(-25, 55, n), rng.uniform(-9, 9, n), np.full(n, 9.0)], parts.turns(rng.uniform(0, 6, n), rng.normal(0, 0.1, n), rng.normal(0, 0.35, n)))
        things.skulls(bench, np.array([(-62.0, rng.uniform(-4, 4), 6.0)]), rng.uniform(0, 6))
    return taken(f"coffin_{kind}_{k + 1}", bench)


def lid(k):
    bench = Bench(270 + k)
    turn = parts.turns(np.array([bench.rng.normal(0, 0.05)]), np.array([0.05]), np.zeros(1))[0]
    if k == 0:
        things.loose_lid(bench, np.array((0.0, 0.0, 6.0)), turn)
    else:
        things.broken_lid(bench, np.array((0.0, 0.0, 8.0)), turn, ("hole", "whole", "split")[k - 1], np.ones(3))
    return taken(f"lid_{k + 1}", bench)


def bones(k):
    bench = Bench(280 + k)
    things.femur_stack(bench, 0.0, 0.0, 0.0, (200.0, 280.0)[k % 2], (92.0, 74.0)[k // 2])
    return taken(f"bones_{k + 1}", bench)


def loose_bones(k):
    """Thigh bones and a skull that lie where they were dropped: flat, nothing stops at them."""
    bench = Bench(290 + k)
    rng, n = bench.rng, (5, 3, 7, 2, 4, 6, 1, 3, 5)[k]
    places = np.c_[rng.normal(0, 38, n), rng.normal(0, 30, n), np.full(n, 3.5)]
    bench.bones.put(bench.heap("bone"), "femur", rng, places, parts.turns(rng.uniform(0, 6, n), rng.normal(0, 0.05, n), rng.uniform(0, 6.3, n)))
    if k % 3 != 1:
        things.skulls(bench, np.array([(rng.normal(0, 30), rng.normal(0, 30), 0.0)]), rng.uniform(0, 6))
    return taken(f"loose_bones_{k + 1}", bench)


def prints(k):
    """A trail of bare feet, 4 m of it, walking along the piece's own X: marks of two triangles each, 1.5 cm over the ground.

    Its look is "prints", and its places on the picture are those of `village_scene_things.print_picture` itself, 0 to 1.
    """
    rng = np.random.default_rng(430 + k)
    line = np.c_[np.linspace(-2.0, 2.0, 9), 0.12 * np.cumsum(rng.normal(0, 1, 9))]
    rows = [things.walk(line, rng, lame=(0.0, 0.8, 0.0)[k])]
    if k == 2:
        # TWO went here side by side.
        rows.append(things.walk(line + (0.3, 0.55), rng, aside=0.1))
    corners, places = things.mark_quads(np.vstack(rows))
    corners = np.c_[corners.reshape(-1, 2), np.full(4 * len(corners), 1.5)].astype(np.float32)
    return Piece(f"prints_{k + 1}", {"prints": (corners, np.arange(len(corners)).reshape(-1, 4).astype(np.int32), np.zeros(len(corners), np.float32), places.astype(np.float32))})


def small(name, make, seed):
    bench = Bench(seed)
    make(bench)
    return taken(name, bench)


def fence(k):
    bench = Bench(300 + k)
    bench.fence(np.array([(-2.1, 0.0), (2.2, 0.0)]))
    return taken(f"fence_{k + 1}", bench)


def fence_cloth():
    """Two posts and one rail with grave linen thrown over it: nothing stands behind the cloth, so it hangs free."""
    bench = Bench(310)
    wood, rng = bench.heap("wood"), bench.rng
    for u in (-160.0, 160.0):
        parts.beam(wood, rng, (u, 0, -25), (u + rng.normal(0, 6), rng.normal(0, 6), 112), 10, name="fence post")
    parts.beam(wood, rng, (-170, 0, 97), (172, 0, 95), 7, 5, name="fence rail")
    things.hung(bench, np.array((-140.0, 0, 100)), np.array((120.0, 0, 99)), 82, 70)
    return taken("fence_cloth", bench)


def grave(kind, k, opened):
    """A gravestone (kinds 0 to 2), a grave board with its small roof (3) or a post (4); `opened`: with its hole, its heap, what became of the lid."""
    bench = Bench(320 + 10 * kind + k + 50 * opened)
    rng = bench.rng
    bench.graves = [(0.0, 0.0, int(opened), kind, rng.uniform(0.85, 1.12), rng.normal(0, 0.09))]
    bench.stones()
    spin, ground = np.pi - scene.CITY, None
    if opened:
        tilt = np.radians(rng.uniform(-5, 5))
        things.at_the_graves(bench)
        spin, ground = spin + tilt, dug_ground(bench.seed, tilt, int(rng.integers(3)))
    piece = taken(f"grave_{'open' if opened else 'stone'}_{kind}_{k + 1}", bench, spin, ground=ground)
    if opened:
        # The strip's origin is its own middle; the stone stands at `STONE` in it.
        piece.meshes = {look: (corners + np.float32((100 * STONE[0], 100 * STONE[1], 0)), *rest) for look, (corners, *rest) in piece.meshes.items()}
    return piece


#: name: how it is made, and whether it is LARGE (a thing a view should hold within 9 m) or small
CATALOGUE = {}
for _form in FORMS:
    for _k in (0, 2):
        CATALOGUE[f"house_{_form}_{_k}"] = (functools.partial(house, _form, _k), "large")
CATALOGUE["house_chimney_1"] = (functools.partial(house, "chimney", scene.LIT), "large")
for _k in range(3):
    CATALOGUE[f"shed_{_k + 1}"] = (functools.partial(shed, _k), "large")
for _k in range(2):
    CATALOGUE[f"cart_{_k + 1}"] = (functools.partial(cart, _k), "large")
CATALOGUE["well"], CATALOGUE["chapel"] = (well, "large"), (chapel, "large")
for _k in range(4):
    CATALOGUE[f"tree_{_k + 1}"], CATALOGUE[f"tree_far_{_k + 1}"] = (functools.partial(tree, _k, False), "large"), (functools.partial(tree, _k, True), "large")
    CATALOGUE[f"tree_{_k + 5}"], CATALOGUE[f"tree_far_{_k + 5}"] = (functools.partial(tree, _k + 4, False), "large"), (functools.partial(tree, _k + 4, True), "large")
    CATALOGUE[f"bones_{_k + 1}"] = (functools.partial(bones, _k), "small")
    CATALOGUE[f"lid_{_k + 1}"] = (functools.partial(lid, _k), "small")
for _kind in ("shut", "ajar", "open", "bones"):
    for _k in range(2):
        CATALOGUE[f"coffin_{_kind}_{_k + 1}"] = (functools.partial(coffin, _kind, _k), "small")
for _k in range(3):
    CATALOGUE[f"fence_{_k + 1}"] = (functools.partial(fence, _k), "small")
CATALOGUE["fence_cloth"] = (fence_cloth, "small")
for _kind in range(5):
    for _k in range(2):
        CATALOGUE[f"grave_stone_{_kind}_{_k + 1}"] = (functools.partial(grave, _kind, _k, False), "small")
for _k in range(6):
    CATALOGUE[f"grave_open_{_k % 3}_{_k // 3 + 1}"] = (functools.partial(grave, _k % 3, _k // 3, True), "small")
for _name, _make, _seed in (
    ("table", lambda b: things.evening_table(b, 0.0, 0.0, 0.0), 400), ("crate", lambda b: things.cradle(b, 0.0, 0.0, 0.0), 401),
    ("bell", lambda b: things.bell(b, 0.0, 0.0, np.pi), 402), ("spade", lambda b: things.spade(b, np.array((0.0, 0.0, 20.0)), 0.6), 403),
    ("bucket", lambda b: things.bucket(b, 0.0, 0.0, 0.5), 404), ("makers", lambda b: things.coffin_makers(b, 0.0, 0.0, 0.0), 405),
    ("wall_1", lambda b: things.dry_wall(b, [(-2.0, 0.0), (2.0, 0.0)], 78, 0.25), 406), ("wall_2", lambda b: things.dry_wall(b, [(-2.0, 0.0), (2.0, 0.0)], 72, 0.6), 407),
    # THE CHURCHYARD'S WALL, 0.9 to 1.1 m high: two makes that stand, and one that has fallen in to its foot in places.
    ("wall_3", lambda b: things.dry_wall(b, [(-2.0, 0.0), (2.0, 0.0)], 104, 0.12), 408), ("wall_4", lambda b: things.dry_wall(b, [(-2.0, 0.0), (2.0, 0.0)], 98, 0.2), 409),
    ("wall_5", lambda b: things.dry_wall(b, [(-2.0, 0.0), (2.0, 0.0)], 102, 0.5), 412),
    ("washing", lambda b: things.washing_line(b, (-3.0, 0.0), (3.0, 0.0)), 410), ("skulls", lambda b: things.skulls(b, np.array([(0.0, 0, 0), (21.0, 9, 0), (-6.0, 24, 0)]), 4.4), 411),
):
    CATALOGUE[_name] = (functools.partial(small, _name, _make, _seed), "small")
for _k in range(3):
    for _make in range(3 * _k, 3 * _k + 3):
        # NINE MAKES of loose bones, so that none need lie twice in one view.
        CATALOGUE[f"loose_bones_{_make + 1}"] = (functools.partial(loose_bones, _make), "small")
    CATALOGUE[f"prints_{_k + 1}"] = (functools.partial(prints, _k), "small")
for _k, (_wide, _long) in enumerate(((150.0, 190.0), (110.0, 230.0))):
    CATALOGUE[f"cloth_{_k + 1}"] = (functools.partial(small, f"cloth_{_k + 1}", functools.partial(lambda b, w, l: things.dropped_cloth(b, 0.0, 0.0, w, l, 0.4), w=_wide, l=_long), 420 + _k), "small")


# little things that lie on the walked ground ------------------------------------------------------------------------------------------------
#
# Nothing of them is higher than 25 cm, so nobody walks through anything they would have to step over; they stop nobody.


def _beams(bench, rows, name="beam", look="wood"):
    """Squared timbers lying on the ground: for each, from, to (cm), width, height. `look`: "coffin" is new wood, pale."""
    for (ax, ay), (bx, by), wide, high in rows:
        parts.beam(bench.heap(look), bench.rng, (ax, ay, high / 2 + bench.rng.uniform(0, 1.5)), (bx, by, high / 2 + bench.rng.uniform(0, 1.5)), wide, high, name)


def rails(k):
    """Rails of a fence that fell, and the stump of its post."""
    def make(b):
        r = b.rng
        _beams(b, [((-150 + r.normal(0, 12), -30 + 28 * j + r.normal(0, 6)), (140 + r.normal(0, 14), -18 + 22 * j + r.normal(0, 14)), 9.0, 6.0) for j in range(3 + k)], "rail")
        _beams(b, [((-60, -70), (20 + 30 * k, -52), 8.0, 6.0), ((60, 40), (128, 74), 8.0, 5.0)], "rail")
        parts.beam(b.heap("wood"), r, (-162, -8, 0), (-160, -6, 22), 12.0, 12.0, "post")
    return make


def planks_down(k):
    """New planks thrown down, one over another."""
    def make(b):
        r = b.rng
        turn = (0.0, 0.5)[k]
        rows = []
        for _ in range(5 + 2 * k):
            a, long, mid = turn + r.normal(0, 0.35), r.uniform(70, 150), r.normal(0, 38, 2)
            way = long / 2 * np.array((np.cos(a), np.sin(a)))
            rows.append((tuple(mid - way), tuple(mid + way), r.uniform(13, 19), 2.6))
        _beams(b, rows, "wall board", "coffin")
    return make


def boards_split(b):
    """Short split boards and splinters, as of a coffin broken up."""
    r = b.rng
    rows = []
    for _ in range(9):
        a, long, mid = r.uniform(0, 3.14), r.uniform(18, 62), r.normal(0, 34, 2)
        way = long / 2 * np.array((np.cos(a), np.sin(a)))
        rows.append((tuple(mid - way), tuple(mid + way), r.uniform(5, 15), 2.2))
    _beams(b, rows, "wall board", "coffin")


def stakes(b):
    """Pointed stakes, pulled and dropped, and one that still stands a hand high."""
    r = b.rng
    _beams(b, [((-80 + r.normal(0, 10), -40 + 26 * j), (70 + r.normal(0, 14), -34 + 24 * j + r.normal(0, 12)), 5.5, 5.5) for j in range(4)], "stake")
    parts.beam(b.heap("wood"), r, (95, 10, 0), (98, 12, 20), 6.0, 6.0, "stake")


def field_stones(k):
    """Stones that came up with the frost: low, half in the earth."""
    def make(b):
        r = b.rng
        for _ in range(4 + 2 * k):
            size = r.uniform(9, 20)
            parts.rocks(b.heap("stone"), "field stone", r, (r.normal(0, 42), r.normal(0, 36), 0.25 * size), size, 2, 0.55, 5)
    return make


def roots(b):
    """Roots that lie bare where the earth was trodden off them."""
    r = b.rng
    for _ in range(4):
        a = r.uniform(0, 6.3)
        s = np.linspace(0, 1, 7)
        line = np.c_[np.cos(a) * 150 * s + r.normal(0, 7, 7).cumsum(), np.sin(a) * 150 * s + r.normal(0, 7, 7).cumsum(), 2.0 + 4.0 * np.sin(3.14 * s) * r.uniform(0.3, 1)]
        parts.tube(b.heap("bark"), "root", r, line + (r.normal(0, 20), r.normal(0, 20), 0), np.linspace(5.5, 1.2, 7) * r.uniform(0.6, 1), 8)


def rope_down(b):
    """A rope dropped in loose coils."""
    r = b.rng
    a = np.linspace(0, 15, 44)
    line = np.c_[(26 + 2.6 * a) * np.cos(a) + r.normal(0, 2, 44), (20 + 2.2 * a) * np.sin(a) + r.normal(0, 2, 44), 1.6 + 1.2 * (np.arange(44) % 7 == 0)]
    parts.tube(b.heap("rope"), "rope", r, line, np.full(44, 1.5), 8)


def straw(b):
    """Straw from a bed or a cart, trodden flat."""
    r = b.rng
    for _ in range(15):
        a, long, mid = r.normal(0.4, 0.5), r.uniform(30, 70), r.normal(0, 30, 2) * (1.6, 1.0)
        way = long / 2 * np.array((np.cos(a), np.sin(a)))
        parts.tube(b.heap("rope"), "rope", r, np.array([(*(mid - way), 1.0), (*mid, 1.6 + r.uniform(0, 1.5)), (*(mid + way), 1.0)]), np.full(3, 0.7), 8)


def wheel_down(b):
    """A cart's wheel, flat on the ground, a spoke or two gone."""
    parts.wheel(b.heap("wood"), b.heap("iron"), b.rng, np.array((0.0, 0.0, 5.0)), np.eye(3), 46.0)


def bucket_down(b):
    """A bucket's staves and its hoop, where it fell apart."""
    r = b.rng
    _beams(b, [((-30 + 9 * j + r.normal(0, 3), -16 + r.normal(0, 5)), (-26 + 9 * j + r.normal(0, 5), 18 + r.normal(0, 5)), 6.0, 1.6) for j in range(7)], "wall board")
    a = np.linspace(0, 6.283, 17)
    parts.tube(b.heap("iron"), "rope", r, np.c_[46 + 17 * np.cos(a), 6 + 15 * np.sin(a), np.full(17, 1.2)], np.full(17, 0.9), 8)


def house_burnt(b):
    """A house that burnt down: its footing of field stones, charred posts that still stand, and the timbers that fell in."""
    r = b.rng
    things.dry_wall(b, [(-4.6, -3.2), (4.6, -3.2), (4.6, 3.2), (-4.6, 3.2), (-4.6, -1.0)], 46, 0.7)
    for x, y in ((-460, -320), (460, -320), (460, 320), (-460, 320), (0, 320), (-150, -320)):
        high = r.uniform(120, 330)
        parts.beam(b.heap("dark"), r, (x, y, 0), (x + r.normal(0, 14), y + r.normal(0, 14), high), 17.0, 17.0, "post")
    for _ in range(9):
        a, long, mid = r.uniform(0, 3.14), r.uniform(180, 420), r.normal(0, 150, 2) * (1.0, 0.7)
        way = long / 2 * np.array((np.cos(a), np.sin(a)))
        parts.beam(b.heap("dark"), r, (*(mid - way), r.uniform(8, 20)), (*(mid + way), r.uniform(8, 70)), 15.0, 13.0, "beam")
    for _ in range(5):
        parts.rocks(b.heap("stone"), "field stone", r, (r.normal(0, 200), r.normal(0, 140), 6.0), r.uniform(14, 26), 2, 0.55, 5)


CATALOGUE["house_burnt"] = (functools.partial(small, "house_burnt", house_burnt, 470), "large")


def gallows(b):
    """An old gallows: one post, one arm with its brace, two frayed ropes, nobody on it. The arm lies across the screen."""
    r = b.rng
    wood = b.heap("wood")
    top = np.array((6.0, -4.0, 430.0))
    parts.beam(wood, r, (0, 0, 0), top, 24.0, 22.0, "post")
    parts.beam(wood, r, top - (0, 0, 26), top + (196, 5, -12), 17.0, 19.0, "beam")
    parts.beam(wood, r, (3, -2, 292), top + (104, 3, -24), 12.0, 12.0, "beam")
    for x, y in ((-30, 16), (26, -24), (-8, -30)):
        parts.beam(wood, r, (x, y, 0), (x * 0.12, y * 0.12, 58), 9.0, 9.0, "stake")
    for at, long in ((118, 132), (168, 58)):
        hung = top + (at, 3, -30)
        sway = r.normal(0, 5, 2)
        line = np.array([hung + (0, 0, 12), hung, hung - (*(0.3 * sway), 0.45 * long), hung - (*sway, long)])
        parts.tube(b.heap("rope"), "rope", r, line, np.array((2.2, 2.2, 2.0, 1.7)), 6)
        for _ in range(3):
            # ... frayed at its end.
            parts.tube(b.heap("rope"), "rope", r, np.array([line[-1], line[-1] - (*r.normal(0, 5, 2), r.uniform(9, 17))]), np.array((0.9, 0.3)), 4)


def cross(k):
    """A cross of wood as tall as a man, leaning; the third has lost an arm."""

    def make(b):
        r = b.rng
        lean = np.radians((9.0, -15.0, 20.0)[k])
        up = np.array((np.sin(lean), 0.12 * np.sin(lean), np.cos(lean)))
        across = np.array((np.cos(lean), 0.0, -np.sin(lean))) * (1.0, 1.0, 1.0)
        foot, at = np.zeros(3), 132.0 + 6 * k
        parts.beam(b.heap("wood"), r, foot - 12 * up, foot + (178.0 + 5 * k) * up, 11.0, 9.0, "post")
        left, right = (46.0, 44.0) if k < 2 else (45.0, 13.0)
        tilt = (0.0, 0.0, r.normal(0, 3))
        parts.beam(b.heap("wood"), r, foot + at * up - left * across + (0, -5, 0) - tilt, foot + at * up + right * across + (0, -5, 0) + tilt, 10.0, 7.0, "beam")

    return make


def candles(b):
    """Grave candles on a flat stone, burnt down to stubs; two of them burn. Nothing of it is higher than a hand."""
    r = b.rng
    parts.rocks(b.heap("stone"), "field stone", r, (0.0, 0.0, 1.0), 21.0, 1, 0.22, 5)
    for j, (x, y) in enumerate(((-9, 4), (5, 9), (11, -6), (-3, -10), (-16, -7))):
        high = r.uniform(7, 16)
        parts.tube(b.heap("ware"), "ware", r, np.array([(x, y, 3.0), (x + r.normal(0, 0.6), y + r.normal(0, 0.6), 3.0 + high)]), np.array((2.3, 2.0)), 6)
        if j < 2:
            parts.tube(b.heap("flame"), "flame", r, np.array([(x, y, 3.0 + high), (x, y, 6.2 + high)]), np.array((0.9, 0.2)), 5)


def bench(b):
    """A bench before a house: one plank on four splayed legs, knee high."""
    r = b.rng
    parts.beam(b.heap("wood"), r, (-82, 0, 44), (84, r.normal(0, 2), 45), 27.0, 4.5, "wall board")
    for u in (-62, 64):
        for s in (-1, 1):
            parts.beam(b.heap("wood"), r, (u + r.normal(0, 3), 17 * s, -3), (u, 9 * s, 42), 5.5, 5.5, "trestle leg")


def door(k):
    """A door off its hinges: five boards on two battens. Make 0 leans against the wall behind it (its own +Y); make 1 lies on the ground."""
    def make(b):
        r, wood = b.rng, b.heap("wood")
        for j in range(5):
            x = -38 + 19 * j
            if k:
                _beams(b, [((x, -93 + r.normal(0, 2)), (x + r.normal(0, 1.2), 93 + r.normal(0, 3)), 18.0, 2.6)], "wall board")
            else:
                parts.beam(wood, r, (x, -47, 0), (x + r.normal(0, 0.8), -4, 186 + r.normal(0, 2.5)), 18.0, 2.6, "wall board")
        for share in (0.2, 0.78):
            if k:
                parts.beam(wood, r, (-46, -93 + 186 * share, 4.2), (46, -93 + 186 * share + r.normal(0, 2), 4.2), 9.0, 2.4, "beam")
            else:
                parts.beam(wood, r, (-46, -49.5 + 43 * share, 186 * share), (46, -49.5 + 43 * share, 186 * share + r.normal(0, 2)), 9.0, 2.4, "beam")
    return make


def shavings(k):
    """What the plane took off: pale curls of wood, trodden into the ground round the trestles."""
    def make(b):
        r = b.rng
        for _ in range(46 + 10 * k):
            mid, size, turn = r.normal(0, 1, 2) * (62, 40), r.uniform(2.5, 6.0), r.uniform(0, 6.283)
            a = turn + np.linspace(0, r.uniform(2.0, 4.0), 3)
            parts.tube(b.heap("rope"), "rope", r, np.c_[mid[0] + size * np.cos(a) * 1.5, mid[1] + size * np.sin(a), 0.8 + 0.9 * size * (1 - np.cos(a - turn)) * 0.25], np.full(3, 0.7), 8)
    return make


def hedge(k):
    """A thorn hedge that died: a low broken body of dry wood, 4 m long and 40 cm high at the most, and thin stiff branches that arch out
    of it to all sides. No wire."""
    def make(b):
        r, heap = b.rng, b.heap("thorn")
        n, m = 27, 7
        s, t = np.meshgrid(np.linspace(-1, 1, n), np.linspace(-1, 1, m), indexing="ij")
        p = np.c_[s.ravel() * 205, t.ravel() * (36 + 4 * k), np.zeros(s.size)]
        along = np.c_[p[:, 0] + 310.0 * k, np.zeros(len(p)), np.zeros(len(p))]
        # ITS BODY is no wall: clumps of 60 to 90 cm with low saddles between them, each clump with its own width.
        clump = np.clip(0.62 + 0.75 * noise(along, 70.0, 41), 0.16, 1.15)
        lumps = 0.8 + 0.3 * noise(p + 31.0 * k, 17.0, 42)
        body = (28.0 + 3 * k) * clump * np.clip(1 - s.ravel() ** 8, 0, 1) ** 0.5 * np.clip(1 - t.ravel() ** 2, 0, 1) ** 0.6 * lumps
        p[:, 1] = p[:, 1] * (0.55 + 0.45 * clump) + 12 * noise(along, 90.0, 43 + k)
        i = np.arange((n - 1) * m).reshape(n - 1, m)[:, :-1].ravel()
        heap.add("hedge body", np.c_[p[:, :2], body - 1.5], np.stack((i, i + m, i + m + 1, i + 1), 1), 0.34)
        for number in range(92 + 6 * k):
            u, v = r.uniform(-198, 198), r.normal(0, 13)
            a, lean, long, thick = r.uniform(0, 2 * np.pi), r.uniform(0.45, 1.25), r.uniform(34, 78), r.uniform(1.5, 2.6)
            foot = np.array((u, v, r.uniform(3, 14)))
            way = np.array((np.cos(a) * np.sin(lean), np.sin(a) * np.sin(lean), np.cos(lean)))
            bend = r.normal(0, 0.3, 3)
            line = np.array([foot, foot + way * long * 0.55, foot + (way + bend) * long])
            # NOTHING OF IT stands higher than 46 cm, and nothing dips into the ground.
            line[:, 2] = np.clip(line[:, 2], 3.0, 40.0 + 6 * r.random())
            parts.tube(heap, "branch", r, line, thick * np.array((1.0, 0.7, 0.25)), 6)
            if number % 3 == 0:
                twig = r.normal(0, 1, 3)
                end = line[1] + twig / np.linalg.norm(twig) * r.uniform(14, 28)
                end[2] = np.clip(end[2], 3.0, 46.0)
                parts.tube(heap, "branch", r, np.array([line[1], end]), thick * np.array((0.55, 0.2)), 6)
    return make


# bones that are not a straight wall ------------------------------------------------------------------------------------------------------


def _mound(heap, name, wide, deep, high, tone, shift, n=13, m=11):
    """A low round mound as a body under what lies on it; answers its height in cm at places (cm)."""
    def top(p):
        p = np.atleast_2d(np.asarray(p, float))
        far = np.hypot(p[:, 0] / wide, p[:, 1] / deep)
        lumps = 0.85 + 0.2 * noise(np.c_[p + shift, np.zeros(len(p))], 34.0, 51)
        return high * np.clip(1 - far**2, 0, 1) ** 0.7 * lumps

    s, t = np.meshgrid(np.linspace(-1, 1, n), np.linspace(-1, 1, m), indexing="ij")
    p = np.c_[s.ravel() * wide, t.ravel() * deep]
    i = np.arange((n - 1) * m).reshape(n - 1, m)[:, :-1].ravel()
    faces = np.stack((i, i + m, i + m + 1, i + 1), 1)
    faces = faces[(np.hypot(s.ravel(), t.ravel())[faces] < 1.12).any(1)]
    heap.add(name, np.c_[p, top(p) - 1.0], faces, tone)
    return top


def bone_heap(b):
    """Bones thrown on a heap as they came out of the graves, every way, before anyone had the time to stack them; skulls where they
    rolled to."""
    r, heap = b.rng, b.heap("bone")
    top = _mound(heap, "bones under", 108.0, 86.0, 46.0, 0.08, r.uniform(0, 500))
    n = 46
    far, a = np.sqrt(r.random(n)) * 0.96, r.uniform(0, 2 * np.pi, n)
    p = np.c_[108 * far * np.cos(a), 86 * far * np.sin(a)]
    b.bones.put(heap, "femur", r, np.c_[p, top(p) + 3.0], parts.turns(r.uniform(0, 6, n), r.normal(0, 0.28, n), r.uniform(0, 6.3, n)))
    q = np.array(((-18.0, 6.0), (30.0, -22.0), (64.0, 40.0), (-88.0, -52.0), (112.0, -30.0), (-40.0, -94.0)))
    things.skulls(b, np.c_[q, top(q) + 1.0], r.uniform(3.5, 5.5))


def bone_stack_fallen(b):
    """A stack whose stake gave way: its left end still stands three bones high, the rest has slid out to the right and to the front."""
    r, heap, wood = b.rng, b.heap("bone"), b.heap("wood")
    for v in (-22, 22):
        parts.beam(wood, r, (-104, v, 4), (104, v, 4), 8, name="sleeper")
    parts.beam(wood, r, (-112, -24, -30), (-118, -26, 84), 9, name="stake")
    parts.beam(wood, r, (-112, 24, -30), (-116, 27, 96), 9, name="stake")
    parts.beam(wood, r, (104, -30, 5), (190, -96, 5), 9, name="stake")
    places, angles, tips = [], [], []
    for row in range(5):
        # THE END THAT STANDS steps down to the right, a bone shorter with every row.
        u = np.arange(-98 + 6.2 * (row % 2), -8 - 19 * row, 12.6)
        places.append(np.c_[u + r.normal(0, 0.7, len(u)), r.normal(0, 1.6, len(u)), np.full(len(u), 14 + 10.4 * row)])
        angles.append(np.where(r.random(len(u)) < 0.5, 0, np.pi) + np.pi / 2 + r.normal(0, 0.05 + 0.03 * row, len(u)))
        tips.append(r.normal(0, 0.02 + 0.02 * row, len(u)))
    n = 40
    # WHAT SLID OUT lies thick at the stack's foot and thins out over 1.7 m, still nearly the way it was laid.
    far = r.random(n) ** 1.6
    slid = np.c_[-20 + 190 * far + r.normal(0, 14, n), r.normal(-12, 26, n) - 62 * far * r.random(n), 5.0 + 22 * np.clip(1 - 2.6 * far, 0, 1) * r.random(n)]
    places.append(slid)
    angles.append(np.pi / 2 + r.normal(0, 0.25 + 0.9 * far, n))
    tips.append(r.normal(0, 0.10, n) * (slid[:, 2] > 8))
    p, a, tip = np.vstack(places), np.concatenate(angles), np.concatenate(tips)
    b.bones.put(heap, "stacked", r, p, parts.turns(r.uniform(0, 6, len(p)), tip, a))
    things.skulls(b, np.array(((-70.0, -6, 66), (52.0, -58, 0), (118.0, 14, 0), (150.0, -78, 0))), r.uniform(3.6, 5.4))


def bone_stack_covered(b):
    """A stack that somebody covered with grave linen, two stones on it against the wind: the cloth hangs low behind and short in
    front, where the round ends of four rows look out under its hem."""
    r, heap, wood = b.rng, b.heap("bone"), b.heap("wood")
    wide, deep, high = 104.0, 26.0, 60.0
    for u in (-wide - 8, wide + 8):
        parts.beam(wood, r, (u, 0, -30), (u * 1.03, r.normal(0, 3), high + 30), 9, name="stake")
    for v in (-18, 18):
        parts.beam(wood, r, (-wide, v, 3), (wide, v, 3), 8, name="sleeper")
    rows = 4
    for row in range(rows):
        u = np.arange(-wide + 8 + 6.2 * (row % 2), wide - 4, 12.6)
        p = np.c_[u + r.normal(0, 0.7, len(u)), r.normal(-4, 1.4, len(u)), np.full(len(u), 12 + 10.4 * row)]
        b.bones.put(heap, "stub", r, p, parts.turns(r.uniform(0, 6, len(u)), r.normal(0, 0.02, len(u)), np.where(r.random(len(u)) < 0.5, 0, np.pi) + np.pi / 2 + r.normal(0, 0.035, len(u))))
    # THE CLOTH: flat it is 2.9 by 1.9 m; over the stack it lies on the bones, beyond the stack's edge it hangs.
    n, m = 27, 19
    s, t = np.meshgrid(np.linspace(-wide - 42, wide + 36, n), np.linspace(-deep - 20, deep + 82, m), indexing="ij")
    flat_ = np.c_[s.ravel(), t.ravel(), np.zeros(s.size)]
    shift = r.uniform(0, 900)
    inner = np.c_[np.clip(flat_[:, 0], -wide, wide), np.clip(flat_[:, 1], -deep, deep)]
    out = flat_[:, :2] - inner
    hangs = np.linalg.norm(out, axis=1)
    away = out / np.maximum(hangs, 1e-6)[:, None]
    folds = noise(flat_ * (1, 0.4, 1) + shift, 22.0, 61)
    place = inner + away * (np.minimum(hangs, 5.0) + 0.34 * np.maximum(hangs - 5.0, 0) * (1 + 1.1 * folds))[:, None]
    z = high + 6.0 + 2.2 * np.sin(flat_[:, 0] / 2.0) * (hangs < 1) + 4.0 * noise(flat_ + shift, 30.0, 62) - np.maximum(hangs - 5.0, 0) * 0.92
    z = np.maximum(z, 2.0 + 2.5 * np.abs(folds))
    i = np.arange((n - 1) * m).reshape(n - 1, m)[:, :-1].ravel()
    b.heap("linen").add("cloth over bones", np.c_[place, z], np.stack((i, i + m, i + m + 1, i + 1), 1), 0.7 + 0.3 * r.random())
    for u, v, size in ((-52.0, 6.0, 13.0), (58.0, -4.0, 16.0)):
        parts.rocks(b.heap("stone"), "field stone", r, (u, v, high + 9.0), size, 2, 0.55, 5)
    things.skulls(b, np.array(((86.0, -62.0, 0.0), (-30.0, -70.0, 0.0))), r.uniform(3.6, 5.4))


def bone_stack_skulls(b):
    """A low stack with a row of skulls begun on it, all looking the same way; the row was never finished, and the skulls that were
    to follow still wait on the ground before it."""
    r, heap, wood = b.rng, b.heap("bone"), b.heap("wood")
    wide = 100.0
    for u in (-wide - 8, wide + 8):
        parts.beam(wood, r, (u, 0, -30), (u * 1.03, r.normal(0, 3), 70), 9, name="stake")
    for v in (-18, 18):
        parts.beam(wood, r, (-wide, v, 3), (wide, v, 3), 8, name="sleeper")
    for row in range(3):
        u = np.arange(-wide + 8 + 6.2 * (row % 2), wide - 4, 12.6)
        p = np.c_[u + r.normal(0, 0.7, len(u)), r.normal(0, 1.4, len(u)), np.full(len(u), 12 + 10.4 * row)]
        b.bones.put(heap, "stacked" if row == 2 else "stub", r, p, parts.turns(r.uniform(0, 6, len(u)), r.normal(0, 0.02, len(u)), np.where(r.random(len(u)) < 0.5, 0, np.pi) + np.pi / 2 + r.normal(0, 0.035, len(u))))
    top = 12 + 10.4 * 2 + 9.0
    row_ = [(-88.0 + 17.5 * j + r.normal(0, 0.8), -9.0 + r.normal(0, 1.0), top) for j in range(7)] + [(-79.0, -6.0, top + 19.0), (-61.0, -7.0, top + 19.0)]
    things.skulls(b, np.array(row_), -np.pi / 2)
    wait = [(44.0, -74.0, 0.0), (63.0, -62.0, 0.0), (58.0, -88.0, 0.0), (84.0, -70.0, 0.0), (10.0, -80.0, 0.0)]
    things.skulls(b, np.array(wait), r.uniform(3.8, 5.2))
    n = 5
    b.bones.put(heap, "femur", r, np.c_[r.uniform(-90, -20, n), r.uniform(-95, -55, n), np.full(n, 3.5)], parts.turns(r.uniform(0, 6, n), r.normal(0, 0.05, n), r.uniform(0, 6.3, n)))


# the coffin maker's own ---------------------------------------------------------------------------------------------------------------------


def trestles(b):
    """Two trestles, 1.24 m apart, their tops 68 cm over the ground: what stands on them is set down that high."""
    r, wood = b.rng, b.heap("wood")
    for w in (-62, 62):
        for s in (-1, 1):
            for t in (-1, 1):
                parts.beam(wood, r, (w + 10 * t, 30 * s, -4), (w, 25 * s, 60), 6, name="trestle leg")
        parts.beam(wood, r, (w, -40, 63), (w, 40, 63), 9, name="trestle")


def plank_stack(k):
    """New planks stacked on laths to dry, six rows or three; the top row of the low one is half taken."""
    def make(b):
        r = b.rng
        for row in range((6, 3)[k]):
            for j in range(5 - (row > 3) - 2 * (k == 1 and row == 2)):
                v = -46 + 23 * j + r.normal(0, 1.2)
                parts.blocks(b.heap("coffin"), "stacked plank", r, (r.normal(0, 7), v, 9 + 6.2 * row), (r.uniform(112, 128), 10.5, 1.5), flat(r.normal(0, 0.015))[None], 0.6, 0.5, 4)
            for u in (-80, 70):
                parts.blocks(b.heap("wood"), "lath", r, (u, 0, 5.6 + 6.2 * row), (2.2, 57, 1.5), None, 0.4, 0.3, 4)
    return make


def coffin_small(k):
    """A child's coffin, shut."""
    bench = Bench(495 + k)
    bench.coffin((0.0, 0.0, 2.0), flat(0.0), 0.0, np.array(((0.60, 0.70, 0.72), (0.52, 0.64, 0.66))[k]))
    return taken(f"coffin_small_{k + 1}", bench)


CATALOGUE["gallows"] = (functools.partial(small, "gallows", gallows, 471), "large")
CATALOGUE["candles"] = (functools.partial(small, "candles", candles, 472), "small")
CATALOGUE["bench"] = (functools.partial(small, "bench", bench, 480), "small")
for _k in range(2):
    CATALOGUE[f"hedge_{_k + 1}"] = (functools.partial(small, f"hedge_{_k + 1}", hedge(_k), 408 + _k), "small")
    CATALOGUE[f"plank_stack_{_k + 1}"] = (functools.partial(small, f"plank_stack_{_k + 1}", plank_stack(_k), 493 + _k), "small")
    CATALOGUE[f"coffin_small_{_k + 1}"] = (functools.partial(coffin_small, _k), "small")
for _name, _make, _seed in (("bones_heap", bone_heap, 488), ("bones_fallen", bone_stack_fallen, 489), ("bones_covered", bone_stack_covered, 490), ("bones_skulls", bone_stack_skulls, 491),
                            ("trestles", trestles, 492)):
    CATALOGUE[_name] = (functools.partial(small, _name, _make, _seed), "small")
for _k in range(2):
    CATALOGUE[f"door_{_k + 1}"] = (functools.partial(small, f"door_{_k + 1}", door(_k), 481 + _k), "small")
    CATALOGUE[f"shavings_{_k + 1}"] = (functools.partial(small, f"shavings_{_k + 1}", shavings(_k), 483 + _k), "small")
for _k in range(3):
    CATALOGUE[f"cross_{_k + 1}"] = (functools.partial(small, f"cross_{_k + 1}", cross(_k), 473 + _k), "small")
for _name, _make, _seed in (
    ("rails_1", rails(0), 450), ("rails_2", rails(1), 451), ("planks_1", planks_down(0), 452), ("planks_2", planks_down(1), 453), ("boards_1", boards_split, 454),
    ("stakes_1", stakes, 455), ("stones_1", field_stones(0), 456), ("stones_2", field_stones(1), 457), ("roots_1", roots, 458),
    ("spade_down", lambda b: things.spade(b, np.array((0.0, 0.0, 5.0)), 0.6, 1.5), 459), ("wheel_down", wheel_down, 460), ("rope_1", rope_down, 461), ("straw_1", straw, 462),
    ("bucket_down", bucket_down, 463),
):
    CATALOGUE[_name] = (functools.partial(small, _name, _make, _seed), "small")


@functools.cache
def piece(name) -> Piece:
    made = CATALOGUE[name][0]()
    made.name = name
    return made


def main():
    total = 0
    for name, (_, kind) in CATALOGUE.items():
        made = piece(name)
        low, high = made.box()
        total += made.triangles()
        print(f"{name:<22} {kind:<6} {made.triangles():>7,} triangles   {' x '.join(f'{v / 100:5.1f}' for v in high - low)} m   looks: {' '.join(sorted(made.meshes))}")
    print(f"{len(CATALOGUE)} pieces, {total:,} triangles together")


if __name__ == "__main__":
    main()
