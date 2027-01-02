"""The giant's own head as a light body: one closed skin over flesh, bare skull, jaw and teeth, and its wet hair.

    blender --background --python light_head.py -- <folder> <triangles level 0> <level 1> <level 2>

Writes `head_low.pickle`: `levels` (for each: x, faces, uv in the head's own square, stuff, jaw = how much of each
corner goes with the lower jaw) and `jaw_at`, the hinge of the jaw. The fine head has 2.2 million triangles in five
layers; a shell at six millimetres round all of them is one surface with nothing beneath it, and what no view from
outside reaches of that shell is cut away before it is reduced. Colours and the stitches come from the bake.
"""

import pickle
import sys
from pathlib import Path

import numpy as np
from mathutils import kdtree

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE / "head")]
import light_build as lb  # noqa: E402
import light_kinds as lk  # noqa: E402
import place  # noqa: E402

FINE = "C:/od1_shots/boss"
SHELL, CELL = 0.6, 0.8                              # centimetres: how far the skin lies off the fine head, and the grid it is made on


def triangles(f):
    f = np.asarray(f)
    return f if f.shape[1] == 3 else np.concatenate([f[:, [0, 1, 2]], f[:, [0, 2, 3]]])


def fine_head():
    own, sewn = np.load(f"{FINE}/head/head.npz"), np.load(f"{FINE}/head/skin.npz")
    out = {k: (place.world(own[k]), triangles(own[f])) for k, f in (("flesh", "quads"), ("skull", "skull_t"), ("jaw", "jaw_t"), ("teeth", "teeth_t"))}
    out["hair"] = (sewn["hair"].astype(float), triangles(sewn["hair_q"]))
    return out, own


def shell(parts, far):
    """One surface at `far` centimetres round every layer."""
    import openvdb as vdb
    low = np.min([x.min(0) for x, _ in parts], 0) - 6
    whole = None
    for x, f in parts:
        grid = vdb.FloatGrid.createLevelSetFromPolygons(((x - low) / CELL).astype(np.float32), triangles=f.astype(np.uint32), transform=vdb.createLinearTransform(1.0), halfWidth=4.0)
        if whole is None:
            whole = grid
        else:
            whole.combine(grid, lambda a, b: min(a, b))
    corners, faces = whole.convertToQuads(far / CELL)
    corners = corners.astype(float) * CELL + low
    a, b, c = (corners[faces[:, k]] for k in range(3))
    if (np.cross(b - a, c - a) * (a - corners.mean(0))).sum() < 0:
        faces = faces[:, ::-1]
    return corners, triangles(faces)


def tree_of(x, step):
    x = x[::step]
    tree = kdtree.KDTree(len(x))
    for k, p in enumerate(x):
        tree.insert(p, k)
    tree.balance()
    return tree


def main():
    folder, *aims = sys.argv[sys.argv.index("--") + 1:]
    aims = [int(a) for a in aims]
    fine, own = fine_head()
    x, f = shell([fine[k] for k in ("flesh", "skull", "jaw", "teeth")], SHELL)
    seen = lb.reached(x, f, np.arange(len(f)), np.ones(len(f), int))
    corner = np.zeros(len(x), bool)
    corner[f[seen].ravel()] = True
    f = f[corner[f].any(1)]
    use, back = np.unique(f, return_inverse=True)
    x, f = x[use], back.reshape(-1, 3)
    print("LIGHT head: shell", len(seen), "triangles, reached from outside with one row round them", len(f), flush=True)
    hx, hf = shell([fine["hair"]], 1.0)
    skull, jaw = tree_of(fine["skull"][0], 12), tree_of(fine["jaw"][0], 6)
    hinge = own["jaw"][own["jaw"][:, 2] > np.quantile(own["jaw"][:, 2], .985)]
    jaw_at = place.world(hinge.mean(0) * np.array((0, 1, 1)))      # between the two joints
    levels, state = [], None
    for level, aim in enumerate(aims):
        if level == 0:
            a, fa, _ = lk.reduced(x, f.tolist(), None, round(aim * .93))
            b, fb, _ = lk.reduced(hx, hf.tolist(), None, round(aim * .07))
            cx, cf = np.concatenate([a, b]), np.concatenate([fa, fb + len(a)])
            stuff = np.array(["head"] * len(fa) + ["headhair"] * len(fb))
            uv = lk.unfolded(cx, cf)
        else:
            cx, cf, uv, stuff = state
            parts_ = []
            for name in ("head", "headhair"):
                has = stuff == name
                u_, back_ = np.unique(cf[has], return_inverse=True)
                share = aim * has.sum() / len(cf)
                px, pf, puv = lk.reduced(cx[u_], back_.reshape(-1, 3), uv[has].reshape(-1, 2), round(share))
                if len(pf) > share * 1.15:
                    px, pf, puv = lk.clustered(cx[u_], back_.reshape(-1, 3), uv[has], round(share))
                parts_.append((px, pf, puv, name))
            cx = np.concatenate([p[0] for p in parts_])
            cf = np.concatenate([parts_[0][1], parts_[1][1] + len(parts_[0][0])])
            uv = np.concatenate([p[2] for p in parts_])
            stuff = np.array(sum(([p[3]] * len(p[1]) for p in parts_), []))
        state = (cx, cf, uv, stuff)
        d_skull = np.array([skull.find(p)[2] for p in cx])
        d_jaw = np.array([jaw.find(p)[2] for p in cx])
        t = np.clip((d_skull - d_jaw + 1.5) / 3.0, 0, 1)
        with_jaw = t * t * (3 - 2 * t)
        with_jaw[np.unique(cf[stuff == "headhair"])] = 0
        levels.append(dict(x=cx, faces=cf, uv=uv, stuff=stuff, jaw=with_jaw))
        print("LIGHT head level", level, "triangles", len(cf), "corners", len(cx), "with the jaw", int((with_jaw > .5).sum()), flush=True)
    pickle.dump(dict(levels=levels, jaw_at=jaw_at), open(f"{folder}/head_low.pickle", "wb"))
    print("LIGHT head: jaw hinge", np.round(jaw_at, 1), flush=True)


if __name__ == "__main__":
    main()
