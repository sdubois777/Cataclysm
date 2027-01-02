"""How much of the skin between waist and mid thigh is not under the heavy hip cloth, for every whole corpse.   -- <parts name>"""
import pickle, sys
import numpy as np
from mathutils.bvhtree import BVHTree
q = pickle.load(open(f"C:/od1_shots/boss/{sys.argv[-1]}_parts.pickle", "rb"))
rows = []
for i, p in enumerate(q["parts"]):
    if p["what"] != "whole":
        continue
    c = [r for r in q["laid"] if r["part"] == i and r["stuff"] == "cloth"]
    f = p["faces"][p["stuff"] == "body"]
    a = p["corners"][f]
    m, n, rest = a.mean(1), np.cross(a[:, 2] - a[:, 0], a[:, 3] - a[:, 1]), p["rest"][f].mean(1)
    area = np.linalg.norm(n, axis=1)
    n = n / np.maximum(area, 1e-9)[:, None]
    use = np.flatnonzero((rest[:, 2] > 72) & (rest[:, 2] < 95) & (np.abs(rest[:, 0]) < 21) & (area > 1e-6))[::3]
    at = np.cumsum([0] + [len(r["corners"]) for r in c])
    tree = BVHTree.FromPolygons(np.concatenate([r["corners"] for r in c]).tolist(), [tuple(k) for r, o in zip(c, at, strict=False) for k in (r["faces"] + o).tolist()])
    bare = np.array([tree.ray_cast((m[k] + n[k] * .05).tolist(), n[k].tolist(), 14)[0] is None for k in use])
    fr = rest[use, 1] < 0
    rows.append((round(100 * bare[fr].mean()), round(100 * bare[~fr].mean()), p["name"], p["kind"]))
rows.sort(reverse=True)
print("OM1 uncovered of 100, in front, behind:", rows[:36])
