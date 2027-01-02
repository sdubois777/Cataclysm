"""The giant's own head: a real skull (CC0) with its jaw hanging open and to one side, and dead flesh drawn over it.
   The flesh lies between the skull's own hull and a real head (CC0): how much of each, place by place.
   blender ... --python head/flesh.py -- <voxel in cm of a real head, .12 rough, .07 fine>        writes head/flesh.npz (a real head's centimetres, not yet enlarged)"""
import sys; sys.dont_write_bytecode = True
import numpy as np, openvdb as vdb
h = float(sys.argv[sys.argv.index("--") + 1])
q = np.load("C:/od1_shots/boss/head/raw.npz")
A = lambda *k: np.array(k, float)
LO, HI = A(-10.5, -20, 9), A(10.5, 9, 48)
N = np.ceil((HI - LO) / h).astype(int)
OPEN, DROP, ASIDE = np.radians(28), 3.4, 1.25                                      # the jaw: turned open, fallen out of its joint, hanging to one side
TOP, LOW, WIDE = 29.0, 18.9, 2.6                                                    # the mouth seen from the front                                                                # the jaw
J = A(0, -4.6, 32.2)
rng = np.random.default_rng(5)
ease = lambda x, a, b: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))


def noise(p, size, seed, octaves=2):
    """Smooth random waves about nought, about -1 to 1."""
    r = np.random.default_rng(seed)
    out = 0
    for o in range(octaves):
        for _ in range(6):
            d = r.normal(size=3)
            d *= 2 ** o * 2 * np.pi / size / np.linalg.norm(d)
            out = out + np.sin(sum(p[i] * d[i] for i in range(3)) + r.uniform(0, 6.3)) * .5 ** o
    return out / 3.2


def field(v, t, wide=3.2, off=0.0):
    """Distance to a closed surface on the common grid, negative inside."""
    g = vdb.FloatGrid.createLevelSetFromPolygons(((v - LO) / h).astype(np.float32), triangles=t.astype(np.uint32), transform=vdb.createLinearTransform(1.0), halfWidth=wide / h)
    a = np.empty(N, np.float32)
    g.copyToArray(a)
    return a * h - off, g


def surface(a, iso=0.0):
    g = vdb.FloatGrid(9.0)
    g.copyFromArray(np.clip(a, -2, 2).astype(np.float32), tolerance=0)
    p, quads = g.convertToQuads(isovalue=iso)
    return p.astype(float) * h + LO, quads.astype(int)


def rubbed(a, r):
    """The surface pushed out by r and drawn back by r: hollows narrower than 2r are bridged like skin does."""
    p, k = surface(a, r)
    t = np.concatenate([k[:, [0, 1, 2]], k[:, [0, 2, 3]]])
    return field(p, t, 3.2)[0] + r


def sample(a, p):
    c = [np.clip((p[i] - LO[i]) / h, 0, N[i] - 1.001) for i in range(3)]
    i = [x.astype(np.int32) for x in c]
    f = [(x - y).astype(np.float32) for x, y in zip(c, i, strict=False)]
    out = 0
    for x in (0, 1):
        for y in (0, 1):
            for z in (0, 1):
                out = out + a[i[0] + x, i[1] + y, i[2] + z] * (f[0] if x else 1 - f[0]) * (f[1] if y else 1 - f[1]) * (f[2] if z else 1 - f[2])
    return out


def smin(a, b, k):
    d = np.clip(.5 + .5 * (b - a) / k, 0, 1)
    return b * (1 - d) + a * d - k * d * (1 - d)


smax = lambda a, b, k: -smin(-a, -b, k)


def hang(v):
    """The lower jaw: open, a little to the creature's right, a little tilted."""
    a = v - J
    c, s = np.cos(OPEN), np.sin(OPEN)
    a = np.stack([a[:, 0], a[:, 1] * c - a[:, 2] * s, a[:, 1] * s + a[:, 2] * c], 1)
    far = ease(-a[:, 1], 0, 9)
    a[:, 0] -= ASIDE * far
    a[:, 2] -= DROP
    a[:, 2] += a[:, 0] * .07 * far
    return a + J


