"""One trial: paved street with a torn edge, made by `void_ground.py` as the game is to make it, seen by the game's camera in the approved pictures' light.

    python void_ground_trial.py numbers <folder> [cm a point] [street or square]                the ground's look and the edge, no Blender
    blender --background --factory-startup --python void_ground_trial.py -- <folder> <name> [wide=2560] [samples=96] [square=1]

What is the game's here: the ground's look point for point, its mesh, the torn side's mesh and picture, the small things as few light models set
down many times. What is not: the light, the haze and the depth are those of the approved pictures (`void_town.py`), and the small stones wear its stone.
"""

from __future__ import annotations

import json
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_ground as ground  # noqa: E402

CELLS = np.array([[0, 0, 1, 1, 0, 0, 0, 0, 0], [0, 0, 1, 1, 1, 0, 0, 0, 0], [0, 1, 1, 1, 1, 1, 0, 1, 1], [1, 1, 1, 1, 1, 1, 1, 1, 1],
                  [0, 1, 1, 1, 1, 1, 1, 1, 1], [0, 0, 0, 0, 1, 1, 1, 1, 1], [0, 0, 0, 0, 0, 1, 1, 1, 1], [0, 0, 0, 0, 0, 1, 1, 1, 0]])
SEED, RING, WIDE = 4, np.array((2750.0, 2050.0)), 980.0
#: Two places on one floor, beside picture 1 and beside picture 2.
PLACES = {"street": np.array((1430.0, 700.0)), "square": np.array((2540.0, 1750.0))}


def layings(edge):
    """A street with kerbs, a square in rings with three pale ones, and a corner of slabs."""
    turn, middle, aside = 18.0, np.array((1330.0, 700.0)), 215.0
    c, s = np.cos(np.radians(turn)), np.sin(np.radians(turn))
    low, high = np.array((2880.0, 900.0)), np.array((3600.0, 1540.0))

    def from_ring(x, y):
        return np.hypot(x - RING[0], y - RING[1])

    def slabs(x, y):
        return np.minimum(np.minimum(x - low[0], high[0] - x), np.minimum(y - low[1], high[1] - y))

    def across(x, y):
        return c * (x - middle[0]) + s * (y - middle[1])

    def street(x, y):
        return np.minimum(np.minimum(from_ring(x, y) - WIDE, -slabs(x, y)), np.abs(np.abs(across(x, y)) - aside) - ground.KERB / 2 + 2)

    # A PALE RING LIES BETWEEN TWO ROWS: its radius is moved to the nearest side of a row.
    sides, pale = np.r_[edge[:43], edge[1:43] + ground.TILE], []
    for k, r in enumerate((215.0, 470.0, 730.0)):
        pale.append(sides[np.argmin(np.abs(sides - (r - k * ground.KERB)))] + k * ground.KERB)
    out = [ground.Laying("rows", middle, turn, street), ground.Laying("slabs", low, 0.0, slabs, number=2),
           ground.Laying("ring", RING, 0.0, lambda x, y: np.minimum(np.minimum(WIDE - from_ring(x, y), from_ring(x, y) - pale[0] + ground.KERB / 2), -slabs(x, y)), pale, 3)]
    for side in (-1, 1):
        at = middle + (side * aside - side * ground.KERB / 2) * np.array((c, s))

        def kerb(x, y, side=side):
            return np.where(np.abs(across(x, y) - side * aside) < ground.KERB / 2, np.minimum(60, np.minimum(from_ring(x, y) - WIDE, -slabs(x, y))), -60)

        out.append(ground.Laying("kerbs", at, turn - 90 * side, kerb, number=5 + side))
    return out


def floor(edge):
    return ground.Floor(CELLS, SEED, layings(edge))


def box(place):
    """What of the floor gets its look: more than the camera sees."""
    return np.array((PLACES[place] - (1330, 520), PLACES[place] + (1330, 1020)))


def _strip(args):
    k, ys, xs, folder, place = args
    made = np.load(folder / "tiles.npz")
    sett, soil, side = ({n[2:]: made[n] for n in made.files if n.startswith(a)} for a in ("s_", "e_", "r_"))
    f, focus = floor(sett["edge"]), PLACES[place]
    x, y = np.meshgrid(xs, ys)
    # ONLY WHAT THE CAMERA CAN SEE of the ground.
    down = y - (focus[1] - 400)
    seen = (f.at(f.line, x, y) > -12) & (np.abs(x - focus[0]) < 910 + 0.55 * (y - focus[1])) & (down > -60)
    colour, normal = np.zeros((*x.shape, 3), np.float32), np.zeros((*x.shape, 3), np.float32)
    normal[..., 2] = 1
    if seen.any():
        colour[seen], normal[seen], _ = ground.shade(f, sett, soil, x[seen], y[seen], side=side)
    return k, colour, normal


