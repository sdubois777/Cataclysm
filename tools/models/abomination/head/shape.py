"""python head/shape.py   the head's last shape: low skull, broad face, seams with thick stitches, in the giant's centimetres about its own middle, face to -Y.   writes head/head.npz"""
import sys
sys.dont_write_bytecode = True
sys.path[:0] = ["head"]
import numpy as np
from dots import normals, picture, row, unit
q = np.load("head/flesh.npz")
A = lambda *k: np.array(k, float)
ease = lambda x, a, b: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
MID = A(0, -5, 31)
SCALE = A(5.5, 4.5, 3.95)


def last(v):
    v = v.copy()
    up = np.maximum(v[:, 2] - 35.5, 0)                                               # the forehead low and leaning back
    v[:, 2] -= .20 * up
    v[:, 1] += .16 * up * ease(-v[:, 1], -2, 8)
    v[:, 0] *= 1 - .05 * ease(v[:, 2], 36, 44)
    v[:, 0] *= 1 + .13 * ease(v[:, 2], 30, 22) * ease(v[:, 1], -13.5, -9)            # broad at the angle of the jaw
    y, z = v[:, 1].copy(), v[:, 2].copy()
    spot = lambda b, c, rb, rc: np.exp(-((y - b) / rb) ** 2 - ((z - c) / rc) ** 2)
    v[:, 0] *= 1 - .13 * spot(-9.5, 36.6, 3.6, 2.4) + .10 * spot(-10.6, 32.1, 2.6, 1.1) - .10 * spot(-9.5, 28.6, 3.0, 2.0)      # sunk temples, cheekbones out, hollow below
    v[:, 0] += .018 * (v[:, 2] - 31) + .10 * np.sin(v[:, 2] * .5)                      # not a straight face
    thin = 1 - .72 * ease(v[:, 2], 18.5, 13.8)                                          # the neck narrows into the pile
    v[:, 0] *= thin
    v[:, 1] = 1.5 + (v[:, 1] - 1.5) * thin + 1.9 * np.maximum(18.6 - v[:, 2], 0)      # and backward, for the head leans back on it
    return (v - MID) * SCALE


def noise(p, size, seed, octaves=2):
    r = np.random.default_rng(seed)
    out = 0
    for o in range(octaves):
        for _ in range(14):
            d = r.normal(size=3)
            d *= 2 ** o * 2 * np.pi / size / np.linalg.norm(d)
            out = out + np.sin(p @ d + r.uniform(0, 6.3)) * .5 ** o
    return out / 4.6


k = q["quads"]
t = np.concatenate([k[:, [0, 1, 2]], k[:, [0, 2, 3]]])
raw = q["flesh"]
v = last(raw)
n = normals(v, t)
# seams: through these places, given in the real head's centimetres, over the surface
SEAMS = [[(-3.6, -13, 44), (-2.6, -14, 40.5), (-1.5, -15, 37.6), (-.6, -16, 35.8), (.6, -16.5, 34.2), (1.3, -16, 32.2), (3.0, -14, 30.6), (4.9, -12, 29.6)],
         [(6.6, -4, 43), (6.4, -8, 40), (6.3, -10.5, 37.4), (6.9, -9.5, 34.6), (7.2, -8, 32.4)],
         [(-7.2, -5, 41), (-6.4, -10, 38), (-7.0, -8.5, 34.8), (-7.0, -7.0, 32), (-6.4, -7.5, 28.5), (-5.6, -9, 25), (-4.6, -10, 21.5)],
         [(-3.6, -13, 44), (0, -11, 45), (3.4, -10, 44.6), (6.6, -4, 43)]]
rng = np.random.default_rng(11)
pull = np.zeros(len(v))
groove = np.full(len(v), 99.0)
cords, faces, count = [], [], 0


def tube(path, r):
    """A round cord along a path."""
    global count
    path = np.array(path)
    d = unit(np.gradient(path, axis=0))
    a = unit(np.cross(d, A(.3, .2, 1)))
    b = np.cross(d, a)
    w = np.linspace(0, 2 * np.pi, 9)[:-1]
    ring = path[:, None] + r * (np.cos(w)[None, :, None] * a[:, None] + np.sin(w)[None, :, None] * b[:, None])
    cords.append(ring.reshape(-1, 3))
    i, j = np.meshgrid(np.arange(len(path) - 1), np.arange(8), indexing="ij")
    g = lambda x, y: count + x * 8 + y % 8
    faces.append(np.stack([g(i, j), g(i, j + 1), g(i + 1, j + 1), g(i + 1, j)], -1).reshape(-1, 4))
    count += len(path) * 8