# ------------------------------------------------------------------ bone
S, T, shell = q["skull"], q["skull_t"], q["shell"]
bones = []
ROWS = ((4, 5, 6, 7, 8, 9, 2, 3, 16, 15, 14, 13, 12, 11), (21, 22, 19, 20, 24, 23, 17, 18, 30, 31, 27, 26, 29, 28))
ROOT = {i: S[shell == i].mean(0) for r in ROWS for i in r}
for i in range(32):
    k = np.nonzero(shell == i)[0]
    if len(k) < 50:
        continue
    new = np.full(len(S), -1)
    new[k] = np.arange(len(k))
    t = new[T[(shell[T] == i).all(1)]]
    v = S[k].copy()
    low = i == 1 or v[:, 2].max() < 27.8
    if i == 1:                                                                       # a broad, heavy lower jaw
        v[:, 0] *= (1 + .16 * ease(v[:, 1], -12.5, -7) * ease(v[:, 2], 29, 27)) * (1 - .20 * ease(v[:, 2], 28, 30.5) * ease(v[:, 1], -9, -7))      # its upper ends turned in: out of their joints they would stand under the skin like lumps
        v[:, 2] = np.where(v[:, 2] < 26, 26 + (v[:, 2] - 26) * 1.18, v[:, 2])
    if i > 1:                                                                        # the teeth: a closed uneven row, long at the root, some broken off, two gone
        if i in (14, 27):
            continue
        row = next(r for r in ROWS if i in r)
        n = row.index(i)
        before, after = ROOT[row[max(n - 1, 0)]], ROOT[row[min(n + 1, len(row) - 1)]]
        way = (after - before) * (1, 1, 0)
        room = np.linalg.norm(way) / (min(n + 1, len(row) - 1) - max(n - 1, 0))       # from one tooth to the next
        way /= np.linalg.norm(way)
        root = A(*v.mean(0)[:2], v[:, 2].min() if low else v[:, 2].max())
        a = v - root
        front = v[:, 1].mean() < (-12 if low else -11)
        long = {9: .98, 18: 1.12, 6: .80}.get(i, rng.uniform(1.45, 1.72) if low and front else rng.uniform(1.12, 1.42) if front else rng.uniform(1.0, 1.2))
        a[:, 2] *= long
        a[:, :2] *= 1.08
        along = a @ way
        neck = 1 + .30 * ease(np.abs(a[:, 2]) / np.abs(a[:, 2]).max(), .75, .25)       # broad down to the gum: no pegs
        a += np.outer(along * (np.maximum(room * 1.10 / np.ptp(along), 1) * neck - 1), way)
        if i in (9, 18, 6):                                                          # a slanting break
            tip = np.abs(a[:, 2]) > .72 * np.abs(a[:, 2]).max()
            a[tip, 2] += (.45 * a[tip, 0] + .3 * a[tip, 1]) * (1 if low else -1)
        for m, n in ((0, 2), (1, 2)):
            w = rng.normal() * .045
            a[:, m], a[:, n] = a[:, m] * np.cos(w) - a[:, n] * np.sin(w), a[:, m] * np.sin(w) + a[:, n] * np.cos(w)
        v = a + root + A(0, -.05, (.10 if low else .12) + rng.normal() * .05)
    bones.append((hang(v) if low else v, t, 0 if i == 0 else 1 if i == 1 else 2))
C, _ = field(*bones[0][:2])
M, _ = field(*bones[1][:2])
print("OM1 bone", N, flush=True)
bone = np.minimum(C, M)
hull = rubbed(bone, 1.5) - .22

# ------------------------------------------------------------------ the real head, its mouth opened by turning space back
v, t = q["head"] - (0, 0, 42.4), q["head_t"]
e = np.sort(np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]), 1)
u, n = np.unique(e, axis=0, return_counts=True)
rim = np.unique(u[n == 1])
low = rim[v[rim, 2] < 20]
print("OM1 open edge", len(rim), len(low), v.min(0).round(1), flush=True)
o = np.argsort(np.arctan2(v[low, 1] - v[low, 1].mean(), v[low, 0]))
v = np.concatenate([v, v[low].mean(0)[None]])
t = np.concatenate([t, np.stack([low[o], np.roll(low[o], -1), np.full(len(o), len(v) - 1)], 1)])
H0, _ = field(v, t, 3.2)
P = [LO[i] + h * np.arange(N[i], dtype=np.float32).reshape([-1 if k == i else 1 for k in range(3)]) for i in range(3)]
X, Y, Z = np.broadcast_arrays(*P)
H0 = np.maximum(H0, np.abs(X) - 7.0 - 1.8 * ease(Z, 27.5, 29))                              # no shoulders
ahead, up = -(Y - J[1]), Z - J[2]
way = np.arctan2(up, ahead)
LIP = np.arctan2(27.0 - J[2], 9.9)
op = OPEN * ease(ahead, 0, 4.5)
fall = DROP * ease(ahead, -.5, 4.5)
lo, hi = np.zeros(N, np.float32), np.ones(N, np.float32)                             # nought at the upper lip, one at the lower: how far each place has gone with the jaw
for _ in range(11):
    mid = (lo + hi) / 2
    more = LIP - np.arctan2(up + fall * mid, ahead) > op * mid
    lo, hi = np.where(more, mid, lo), np.where(more, hi, mid)