def png(path, a):
    from PIL import Image

    Image.fromarray((np.clip(a[::-1], 0, 1) * 255 + 0.5).astype(np.uint8)).save(path)


def screen(c):
    return np.where(c <= 0.0031308, 12.92 * c, 1.055 * np.clip(c, 0, 1) ** (1 / 2.4) - 0.055)


def numbers(folder, step=0.5, place="street"):
    from multiprocessing import Pool

    folder.mkdir(parents=True, exist_ok=True)
    sett, soil, side = ground.setts(), ground.earth(), ground.rock()
    np.savez(folder / "tiles.npz", **{"s_" + k: v for k, v in sett.items()}, **{"e_" + k: v for k, v in soil.items()}, **{"r_" + k: v for k, v in side.items()})
    room = box(place)
    xs, ys = (np.arange(room[0][k] + step / 2, room[1][k], step) for k in (0, 1))
    with Pool(4) as pool:
        parts = sorted(pool.imap_unordered(_strip, [(k, y, xs, folder, place) for k, y in enumerate(np.array_split(ys, 24))]), key=lambda a: a[0])
    png(folder / "look_colour.png", screen(np.vstack([p[1] for p in parts])))
    png(folder / "look_normal.png", np.vstack([p[2] for p in parts]) / 2 + 0.5)
    n = np.stack((-side["gx"], side["gy"], np.ones_like(side["gx"])), -1)
    # THE ROCK'S PICTURE HANGS DOWN: its first row is its top.
    png(folder / "rock_colour.png", screen(side["colour"])[::-1])
    png(folder / "rock_normal.png", (n / np.linalg.norm(n, axis=-1, keepdims=True) / 2 + 0.5)[::-1])
    f = floor(sett["edge"])
    corners, faces, loops = ground.outline(f)
    c, q, uv = ground.curtain(f, corners, loops)
    np.savez(folder / "mesh.npz", corners=corners, faces=np.concatenate([np.r_[len(a), a] for a in faces]), c=c, q=q, uv=uv, loops=np.concatenate([np.r_[len(a), a] for a in loops]))
    told = {"cells": int(CELLS.sum()), "ground triangles": int(sum(len(a) - 2 for a in faces)), "side triangles": 2 * len(q), "rim m": round(sum(np.linalg.norm(np.diff(corners[a][:, :2], axis=0), axis=1).sum() for a in loops) / 100, 1)}
    (folder / "numbers.json").write_text(json.dumps(told))
    print(told)


