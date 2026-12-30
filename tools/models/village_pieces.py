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
#: An open grave's own ground: a strip of 4 x 2 m, half a cell, in points of 8 cm. The stone stands at `STONE` in it, in metres.
STRIP, STRIP_STEP, STONE = (4.0, 2.0), 0.08, (1.4, -0.36)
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


def tree(k, far):
    bench = Bench(240 + k)
    bench.light_tree((0.0, 0.0, 0.0), 1.0, (1.0, 0.8, 1.25, 1.0)[k], far)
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
    ("hedge_1", lambda b: things.thorns(b, [(-2.0, 0.0), (2.0, 0.0)]), 408), ("hedge_2", lambda b: things.thorns(b, [(-2.0, 0.0), (2.0, 0.0)], 115.0), 409),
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