s = np.where(ahead > -.5, (lo + hi) / 2, 0)
s = np.where(s > .9995, 1, np.where(s < .0005, 0, s))
del lo, hi, mid, more
back = s * op
c_, s_ = np.cos(back), np.sin(back)
far = ease(ahead, 0, 9)
up = up + fall * s
side = X + ASIDE * far * s                                                           # the jaw hangs to one side
nose = ease(Z, 34.4, 31.5) * ease(Z, 28.6, 30.0) * ease(-Y, 13.2, 15.2)              # the broken nose: pushed over and in
side = side - nose * .55 + .25 * ease(Z, 33.6, 32.8) * ease(Z, 31.6, 32.4) * ease(-Y, 13.2, 15)
deep = ahead * c_ - up * s_ * 1.0
high = up * c_ + ahead * s_
H = sample(H0, (side, J[1] - deep + nose * -.35, J[2] + high))
del deep, high, c_, s_
print("OM1 head", flush=True)

# ------------------------------------------------------------------ how much of the real head, how much of the skull's hull
blob = lambda c, r: np.exp(-(((X - c[0]) / r[0]) ** 2 + ((Y - c[1]) / r[1]) ** 2 + ((Z - c[2]) / r[2]) ** 2))
much = np.full(N, .34, np.float32)
much += .60 * blob((0, -15.5, 31.2), (1.5, 3, 2.6))                                  # nose
much += .30 * blob((0, -14, 27.0), (3.2, 3, 1.3)) * (s < .5)                         # upper lip
ear = ease(np.abs(X), 6.7, 7.3) * ease(Z, 37, 36) * ease(Y, -7.5, -6)
much = much * (1 - ear) + .06 * ear                                                  # both ears are gone
neck = ease(Z, 26, 22) * ease(Y, -9, -5)
much = much * (1 - neck) + .9 * neck
for x in (-1, 1):
    much -= .30 * blob((x * 5.0, -9.5, 28.0), (2.3, 3.5, 3.4))                       # sunk cheeks
    much -= .22 * blob((x * 6.6, -7.5, 37.5), (2, 3.5, 2.6))                         # sunk temples
much = np.clip(much, .02, .97)
F = H * much + np.minimum(hull, H + 1.7) * (1 - much)                                # skin over a gap sinks in, at most so far
F = np.maximum(F, H - .35)                                                           # nowhere fatter than the living
F = smin(F, bone - .13, .12)                                                         # skin over every bone
# brow: heavy, hanging over the eyes, lowest at the outer end
for x, k in ((-1, 1.0), (1, 1.08)):
    for u_ in np.linspace(0, 1, 7):
        c = A(x * (.8 + 4.0 * u_), -14.35 + 2.3 * u_ ** 2, 36.0 + .65 * u_ - 1.7 * u_ ** 3 - .25 * (x > 0))
        F = smin(F, np.sqrt((X - c[0]) ** 2 + ((Y - c[1]) * .95) ** 2 + ((Z - c[2]) * 1.25) ** 2) - (.90 - .18 * u_) * k, .7)
# cheekbones stand out
for x in (-1, 1):
    F = smin(F, np.sqrt(((X - x * 5.2) * .8) ** 2 + ((Y + 10.9) * .6) ** 2 + ((Z - 32.0) * 1.8) ** 2) - .92, .7)

# ------------------------------------------------------------------ holes: eyes, mouth, the torn cheek, a nostril
bowl = np.full(N, 9.0, np.float32)
for x, c, r in ((-1, A(-3.1, -12.6, 33.55), A(1.72, 7.8, 1.62)), (1, A(3.25, -12.4, 33.35), A(2.10, 8.0, 2.05))):
    a = (X - c[0]) * .96 - (Z - c[2]) * .26 * x
    b = (Z - c[2]) * .96 + (X - c[0]) * .26 * x
    d = np.sqrt((a / r[0]) ** 2 + ((Y - c[1]) / r[1]) ** 2 + (b / r[2]) ** 2)
    bowl = np.minimum(bowl, (d - 1) * r[2] * (1 + .0 * a))
