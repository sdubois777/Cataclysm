"""Two corpses with their backs outward across the belly, below the hole, in place of the man who stood there; everybody else stays exactly where he is.   python belly.py   -> belly.pickle"""
import pickle, sys
sys.dont_write_bytecode = True
import numpy as np
import giant as g
import relax as r
from man import I, P, unit
A = lambda *k: np.array(k, float)
q = pickle.load(open("stand.pickle", "rb"))
h = r.Heap(g.STAND)
stay = [i for i, k in enumerate(q["rows"]) if k["name"] != "rim_2"]
new = [("belly_0", "open", h.over(A(-80, -24, 266), A(-2, -80, 262), A(80, -20, 252), 1.0)), ("belly_1", "drowned", h.over(A(78, -8, 214), A(2, -66, 216), A(-78, -8, 206), 1.0))]
h.rows = [dict(q["rows"][i]) for i in stay] + [dict(size=r.SIZE[k], what="whole", pull=np.array([5., 5, 4, 3, 1] + [2, .3, .2, 4, 1, .5, .3] * 2), group=0, knot=False, name=n, limb="spine", kind=k, tint=list(r.FAT).index(k)) for n, k, _ in new]
h.X = np.concatenate([q["X"][stay], np.stack([x for *_, x in new])])
h.goal, h.n = h.X.copy(), len(h.X)
h.size = np.array([k["size"] for k in h.rows])
h.pull = np.stack([np.broadcast_to(k["pull"], len(P)) for k in h.rows])
h.half = np.array([k["what"] == "top" for k in h.rows])
h.fat = np.array([r.FAT[k["kind"]] for k in h.rows])
h.group = np.array([k["group"] for k in h.rows])
h.on = np.ones(h.n, bool)
h.free = np.array([k["name"].startswith("belly") for k in h.rows])
h.grip, h.air = {}, {}


def arms():
    """The lower arm of each hangs, the upper one lies along its own flank: bent across the back, the skin of the shoulder would stretch into a sheet."""
    for i in np.flatnonzero(h.free):
        x = h.X[i]
        head = unit(x[I["neck"]] - x[I["pelvis"]])
        for s, o in ("LR", "RL"):
            under = x[I["sh_" + s], 2] < x[I["sh_" + o], 2]
            h.air[int(i), s] = unit(head * .35 + A(0, -.12, -1)) if under else unit(-head + A(0, -.10, .22))


h.choose = arms
h.settle(420, -2)
d, p = h.deep, h.deep_pairs
print("worst", [(round(float(d[k]), 1), h.rows[p[k, 0]]["name"], r.CAP[p[k, 1]][0], h.rows[p[k, 2]]["name"], r.CAP[p[k, 3]][0]) for k in np.argsort(-d) if h.free[p[k, 0]] or h.free[p[k, 2]]][:12])
print("the others moved by at most", np.abs(h.X[~h.free] - q["X"][stay]).max())
for i in np.flatnonzero(h.free):
    print(h.rows[i]["name"], {n: h.X[i, I[n]].round().astype(int).tolist() for n in ("top", "face", "chest", "pelvis", "kn_L", "kn_R", "an_L", "wr_L", "wr_R")})
pickle.dump([(h.rows[i], h.X[i]) for i in np.flatnonzero(h.free)], open("belly.pickle", "wb"))