def scene(folder, name, wide=2560, samples=96, square=0):
    import blender_kit as kit
    import void_town as town
    import void_town_looks as looks
    import void_town_parts as parts

    bpy = kit.bpy
    kit.fresh_scene()
    kit.use_graphics_card(samples)
    bpy.context.scene.render.threads_mode, bpy.context.scene.render.threads = "FIXED", 4
    f, made = floor(np.load(folder / "tiles.npz")["s_edge"]), np.load(folder / "mesh.npz")
    focus = PLACES["square" if square else "street"]
    BOX = box("square" if square else "street")
    rng = np.random.default_rng(12)

    def image(n, file, colour):
        node = n.tree.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(folder / file))
        if not colour:
            node.image.colorspace_settings.name = "Non-Color"
        return node.outputs[0]

    def look(label, colour, normal, rough):
        n = kit.Nodes(label)
        bend = n.tree.nodes.new("ShaderNodeNormalMap")
        bend.uv_map = "place"
        n.put(bend.inputs["Color"], image(n, normal, False))
        n.set(Base_Color=image(n, colour, True), Roughness=rough, Normal=bend.outputs[0], Specular_IOR_Level=0.35)
        return looks.mist(n.material)

    def mesh(label, corners, faces, uv, material, sharp):
        m = bpy.data.meshes.new(label)
        m.from_pydata(corners.tolist(), [], faces)
        layer, which = m.uv_layers.new(name="place"), np.empty(len(m.loops), int)
        m.loops.foreach_get("vertex_index", which)
        layer.data.foreach_set("uv", np.asarray(uv, np.float32)[which].ravel())
        m.polygons.foreach_set("use_smooth", np.ones(len(m.polygons), bool))
        m.set_sharp_from_angle(angle=np.radians(sharp))
        m.materials.append(material)
        bpy.context.scene.collection.objects.link(bpy.data.objects.new(label, m))

    def lists(flat):
        out, k = [], 0
        while k < len(flat):
            out.append(flat[k + 1 : k + 1 + flat[k]].tolist())
            k += 1 + flat[k]
        return out

    corners = made["corners"]
    mesh("ground", corners, lists(made["faces"]), (corners[:, :2] - BOX[0]) / (BOX[1] - BOX[0]), look("ground", "look_colour.png", "look_normal.png", 0.88), 40)
    uv = made["uv"] / (512, -512)
    # THE PICTURE'S SEAM: the last face of a loop runs back to its first corner, which a game's mesh has twice. It lies out of sight here.
    mesh("side", made["c"], made["q"][:, ::-1].tolist(), uv, look("side", "rock_colour.png", "rock_normal.png", 0.95), 50)

    # SMALL THINGS: few light models, each set down many times -------------------------------------------------------------
    all_looks = looks.all_looks()
    count = {}

    def forms(label, many, make, material, sharp=48):
        out = []
        for k in range(many):
            heap = parts.Heap()
            make(heap, np.random.default_rng(100 + k))
            c, q, tone = heap.all()
            thing = town.fast_mesh(f"{label}_{k}", c, q, material, sharp, tone=tone, void=np.zeros(len(c)))
            thing.hide_render = True
            out.append(thing.data)
        return out

    def set_down(label, models, at, size, lean=0.1, way=None, out=None):
        for k, (p, s) in enumerate(zip(at, np.broadcast_to(size, len(at)), strict=True)):
            thing = bpy.data.objects.new(label, models[rng.integers(len(models))])
            thing.location, thing.scale = p, (s, s, s)
            thing.rotation_euler = (*rng.normal(0, lean, 2), rng.uniform(0, 6.28))
            if way is not None:
                # TIPPED OUTWARD about the line's own way, by up to 20 degrees.
                by = rng.uniform(0, 0.35)
                thing.rotation_euler = (*(by * np.array((-out[k][1], out[k][0])) + rng.normal(0, lean, 2)), way[k] + rng.normal(0, 0.12) + rng.choice((0, np.pi)))
            bpy.context.scene.collection.objects.link(thing)
        each = np.mean([sum(len(x.vertices) - 2 for x in m.polygons) for m in models])
        count[label] = [len(at), int(each * len(at))]

    def grass(heap, r):
        """32 blades of two bent pieces: 128 triangles, where the pictures' tufts of the same size have 648."""
        n = 32
        foot, way = np.c_[r.normal(0, 10, (n, 2)), np.zeros(n)], r.uniform(0, 6.28, n)
        long, lean = r.uniform(9, 27, n), r.uniform(0.3, 1.25, n)
        out = np.stack((np.cos(way), np.sin(way), 0 * way), 1)
        aside = np.stack((-out[:, 1], out[:, 0], 0 * way), 1) * r.uniform(0.6, 1.15, (n, 1))
        rows = []
        for t, wide in ((0.0, 1.0), (0.55, 0.75), (1.0, 0.08)):
            middle = foot + out * (long * lean * t**1.7)[:, None] + np.array((0, 0, 1)) * (long * t * (1 - 0.42 * lean * t))[:, None]
            rows += [middle - aside * wide, middle + aside * wide]
        heap.add("blade", np.stack(rows, 1), np.array(((0, 1, 3, 2), (2, 3, 5, 4))), 0.15 + 0.7 * r.random(n))

    tufts = forms("tuft", 5, grass, all_looks["grass"], 0)
    stones = forms("stone", 6, lambda h, r: parts.rocks(h, "s", r, np.zeros((1, 3)), np.ones(1) * 10, 2, 0.7, 9), all_looks["rubble"], 30)
    sett = forms("sett", 6, lambda h, r: parts.paving(h, "s", r, np.array(((-8 * r.uniform(0.8, 1.3), 8.0, -6.2, 6.2),)), lambda q: q, lambda q: np.ones(len(q), bool), deep=9, around=12, square=4.5),
                 all_looks["sett"])

    p = rng.uniform(BOX[0], BOX[1], (60000, 2))
    line, gone, past, z = (f.at(a, p[:, 0], p[:, 1]) for a in (f.line, f.gone, f.past, f.height))
    flat = np.c_[p, np.zeros(len(p))]
    clump = ground.noise(flat, 180, 51) + 0.5 * ground.noise(flat, 60, 52)
    luck = rng.random(len(p))
    bare = ground.fit(gone, 0.30, 0.62)
    want = (line > 7) & (luck < 0.14 * np.clip(1.5 * clump + 0.75 * bare - 0.42, 0, 1))
    set_down("tuft", tufts, np.c_[p, z - 5][want], rng.uniform(0.75, 1.25, want.sum()), 0.05)
    want = (line > 4) & (luck > 1 - 0.022 * (0.25 + 1.5 * bare + 0.6 * ground.fit(past, -60, 30)))
    size = np.clip(2.6 * (rng.random(want.sum()) + 0.01) ** (-1 / 2.2), 2.6, 15) / 10
    set_down("stone", stones, np.c_[p[want], z[want] - 2.5 * (bare[want] > 0) + 2.5 * size], size, 0.3)
    want = (line > 4) & (past > -90) & (luck > 0.982) & (gone > 0.05)
    set_down("loose sett", sett, np.c_[p, z + 0.5][want], rng.uniform(0.8, 1.15, want.sum()), 0.28)
    # THE RIM IS TOOTHED BY SINGLE STONES: real ones, laid as their row lies, each half over the line, tipped outward.
    rim = []
    for loop in lists(made["loops"]):
        c = corners[loop]
        far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(c[:, :2], axis=0), axis=1))]
        at = np.cumsum(rng.choice((15.0, 19.0, 26.0, 70.0), int(far[-1] / 15), p=(0.34, 0.30, 0.16, 0.20)))
        at = at[at < far[-1]]
        rim.append(np.stack([np.interp(at, far, c[:, k]) for k in range(3)], 1))
    rim = np.vstack(rim)
    x, y = rim[:, 0], rim[:, 1]
    out = np.stack([f.at(f.line, x - 9 * a, y - 9 * b) - f.at(f.line, x + 9 * a, y + 9 * b) for a, b in ((1, 0), (0, 1))], 1)
    out /= np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-6)
    rim[:, :2] += out * rng.uniform(-7, 4, (len(rim), 1))
    want = (f.at(f.past - f.reach, rim[:, 0], rim[:, 1]) < 6) & (f.at(f.gone, x, y) < 0.7)
    way = np.full(len(rim), np.radians(18.0))
    from_ring = rim[:, :2] - RING
    way = np.where(np.hypot(*from_ring.T) < WIDE, np.arctan2(from_ring[:, 1], from_ring[:, 0]) + np.pi / 2, way)
    set_down("rim sett", sett, (rim + (0, 0, 0.3))[want], rng.uniform(0.85, 1.35, want.sum()), 0.09, way[want], out[want])
    # WHAT HAS COME OFF HANGS BESIDE THE EDGE, the farther the less.
    want = (line < -12) & (line > -520) & (luck > 0.994 - 0.014 * np.exp(line / 90))
    set_down("adrift", stones + sett, np.c_[p[want], rng.uniform(-170, 25, want.sum())], np.clip(rng.lognormal(-0.75, 0.6, want.sum()), 0.2, 2.6), 1.5)

    town.wanderer(focus, 2.6, all_looks, False)
    view = town.View(focus)
    town.light(view, False)

    class NoHole:
        hole = np.array((1e6, 1e6)), np.array((1.0, 1.0))

    town.depth(view, NoHole, False)
    kit.game_camera(800, (*focus, 90))
    bpy.context.scene.camera.data.clip_end = 90000
    count["of the ground"] = json.loads((folder / "numbers.json").read_text())
    (folder / f"{name}.json").write_text(json.dumps(count, indent=1))
    if samples > 1:
        kit.picture(folder / f"{name}.png", (wide, wide * 9 // 16))
    print("TRIAL", count)


if __name__ == "__main__":
    if "--" in sys.argv:
        where, label, *more = sys.argv[sys.argv.index("--") + 1 :]
        options = {k: int(v) for k, v in (a.split("=") for a in more)}
        scene(pathlib.Path(where), label, **options)
    elif sys.argv[1] == "numbers":
        numbers(pathlib.Path(sys.argv[2]), float(sys.argv[3]) if len(sys.argv) > 3 else 0.5, *sys.argv[4:5])
