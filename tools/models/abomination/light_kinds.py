"""The five kinds of dead as light bodies: each is reduced ONCE from its rest pose and shared by every corpse of its kind.

    blender --background --python light_kinds.py -- <out folder> <body triangles level 0> <level 1> <level 2>

Writes `kinds.pickle` into the folder. For each kind a list of three levels, each a dict:

    pick    for each light corner the index of the fine corner it stands on, so a posed corpse is `corners[pick]`
    faces   triangles over `pick`
    stuff   what each triangle is: body, cloth, guts, torn, rope, hair
    uv      for each triangle corner its place in the kind's own square (0..1), or -1 where the stuff has none

Levels 1 and 2 are reduced from level 0 and keep its places in the picture, so one baked picture serves all three.
Teeth and eyes are left out: they are in the baked picture. Runs in Blender without rendering.
"""

import pickle
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import kdtree

FINE = "C:/od1_shots/boss"                       # the fine model, only read
#: what is kept of each kind beside its body, and its share of the body's triangles
OTHER = {"cloth": 0.045, "guts": 0.09, "torn": 0.03, "rope": 0.03, "hair": 0.07}
LEAST = {"cloth": 10, "guts": 16, "torn": 8, "rope": 8, "hair": 14}


def reduced(corners, faces, uv, wanted):
    """Blender's own edge collapse down to about `wanted` triangles. `uv` is per face corner or None."""
    mesh = bpy.data.meshes.new("fine")
    mesh.from_pydata(corners.tolist(), [], [tuple(int(k) for k in f) for f in faces])
    if uv is not None:
        mesh.uv_layers.new(name="uv").data.foreach_set("uv", np.asarray(uv, np.float32).ravel())
    thing = bpy.data.objects.new("fine", mesh)
    bpy.context.scene.collection.objects.link(thing)
    now = sum(len(p.vertices) - 2 for p in mesh.polygons)
    cut = thing.modifiers.new("less", "DECIMATE")
    cut.decimate_type, cut.ratio, cut.use_collapse_triangulate = "COLLAPSE", min(1.0, wanted / now), True
    made = thing.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    made.calc_loop_triangles()
    x = np.zeros(len(made.vertices) * 3)
    made.vertices.foreach_get("co", x)
    t = np.zeros(len(made.loop_triangles) * 3, int)
    made.loop_triangles.foreach_get("vertices", t)
    loops = np.zeros(len(made.loop_triangles) * 3, int)
    made.loop_triangles.foreach_get("loops", loops)
    places = None
    if uv is not None:
        every = np.zeros(len(made.loops) * 2)
        made.uv_layers[0].data.foreach_get("uv", every)
        places = every.reshape(-1, 2)[loops].reshape(-1, 3, 2)
    bpy.data.objects.remove(thing)
    return x.reshape(-1, 3), t.reshape(-1, 3), places


def on_fine(x, fine, among):
    """For each reduced corner the nearest fine corner of the same stuff."""
    tree = kdtree.KDTree(len(among))
    for k in among:
        tree.insert(fine[k], int(k))
    tree.balance()
    return np.array([tree.find(p)[1] for p in x])


def islands(f, uv):
    """Which piece of the unfolding each triangle belongs to: triangles that share an edge with the same places."""
    own = np.arange(len(f))

    def root(k):
        while own[k] != k:
            own[k] = own[own[k]]
            k = own[k]
        return k
    seen = {}
    for t in range(len(f)):
        for a in range(3):
            b = (a + 1) % 3
            key = (min(f[t, a], f[t, b]), max(f[t, a], f[t, b]), *sorted((tuple(np.round(uv[t, a], 5)), tuple(np.round(uv[t, b], 5)))))
            if key in seen:
                own[root(t)] = root(seen[key])
            else:
                seen[key] = t
    return np.array([root(t) for t in range(len(f))])


def clustered(x, f, uv, aim):
    """Corners that fall into one cell of a grid become one corner. Unlike the collapse this closes holes and tunnels,
    which the open man is full of (his ribs). A corner keeps the place of its own piece of the unfolding."""
    piece = islands(f, uv)
    cell = 2.0
    while True:
        box = np.floor(x / cell).astype(np.int64)
        _, of = np.unique(box, axis=0, return_inverse=True)
        of = of.ravel()
        middle = np.zeros((of.max() + 1, 3))
        np.add.at(middle, of, x)
        middle /= np.bincount(of)[:, None]
        far = ((x - middle[of]) ** 2).sum(1)
        stands = np.full(of.max() + 1, -1)           # the corner of each cell nearest its middle
        for k in np.argsort(-far):
            stands[of[k]] = k
        g = stands[of][f]
        good = (g[:, 0] != g[:, 1]) & (g[:, 1] != g[:, 2]) & (g[:, 0] != g[:, 2])
        _, first = np.unique(np.sort(g[good], 1), axis=0, return_index=True)
        keep = np.flatnonzero(good)[first]
        if len(keep) <= aim * 1.05:
            break
        cell *= 1.08
    places = {}                                      # (cell, piece) -> the place of that piece's corner nearest the cell's corner
    for t in range(len(f)):
        for a in range(3):
            key = (of[f[t, a]], piece[t])
            d = ((x[f[t, a]] - x[stands[of[f[t, a]]]]) ** 2).sum()
            if key not in places or d < places[key][0]:
                places[key] = (d, uv[t, a])
    new_uv = np.array([[places[of[f[t, a]], piece[t]][1] for a in range(3)] for t in keep])
    use, back = np.unique(g[keep], return_inverse=True)
    return x[use], back.reshape(-1, 3), new_uv