for way in SEAMS:
    way = np.array(way, float)
    fine = np.concatenate([np.linspace(a, b, 14, endpoint=False) for a, b in zip(way[:-1], way[1:], strict=False)] + [way[-1:]])
    for _ in range(6):
        fine[1:-1] = (fine[:-2] + 2 * fine[1:-1] + fine[2:]) / 4
    ids = []
    out = raw - A(0, -4, 32)
    dirs = unit(out)
    for f in fine:                                                                   # the outermost skin in this direction
        d = unit(f - A(0, -4, 32))
        c = dirs @ d
        near = np.nonzero(c > .9992)[0]
        if len(near):
            ids.append(near[np.argmax(np.linalg.norm(out[near], axis=1))])
    line = v[ids]
    for _ in range(3):
        line[1:-1] = (line[:-2] + 2 * line[1:-1] + line[2:]) / 4
    step = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
    many = np.arange(0, step[-1], .5)
    line = np.stack([np.interp(many, step, line[:, i]) for i in range(3)], 1)
    line += .5 * np.stack([noise(line, 9, 60 + i) for i in range(3)], 1)
    for a in range(0, len(v), 40000):
        groove[a:a + 40000] = np.minimum(groove[a:a + 40000], np.sqrt(((v[a:a + 40000, None] - line[None, ::2]) ** 2).sum(-1)).min(1))
    at = 2.0
    while at < many[-1] - 1.5:                                                       # stitches: across, unequal, some gone
        i = int(at / .5)
        c = line[i]
        along = unit(line[min(i + 2, len(line) - 1)] - line[max(i - 2, 0)])
        m = n[np.argmin(((v - c) ** 2).sum(1))]
        cross = unit(np.cross(along, m) + along * rng.normal() * .28)
        r = rng.uniform(.42, .58)
        off = v - c                                                                  # the skin is drawn into folds towards each stitch
        a_, b_ = off @ along, np.linalg.norm(off, axis=1)
        pull = np.maximum(pull, np.exp(-(a_ / (.55 + .10 * b_)) ** 2) * np.exp(-((b_ - 3.5) / 4.2) ** 2) * (n @ m > 0))
        half = rng.uniform(2.4, 3.6)
        if rng.random() > .10:
            pts = []
            for u in np.linspace(-1, 1, 9):
                p = c + cross * half * u
                near = np.argmin(((v - p) ** 2).sum(1) + 1e3 * (n @ m < .2))
                pts.append(v[near] + n[near] * (r * .75 if abs(u) < .95 else -1.1 * r) + (p - v[near]) @ cross * cross)
            pts = np.array(pts)
            pts[1:-1] = (pts[:-2] + 2 * pts[1:-1] + pts[2:]) / 4
            tube(pts, r)
        at += rng.uniform(3.6, 5.6)
    tube(line[::3] + 0 * line[::3] - .25 * unit(line[::3]), .38)
lip = np.exp(-((groove - 1.5) / .9) ** 2) * .55 - np.exp(-(groove / .75) ** 2) * 1.5          # both edges swollen, a gap between them
v = v + n * (lip * (1 + .4 * noise(v, 7, 21)))[:, None]
# the large folds of slack skin, then the small ones
z = raw[:, 2]
fold = noise(v * A(1, .5, .30), 16, 31, 2) * ease(z, 33, 29) * .7 + noise(v * A(.35, .5, 1.6), 9, 32, 2) * ease(z, 35.5, 37) * ease(z, 43, 39) * 1.05 + noise(v, 26, 33, 2) * .9
v = v + n * (fold - .25 + .85 * pull + .10 * noise(v, 2.6, 34, 3))[:, None]
k = k[(raw[k][:, :, 2] > 13.6).any(1)]                                               # hardly any neck
inner = np.minimum(np.sqrt(((raw - A(-.6, -5.0, 23.0)) ** 2 / A(2.75, 6.2, 6.2) ** 2).sum(1)), np.minimum(np.sqrt(((raw - A(-3.1, -8.8, 33.5)) ** 2 / A(1.9, 4.2, 1.9) ** 2).sum(1)), np.sqrt(((raw - A(3.25, -8.6, 33.3)) ** 2 / A(2.2, 4.2, 2.2) ** 2).sum(1))))
inner = 1 - .72 * ease(-inner, -1.12, -.85)                                          # mouth and eye holes: dark, dried flesh
np.savez_compressed("head/head.npz", inner=inner, flesh=v, quads=k, raw=raw, groove=groove, skull=last(q["skull"]), skull_t=q["skull_t"], jaw=last(q["jaw"]), jaw_t=q["jaw_t"], teeth=last(q["teeth"]), teeth_t=q["teeth_t"], eyes=last(A(-3.15, -8.0, 33.7, 3.25, -7.8, 33.35).reshape(2, 3)), cord=np.concatenate(cords), cord_q=np.concatenate(faces))
c = np.concatenate(faces)
t = np.concatenate([k[:, [0, 1, 2]], k[:, [0, 2, 3]]])
parts = [(v, t, inner), (last(q["skull"]), q["skull_t"], .75), (last(q["jaw"]), q["jaw_t"], .75), (last(q["teeth"]), q["teeth_t"], 1.15), (np.concatenate(cords), np.concatenate([c[:, :3], c[:, [0, 2, 3]]]), .42)]
head = v[raw[:, 2] > 17]
print("size", (head.max(0) - head.min(0)).round(0), "stitches", len(cords), "corners", len(v))
if __name__ == "__main__":
    a = np.radians(19)
    row([picture(parts, w, A(0, 0, -8), 142, 860) for w in ((0, -1, 0), (.8, -.6, .05), (0, -np.cos(a), np.sin(a)))]).save("head/a.png")
