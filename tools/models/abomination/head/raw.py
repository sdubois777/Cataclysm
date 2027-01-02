import sys; sys.dont_write_bytecode = True; sys.path.insert(0, "head")
import numpy as np
from dots import fan, picture, row
q = np.load("head/base.npz")
v, t = q["Skull - Realistic|v"], fan(q["Skull - Realistic|f"], q["Skull - Realistic|c"])
g = np.arange(len(v))                                                                # which shell each corner belongs to
while True:
    m = g[t].min(1)
    h = g.copy()
    np.minimum.at(h, t.ravel(), np.repeat(m, 3))
    h = h[h]
    if (h == g).all(): break
    g = h
ids, k = np.unique(g, return_inverse=True)
v = v - (233.75, 0, 0)
print(len(ids), "shells")
for i in range(len(ids)):
    w = v[k == i]
    print(i, len(w), w.min(0).round(1), w.max(0).round(1))
h, u = q["GEO-head_sculpting_realistic|v"] - (178.6, 0, 0), fan(q["GEO-head_sculpting_realistic|f"], q["GEO-head_sculpting_realistic|c"])
np.savez_compressed("head/raw.npz", skull=v, skull_t=t, shell=k, head=h, head_t=u)
a = (0, -4, 34)
b = (0, -4, 76)
row([picture([(v, t, 1)], c, a, 26) for c in ((0, -1, 0), (-.8, -.6, .1))] + [picture([(h, u, 1)], c, b, 26) for c in ((0, -1, 0), (-1, 0, 0))]).save("head/see.png")
