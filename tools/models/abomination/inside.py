"""How far the real skin of one corpse lies inside another.   -- <parts name>   Prints the deepest pairs and the share of all skin that is deeper than 8 cm."""
import pickle, sys
sys.dont_write_bytecode = True
import numpy as np
from mathutils.bvhtree import BVHTree
q = pickle.load(open(f"C:/od1_shots/boss/{sys.argv[-1]}_parts.pickle", "rb"))
P = [p for p in q["parts"] if not p["name"].startswith("inner")]
skin = [p["faces"][np.isin(p["stuff"], ("body", "flesh"))] for p in P]
tree = [BVHTree.FromPolygons(p["corners"].tolist(), [tuple(k[:3]) if k[2] == k[3] else tuple(k) for k in f.tolist()]) for p, f in zip(P, skin, strict=True)]
use = [np.unique(f)[::9] for f in skin]
box = [(p["corners"][u].min(0), p["corners"][u].max(0)) for p, u in zip(P, use, strict=True)]
rows, deepest, count = [], np.zeros(sum(map(len, use))), 0
at = np.concatenate([[0], np.cumsum([len(u) for u in use])])
for i, p in enumerate(P):
    x = p["corners"][use[i]]
    for j in range(len(P)):
        if i == j or (box[j][0] > box[i][1]).any() or (box[j][1] < box[i][0]).any():
            continue
        near = np.flatnonzero(((x > box[j][0]) & (x < box[j][1])).all(1))
        worst = 0
        for k in near:
            loc, n, _, far = tree[j].find_nearest(x[k].tolist(), 30)
            if loc is not None and (np.array(x[k]) - loc) @ np.array(n) < 0:
                up = tree[j].ray_cast(x[k].tolist(), (0.13, 0.21, 0.97))            # really inside: the skin is met from behind
                if up[0] is not None and np.array(up[1]) @ (0.13, 0.21, 0.97) > 0:
                    worst = max(worst, far)
                    deepest[at[i] + k] = max(deepest[at[i] + k], far)
        if worst > 0:
            rows.append((round(worst, 1), p["name"], P[j]["name"]))
rows.sort(reverse=True)
loose = lambda n: n[:3] == "fil"
bad = set()
for d, a, b in rows:                                                                 # a loose limb deeper than 8 cm in something goes out
    if d > 8 and not {a, b} & bad and (loose(a) or loose(b)):
        bad.add(a if loose(a) else b)
if "mend" in sys.argv and bad:
    keep = [i for i, p in enumerate(q["parts"]) if p["name"] not in bad]
    new = {i: k for k, i in enumerate(keep)}
    q["parts"] = [q["parts"][i] for i in keep]
    q["laid"] = [dict(r, part=new[r["part"]]) for r in q.get("laid", []) if r["part"] in new]
    pickle.dump(q, open(f"C:/od1_shots/boss/{sys.argv[-1]}_parts.pickle", "wb"))
    print("OM1 taken out", sorted(bad), "loose limbs left", sum(loose(p["name"]) for p in q["parts"]))
whole = lambda n: n[:3] not in ("fin", "hol", "fil")
print("OM1 deepest", rows[:8])
print("OM1 deepest between two corpses", [r for r in rows if whole(r[1]) and whole(r[2])][:8])
print("OM1 skin inside another by more than 1, 4, 8 cm, of 100:", [round(100 * float((deepest > d).mean()), 2) for d in (1, 4, 8)])
