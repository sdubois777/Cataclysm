"""Where one corpse lies deepest inside another.   -- <parts name> <a> <b>"""
import pickle, sys
import numpy as np
from mathutils.bvhtree import BVHTree
q = pickle.load(open(f"C:/od1_shots/boss/{sys.argv[-3]}_parts.pickle", "rb"))
P = {p["name"]: p for p in q["parts"]}
for a, b in ((sys.argv[-2], sys.argv[-1]), (sys.argv[-1], sys.argv[-2])):
    fa, fb = (P[n]["faces"][np.isin(P[n]["stuff"], ("body", "flesh"))] for n in (a, b))
    tree = BVHTree.FromPolygons(P[b]["corners"].tolist(), [tuple(k[:3]) if k[2] == k[3] else tuple(k) for k in fb.tolist()])
    out = []
    for i in np.unique(fa)[::4]:
        x = P[a]["corners"][i]
        loc, n, _, far = tree.find_nearest(x.tolist(), 30)
        if loc is not None and (x - np.array(loc)) @ np.array(n) < 0 and far > 5:
            up = tree.ray_cast(x.tolist(), (0.13, 0.21, 0.97))
            if up[0] is not None and np.array(up[1]) @ (0.13, 0.21, 0.97) > 0:
                out.append((far, x.round(0).tolist(), P[a]["rest"][i].round(0).tolist(), np.array(n).round(2).tolist()))
    out.sort(key=lambda r: -r[0])
    print("OM1", a, "in", b, len(out), "corners deeper than 5 cm;", out[:3])