bowl += .10 * noise((X, Y, Z), 1.6, 3)
F = smax(F, -bowl, .45)
v_ = (TOP - Z) / (TOP - LOW)                                                         # the mouth from the front: higher than wide, widest below its middle, the corners low
across = np.abs(X + ASIDE * np.clip(v_, 0, 1)) / WIDE
down = np.where(v_ < .66, (.66 - v_) / .66, (v_ - .66) / .34)
gape = ((across ** 2.3 + down ** np.where(v_ < .66, 4.2, 2.3)) ** (1 / 2.4) - 1) * 2.1 + .16 * noise((X, Y, Z), 1.3, 8)
row_ = np.maximum(np.maximum(np.abs(X + .1) - 3.0, np.abs(Z - 27.35 - .10 * X) - 1.45 + .055 * X ** 2), Y + 8.6) + .22 * noise((X, Y, Z), 1.5, 9)      # the lip drawn back from the whole upper row
mouth = np.minimum(np.maximum(gape, Y + 5.5), row_)
F = smax(F, -mouth, .22)
F = smax(F, -(np.sqrt(((X + .6) / 2.3) ** 2 + ((Y + 7.0) / 5.4) ** 2 + ((Z - 23.2 + .28 * (Y + 9)) / 5.0) ** 2) - 1) * 2.2, .4)      # hollow behind the teeth, down into the throat
gum = np.where(mouth < .5, bone - .10 + .07 * noise((X, Y, Z), .9, 15), 9)            # shrunk gums on the jaws
F = smin(F, gum, .1)
rag = noise((X, Y, Z), 1.7, 12, 3)
tear = (np.sqrt(((Y + 9.0) / 2.6) ** 2 + ((s - .47) / .40) ** 2) - 1 + .26 * rag) * 1.5      # the torn cheek
for y0, w, lean in ((-10.7, .10, .9), (-9.9, .19, -.7), (-9.0, .09, .5), (-8.2, .14, -.3), (-7.3, .10, .8)):      # skin drawn out to strands, thin in the middle
    tear = np.maximum(tear, w * (1 + 1.6 * np.abs(s - .47) ** 1.3 * 2) - np.abs(Y - y0 + lean * (s - .47) + .10 * rag))
F = smax(F, -np.where(X > 1.5, tear, 9), .10)
for c, r_, seed in ((A(3.3, -11.0, 41.2), A(1.75, 4, 1.5), 41), (A(-5.0, -12.0, 31.7), A(1.45, 2.6, .85), 42)):      # two places where the skin has split over the bone
    split = (np.sqrt(((X - c[0]) / r_[0]) ** 2 + ((Y - c[1]) / r_[1]) ** 2 + ((Z - c[2]) / r_[2]) ** 2) - 1 + .34 * noise((X, Y, Z), 2.3, seed, 3)) * 1.3
    F = smax(F, -split, .10)
for x in (-1, 1):                                                                    # where the ears were: a flat scar with a rim
    d = np.sqrt(((Y + 3.9) / 1.35) ** 2 + ((Z - 33.2) / 2.0) ** 2) + .16 * noise((X, Y, Z), 2.4, 50 + x, 2)
    F = F + np.where(X * x > 4.5, .16 * np.clip((1.0 - d) / .3, 0, 1) - .17 * np.exp(-((d - 1.02) / .20) ** 2), 0)
print("OM1 flesh", flush=True)
F = np.maximum(F, 13.0 - Z)                                                          # the neck ends inside the pile
p, k = surface(F)
def seen(v, t):
    """Bone without what lies in the eye holes: they are to be dark to the ground."""
    c = [v[t].mean(1)[:, i] for i in range(3)]
    return t[sample(bowl, c) > -.05]


bones[0] = (bones[0][0], seen(*bones[0][:2]), 0)
out = {"flesh": p, "quads": k}
for name, kind in (("skull", 0), ("jaw", 1)):
    out[name], out[name + "_t"] = bones[kind][0], bones[kind][1]
n, vs, ts = 0, [], []
for v, t, _ in bones[2:]:
    vs.append(v)
    ts.append(t + n)
    n += len(v)
out["teeth"], out["teeth_t"] = np.concatenate(vs), np.concatenate(ts)
np.savez_compressed("C:/od1_shots/boss/head/flesh.npz", **out)
print("OM1 flesh corners", len(p), "faces", len(k), p.min(0).round(1), p.max(0).round(1), flush=True)
