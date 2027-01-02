# ruff: noqa: B023
"""python shape.py <parts name> <out.jpg>   the giant from the fight's camera, from the front and from behind without Blender: every face as a few dots; and how much of the dark hole is left in sight"""
import pickle, sys
sys.dont_write_bytecode = True
import numpy as np
from PIL import Image
from man import unit
q = pickle.load(open(f"{sys.argv[1]}_parts.pickle", "rb"))
G = q["guide"]
A = lambda *k: np.array(k, float)
w = unit(G["hole_way"])
e, f = A(1, 0, 0), np.cross(A(1, 0, 0), w)
size, s = 1000, 1.6
P, N, C = [], [], []
for r in [p for p in q["parts"]] + q.get("laid", []):
    t = r["corners"][r["faces"]]
    n = unit(np.cross(t[:, 2] - t[:, 0], t[:, 3] - t[:, 1]) + 1e-9)
    for k in ((.25, .25, .25, .25), (.7, .1, .1, .1), (.1, .1, .7, .1)):
        P.append((t * A(*k)[None, :, None]).sum(1))
        N.append(n)
        C.append(np.full(len(n), .45 if r["stuff"] is not None and isinstance(r["stuff"], str) and r["stuff"] == "cloth" else 1.0))
h = np.load("head/head.npz")
sys.path.insert(0, "head")
from place import world
cq, qs = h["cord_q"], h["quads"]
for v, face, tone in ((h["flesh"], qs, 1.0), (h["skull"], h["skull_t"], .8), (h["jaw"], h["jaw_t"], .8), (h["teeth"], h["teeth_t"], 1.1), (h["cord"], cq, .4)):
    t = world(v)[face]
    for k in ((1, 1, 1, 1), (3, 1, 1, 0), (0, 1, 1, 3)):
        k = A(*k[:face.shape[1]])
        P.append((t * (k / k.sum())[None, :, None]).sum(1))
        N.append(unit(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]) + 1e-9))
        C.append(np.full(len(t), tone))
P, N, C = np.concatenate(P), np.concatenate(N), np.concatenate(C)
u, v = np.meshgrid(np.linspace(-1, 1, 260), np.linspace(-1, 1, 260))
ok = u**2 + v**2 < 1
dish = G["hole"] - w * 34 + e * 45 * u[ok][:, None] + f * 35 * v[ok][:, None]
out = []
for cam in (A(0, -.62, .78), A(0, -1, .15), A(0, 1, .25)):
    cam = unit(cam)
    right = unit(np.cross(A(0, 0, 1), cam))
    up = np.cross(cam, right)
    at = lambda x: ((size * .55 - (x @ up - 210) * s).astype(int).clip(0, size - 1), (x @ right * s + size / 2).astype(int).clip(0, size - 1))
    y, x = at(P)
    z = P @ cam
    o = np.argsort(z)
    pic, deep = np.full((size, size), 40.), np.full((size, size), -1e9)
    pic[y[o], x[o]] = (60 + 180 * np.clip(N @ unit(cam + right * .5 + up * .5), 0, 1) * C)[o]
    deep[y[o], x[o]] = z[o]
    if not out:
        y, x = at(dish)
        free = deep[y, x] < dish @ cam
        pic[y[free], x[free]] = 0
        print("dark of the hole in sight, of 100:", round(100 * free.mean()), "or", round(np.pi * 45 * 35 * free.mean()), "square cm of", round(np.pi * 45 * 35))
        line = np.where(deep > -1e8, 0., 215.)
    out.append(pic)
Image.fromarray(np.concatenate([np.concatenate([out[0], line], 1), np.concatenate(out[1:], 1)], 0).astype("uint8")).save(sys.argv[2], quality=88)