def unfolded(x, f):
    """Blender's own unfolding of a reduced body into one square: a place for each triangle corner."""
    mesh = bpy.data.meshes.new("low")
    mesh.from_pydata(x.tolist(), [], f.tolist())
    thing = bpy.data.objects.new("low", mesh)
    bpy.context.scene.collection.objects.link(thing)
    bpy.context.view_layer.objects.active = thing
    thing.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=np.radians(72), island_margin=0.006, area_weight=0.0, correct_aspect=True)
    bpy.ops.uv.pack_islands(margin=0.006, rotate=True)
    bpy.ops.object.mode_set(mode="OBJECT")
    every = np.zeros(len(mesh.loops) * 2)
    mesh.uv_layers[0].data.foreach_get("uv", every)
    order = np.zeros(len(mesh.loops), int)
    mesh.loops.foreach_get("vertex_index", order)
    assert (order.reshape(-1, 3) == f).all(), "Blender changed the order of the triangles"
    bpy.data.objects.remove(thing)
    return every.reshape(-1, 3, 2)


def kind_levels(kind, dead, wanted):
    faces, stuff = np.asarray(dead["faces"]), np.asarray(dead["stuff"])
    fine = dead["corners"]
    own_uv = None                                 # the open man's own unfolding has so many seams that the collapse stops early: all five are unfolded anew
    names = [n for n in ("body", *OTHER) if (stuff == n).any()]
    state, done = {}, []
    for level, body in enumerate(wanted):
        pick, tris, what, uv = [], [], [], []
        for name in names:
            has = stuff == name
            among = np.unique(faces[has])
            aim = body if name == "body" else max(LEAST[name], round(body * OTHER[name]))
            if level == 0:
                back = np.full(len(fine), -1)
                back[among] = np.arange(len(among))
                f = back[faces[has]]
                if f.shape[1] == 4:                # a triangle was written as a quad with its last corner twice
                    f = [tuple(q[:3]) if q[2] == q[3] else tuple(q) for q in f.tolist()]
                else:
                    f = f.tolist()
                _, first, same = np.unique(np.round(fine[among], 3), axis=0, return_index=True, return_inverse=True)
                f = [tuple(int(same.ravel()[k]) for k in q) for q in f]      # corners that lie in one place are one corner: the open man is cut along his old seams
                f = [q for q in f if len(set(q)) == len(q)]
                x, f, places = reduced(fine[among][first], f, None, aim)
            else:
                x, f, places = state[name]
                before = (x, f, places)
                x, f, places = reduced(x, f, places.reshape(-1, 2), aim)
                if len(f) > aim * 1.15:
                    x, f, places = clustered(*before, aim)
            on = on_fine(x, fine, among)
            good = (on[f][:, 0] != on[f][:, 1]) & (on[f][:, 1] != on[f][:, 2]) & (on[f][:, 0] != on[f][:, 2])
            f = f[good]
            places = places[good] if places is not None else None
            state[name] = (fine[on], f, places)    # the next level starts from corners that stand on fine ones
            tris.append(f + len(pick))
            pick += on.tolist()
            what += [name] * len(f)
            uv.append(places)
        pick, tris = np.array(pick), np.concatenate(tris)
        if level == 0 and own_uv is None:
            every = unfolded(fine[pick], tris)
            at = 0
            for name in names:
                x, f, _ = state[name]
                state[name] = (x, f, every[at:at + len(f)])
                at += len(f)
            uv = [every]
        done.append(dict(pick=pick, faces=tris, stuff=np.array(what), uv=np.concatenate(uv)))
    return done


def main():
    folder, *wanted = sys.argv[sys.argv.index("--") + 1:]
    wanted = [int(k) for k in wanted]
    dead = pickle.load(open(f"{FINE}/five.pickle", "rb"))
    out = {}
    for kind, d in dead.items():
        out[kind] = kind_levels(kind, d, wanted)
        for level, k in enumerate(out[kind]):
            count = {str(s): int((k["stuff"] == s).sum()) for s in np.unique(k["stuff"])}
            print("LIGHT kind", kind, "level", level, "corners", len(k["pick"]), "triangles", len(k["faces"]), count, flush=True)
    Path(folder).mkdir(parents=True, exist_ok=True)
    pickle.dump(out, open(f"{folder}/kinds.pickle", "wb"))


if __name__ == "__main__":
    main()
