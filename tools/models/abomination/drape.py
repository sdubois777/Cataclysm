"""A heavy cloth round the hips of each of the dead, and hair that falls by its own weight: runs in Blender, without a picture.   -- <parts name>"""
import pickle, sys, time
sys.dont_write_bytecode = True
sys.path[:0] = ["C:/om1/tools/models", "C:/od1_shots/boss"]
import numpy as np
from mathutils.bvhtree import BVHTree
import five
from field import noise
from man import unit, I, NAMES, BELONGS
name = sys.argv[sys.argv.index("--") + 1]
FILE = f"C:/od1_shots/boss/{name}_parts.pickle"
q = pickle.load(open(FILE, "rb"))
parts = q["parts"]
DEAD = five.DEAD if hasattr(five, "DEAD") else pickle.load(open("C:/od1_shots/boss/five.pickle", "rb"))
A = lambda *k: np.array(k, float)
t0 = time.time()
low, high = np.array([p["corners"][np.unique(p["faces"])].min(0) for p in parts]), np.array([p["corners"][np.unique(p["faces"])].max(0) for p in parts])
TREE = {}


def tree(i):
    if i not in TREE:
        p = parts[i]
        f = p["faces"][np.isin(p["stuff"], ("body", "cloth", "torn", "flesh", "linen"))]
        TREE[i] = BVHTree.FromPolygons(p["corners"].tolist(), [tuple(k[:3]) if k[2] == k[3] else tuple(k) for k in f.tolist()])
    return TREE[i]


def beside(i, a, b, most=8):
    """The parts whose box meets the box from a to b, the own one first; the hidden inner ones are left out."""
    hit = [j for j in range(len(parts)) if j != i and (low[j] < b).all() and (high[j] > a).all() and not parts[j]["name"].startswith("inner")]
    middle = (a + b) / 2
    hit.sort(key=lambda j: np.linalg.norm(np.clip(middle, low[j], high[j]) - middle) + .2 * np.linalg.norm((low[j] + high[j]) / 2 - middle))
    return [tree(j) for j in [i, *hit[:most]]]


def outside(x, free, trees, gap):
    """Pushes the free points out of every body near them."""
    for t in trees:
        for k in free:
            loc, n, _, far = t.find_nearest(x[k], 7.0)
            if loc is None:
                continue
            loc, n = np.array(loc), np.array(n)
            d = (x[k] - loc) @ n
            if far < gap or d < 0:
                x[k] = loc + n * gap


def fall(x, pin, links, rest, trees, steps, gap, weight=.55):
    old = x.copy()
    free = np.flatnonzero(~pin)
    a, b = links.T
    count = np.maximum(np.bincount(np.r_[a, b], minlength=len(x)), 1)[:, None]
    fixed = x[pin].copy()
    for s in range(steps):
        go = (x - old) * .90
        old = x.copy()
        x = x + go + A(0, 0, -weight)
        for _ in range(9):
            v = x[b] - x[a]
            l = np.linalg.norm(v, axis=1)
            c = (.5 * (l - rest) / np.maximum(l, 1e-6))[:, None] * v
            d = np.stack([np.bincount(a, c[:, k], len(x)) - np.bincount(b, c[:, k], len(x)) for k in range(3)], 1)
            x += 1.7 * d / count
            x[pin] = fixed
        if s % 2 or s > steps - 4:
            outside(x, free, trees, gap)
        x[:, 2] = np.maximum(x[:, 2], 1.0)
    return x


COLS, ROWS, WAY = 64, 30, np.linspace(0, 2 * np.pi, 65)[:-1]
NEAR = {k: np.isin(d["weights"].argmax(1), [i for i, n in enumerate(NAMES) if n in ("waist", "pelvis") or n in BELONGS["legs"]]) for k, d in DEAD.items()}


RAGGED = ("across_0", "across_1", "arm_R_24", "arm_L_20", "leg_L_4", "arm_L_19", "arm_R_6", "arm_R_23", "belly_0", "belly_1")      # those whose cloth the fight's camera shows: no ribs, a torn edge, one end that hangs


def crease(p, i, small):
    """A few soft creases that run aslant, for old thin linen; no even ribs."""
    p = p + 17 * i
    ridge = 1 - np.abs(noise(p * A(.6, .6, 1) + .35 * p[:, [2, 2, 0]], 11, 14)) * 3.2
    return 1.3 * np.clip(ridge, 0, 1) ** 2 + .9 * noise(p, 9, 15) + small * noise(p, 3.2, 16)


def even(x, times):
    for _ in range(times):
        x[1:-1] += .5 * ((x[:-2] + x[2:]) / 2 - x[1:-1])
    return x


def hips(i, rng):
    """A heavy cloth from the waist to the middle of the thighs. Each of its rings goes round both thighs like a tight belt and 2 cm out, so no shape of the body shows; the folds run across."""
    p = parts[i]
    d = DEAD[p["kind"]]
    n0 = len(d["corners"])
    use = np.zeros(n0, bool)
    use[np.unique(d["faces"][d["stuff"] == "body"])] = True
    use &= NEAR[p["kind"]] & (d["corners"][:, 2] > 40)
    N, X = d["corners"][use], p["corners"][:n0][use]
    pt = lambda n: p["points"][I[n]]
    up, ahead = p["turn"][:, 2], -p["turn"][:, 1]
    thigh = [pt("kn_" + s) - pt("hip_" + s) for s in "LR"]
    c0, c1 = X[np.abs(N[:, 2] - 100) < 1.5].mean(0), X[np.abs(N[:, 2] - 88) < 1.5].mean(0)
    c2 = (pt("hip_L") + pt("hip_R") + .56 * (thigh[0] + thigh[1])) / 2
    down = unit(unit(thigh[0]) + unit(thigh[1]))
    t = np.linspace(0, 1, ROWS)[:, None]
    line = np.where(t < .36, c0 + (c1 - c0) * t / .36, c1 + (c2 - c1) * (t - .36) / .64)
    line = even(line, 14)
    n = unit(-up * (1 - t) ** 1.2 + down * t ** .8)
    side = unit(np.cross(n, ahead))
    front = unit(np.cross(side, n))
    front = np.where((front @ ahead)[:, None] < 0, -front, front)
    far, mid = np.zeros((ROWS, COLS)), np.zeros((ROWS, 2))
    dirs = np.stack([np.sin(WAY), np.cos(WAY)])
    for r in range(ROWS):
        v = X - line[r]
        q = np.stack([v @ side[r], v @ front[r]], 1)[np.abs(v @ n[r]) < 2.6]
        q = q[np.linalg.norm(q, axis=1) < 48]
        if len(q) < 30:
            far[r], mid[r] = far[r - 1], mid[r - 1]
            continue
        mid[r] = (q.min(0) + q.max(0)) / 2
        h = ((q - mid[r]) @ dirs).max(0)
        c = np.cos(WAY[:, None] - WAY[None])
        far[r] = np.where(c > .15, h[:, None] / np.maximum(c, .15), 1e9).min(0)
    far = np.maximum(far, np.maximum(np.roll(far, 1, 0), np.roll(far, -1, 0)) * (np.arange(ROWS) % ROWS > 0)[:, None] * .97)
    mid = even(mid, 6)
    far = np.maximum(even(far.copy(), 8), far)
    far = even(far, 2)
    rr, cc = np.arange(ROWS)[:, None], WAY[None]
    place = np.stack([np.sin(cc) * 16 + 0 * rr, np.cos(cc) * 16 + 0 * rr, 99 - 1.35 * rr + 0 * cc], -1).reshape(-1, 3)
    drift = rr * 1.35 + 2.6 * np.sin(cc + i) + 1.5 * np.sin(2 * cc + 2.1 * i) + 2.2 * noise(place + 31 * i, 7, 8).reshape(ROWS, COLS)
    fold = 1 - np.abs(np.sin(np.pi * drift / 5.2)) ** .7
    out = (2.0 + 1.35 * fold + .45 * noise(place + 17 * i, 3.0, 9).reshape(ROWS, COLS)) * np.where(rr == 0, .45, 1)
    torn = p["name"] in RAGGED
    if torn:
        out = (2.3 + crease(place, i, .3).reshape(ROWS, COLS)) * np.where(rr == 0, .45, 1)
    a = (far + np.maximum(out, .8))[..., None]
    x = line[:, None] + side[:, None] * (mid[:, :1, None] + a * dirs[0][None, :, None]) + front[:, None] * (mid[:, 1:, None] + a * dirs[1][None, :, None])
    round_ = side[:, None] * dirs[0][None, :, None] + front[:, None] * dirs[1][None, :, None]
    x = x + A(0, 0, -1) * (2.4 * (rr / ROWS) * np.clip(-round_[..., 2], 0, 1))[..., None]      # it sags where it hangs free
    end = ROWS - 1 - 4.5 * np.abs(noise(np.stack([np.cos(WAY) * 9 + i * 7, np.sin(WAY) * 9, 0 * WAY], 1), 3.0, 3)) - 1.8 * rng.random(COLS)
    if torn:                                                                         # deep tears, wide ones and narrow ones, and threads
        ring = np.stack([np.cos(WAY) * 16 + i * 7, np.sin(WAY) * 16, 0 * WAY], 1)
        end = np.clip(ROWS - 2.5 + 11 * noise(ring, 9.0, 21) + 6 * noise(ring, 2.6, 22) - 3.5 * rng.random(COLS) ** 2, ROWS - 11, ROWS - 1)
    slit = {int(c): int(rng.integers(ROWS - 11, ROWS - 4)) for c in rng.choice(COLS, 5, replace=False)}
    x = x.reshape(-1, 3)
    for c in range(COLS):                                                            # no thread ends at the same height as the next
        last = min(int(np.ceil(end[c])), ROWS - 1)
        x[last * COLS + c] = x[(last - 1) * COLS + c] + (x[last * COLS + c] - x[(last - 1) * COLS + c]) * max(end[c] - last + 1, .05)
    faces = [(r * COLS + c, r * COLS + COLS + c, r * COLS + COLS + (c + 1) % COLS, r * COLS + (c + 1) % COLS) for r in range(ROWS - 1) for c in range(COLS) if r < end[c] and r < end[(c + 1) % COLS] and slit.get(c, 99) > r]
    outside(x, np.arange(len(x)), [tree(i)], 1.0)
    return dict(corners=x, faces=np.array(faces), rest=place, stuff="cloth", kind=p["kind"], part=i, group=p["group"], tone=(.93 + .14 * rng.random()) * p["dark"])


HAIR = dict(scalp=dict(heavy=(3, 1.6, .55), young=(10, 3.3, .85), crone=(7, 3.2, .75), drowned=(5, 1.8, .8)), beard=dict(heavy=(5, 1.9, .7)))


def strands(i, rng):
    p = parts[i]
    d = DEAD[p["kind"]]
    f = d["faces"][d["stuff"] == "body"]
    n = five.normals(p["corners"][:d["corners"].shape[0]], f)
    out = []
    for idx, where in d["roots"]:
        idx = idx[np.isin(idx, p["faces"])]
        if not len(idx):
            continue
        many, seg, wide = HAIR[where][p["kind"]]
        root, go = p["corners"][idx], unit(n[idx] + .5 * rng.normal(size=(len(idx), 3)) * .5)
        long = rng.uniform(.7, 1.1, len(idx)) * seg
        x = np.concatenate([root + go * (k * long[:, None] * .8) + A(0, 0, -.12) * k * k for k in range(many)])
        m = len(idx)
        links = np.concatenate([np.stack([np.arange(m) + m * k, np.arange(m) + m * (k + s)], 1) for s in (1, 2) for k in range(many - s)])
        rest = np.concatenate([long * (1.0 if s == 1 else 1.7) for s in (1, 2) for _ in range(many - s)])
        x = fall(x, np.arange(len(x)) < m, links, rest, beside(i, x.min(0) - 5, x.max(0) + 5, 4), 34, .5, .45)
        x = x.reshape(many, m, 3)
        along = unit(np.gradient(x, axis=0))
        flat = unit(np.cross(along, n[idx][None] + .3 * A(.3, .2, 1)))
        thick = np.cross(along, flat)
        r = wide * (1 - (np.arange(many) / (many - 1)) ** 1.6 * .85)[:, None, None] * rng.uniform(.7, 1.3, (1, m, 1))
        ring = np.stack([x + flat * r, x + thick * r * .45, x - flat * r, x - thick * r * .45], 2)
        P = ring.reshape(-1, 3)
        g = lambda k, j, c: (k * m + j) * 4 + c % 4  # noqa: B023 -- used at once
        F = np.array([(g(k, j, c), g(k, j, c + 1), g(k + 1, j, c + 1), g(k + 1, j, c)) for k in range(many - 1) for j in range(m) for c in range(4)])
        out.append(dict(corners=P, faces=F, rest=P * (1, 1, .3), stuff="hair", kind=p["kind"], part=i, group=p["group"], tone=p["dark"]))
    return out


def bare(i, cloth):
    """The share of the skin between waist and mid thigh with no cloth over it: the larger of front and back, of 100."""
    p = parts[i]
    f = p["faces"][p["stuff"] == "body"]
    x, rest = p["corners"][f], p["rest"][f].mean(1)
    n = np.cross(x[:, 2] - x[:, 0], x[:, 3] - x[:, 1])
    big = np.linalg.norm(n, axis=1)
    use = np.flatnonzero((rest[:, 2] > 72) & (rest[:, 2] < 95) & (np.abs(rest[:, 0]) < 21) & (big > 1e-6))[::3]
    n, m = n[use] / big[use, None], x[use].mean(1)
    t = BVHTree.FromPolygons(cloth["corners"].tolist(), [tuple(k) for k in cloth["faces"].tolist()])
    out = np.array([t.ray_cast((a + b * .05).tolist(), b.tolist(), 14)[0] is None for a, b in zip(m, n, strict=True)])
    ahead = rest[use, 1] < 0
    return 100 * max(out[ahead].mean(), out[~ahead].mean())


def under(i, cloth):
    """A second layer for strongly bent bodies, where the rings of the first miss a part: it follows the body itself, smoothed until no shape shows, 2 cm off the skin."""
    p = parts[i]
    f = p["faces"][p["stuff"] == "body"]
    z, x0 = p["rest"][f][:, :, 2], np.abs(p["rest"][f][:, :, 0])
    m = p["rest"][f].mean(1) + 41 * i
    torn = p["name"] in RAGGED
    low = 66 + 9 * noise(m * (1, 1, .3), 8, 12) + 6 * noise(m * (1, 1, .15), 2.6, 13) if torn else 63 + 3.5 * noise(m, 6, 12)      # a torn hem
    low = np.minimum(low, 71)
    f = f[(z.min(1) > low) & (z.max(1) < 102) & (x0.max(1) < 23)]
    ids = np.unique(f)
    _, first, same = np.unique(p["corners"][ids].round(2), axis=0, return_index=True, return_inverse=True)      # seams of the skin closed
    f = same.reshape(-1)[np.searchsorted(ids, f)]
    skin, rest = p["corners"][ids][first], p["rest"][ids][first]
    n = five.normals(skin, f)
    e = np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 3]], f[:, [3, 0]]])
    count = np.maximum(np.bincount(e.ravel(), minlength=len(skin)), 1)[:, None]
    mean = lambda v: np.stack([np.bincount(e[:, 0], v[e[:, 1], k], len(v)) + np.bincount(e[:, 1], v[e[:, 0], k], len(v)) for k in range(3)], 1) / count
    x = skin + n * 2.0
    for _ in range(4):
        for _ in range(14):
            x = .4 * x + .6 * mean(x)
            n = .4 * n + .6 * mean(n)
        n = unit(n)
        x = x + n * np.maximum(1.8 - ((x - skin) * n).sum(1), 0)[:, None]
    fold = np.clip(crease(rest, i, .3), 0, 2)[:, None] if torn else (1.0 * (1 - np.abs(np.sin(np.pi * (rest[:, 2] + 2.4 * noise(rest + 17 * i, 9, 14)) / 5.2)) ** .7))[:, None]
    x = x + n * fold                                                                 # the same folds as above
    outside(x, np.arange(len(x)), [tree(i)], 1.0)
    return dict(cloth, corners=x, faces=f, rest=rest)


def tail(i, cloth, rng):
    """One torn end that hangs from the lower edge where it is free: a hand wide, a forearm long, narrower and torn at its end."""
    x, f, rest = cloth["corners"], cloth["faces"], cloth["rest"]
    use = np.unique(f)
    n = five.normals(x, f)
    c = x[use]
    hem = rest[use, 2] < 72
    middle = c.mean(0)
    see = unit(A(0, -.62, .78))
    score = -c[:, 2] * .5 + 9 * (n[use] @ see) + 7 * (unit((c - middle) * (1, 1, 0) + 1e-6) @ A(0, -1, 0)) - 1e3 * ~hem
    trees = beside(i, x.min(0) - 25, x.max(0) + 5, 7)
    best = None
    for k in np.argsort(-score)[::5][:30]:                                           # where nothing is close below
        a, away = c[k], unit(n[use][k] * (1, 1, 0) + 1e-6)
        room = min((t.ray_cast((a + away * 2.5).tolist(), (0, 0, -1), 60)[3] or 60) for t in trees)
        if best is None or room + score[k] * .5 > best[0]:
            best = (room + score[k] * .5, a, away, room)
    _, a, away, room = best
    long, wide, many, cols = min(27., max(room - 3, 14.)), 8.5, 18, 7
    e = unit(np.cross(away, A(0, 0, 1)))
    t, u = np.meshgrid(np.linspace(0, 1, many), np.linspace(-.5, .5, cols), indexing="ij")
    g = lambda j, k: j * cols + k
    x0 = (a + A(0, 0, 3.0))[None] + (e[None, None] * (u * wide * (1 - .35 * t))[..., None] + A(0, 0, -1)[None, None] * (t * long)[..., None] + away[None, None] * (1.4 * np.sin(t * 5 + i) * t + .8)[..., None]).reshape(-1, 3)
    links = np.array([(g(j, k), g(j + 1, k)) for j in range(many - 1) for k in range(cols)] + [(g(j, k), g(j, k + 1)) for j in range(many) for k in range(cols - 1)] + [(g(j, k), g(j + 1, k + 1)) for j in range(many - 1) for k in range(cols - 1)] + [(g(j, k), g(j + 2, k)) for j in range(many - 2) for k in range(cols)])
    size = np.linalg.norm(x0[links[:, 0]] - x0[links[:, 1]], axis=1)
    y = fall(x0.copy(), np.arange(len(x0)) < cols, links, size, trees, 40, .7, .35)
    last = np.clip(many - 2 - np.abs(np.arange(cols - 1) - 2.2 - rng.random() * 1.5) * 2.4 - 2 * rng.random(cols - 1), 6, many - 2)
    faces = np.array([(g(j, k), g(j + 1, k), g(j + 1, k + 1), g(j, k + 1)) for j in range(many - 1) for k in range(cols - 1) if j <= last[k]])
    r0 = np.stack([(u * wide).ravel() + 9, 0 * u.ravel() - 14, 70 - (t * 12).ravel()], 1)
    return dict(cloth, corners=y, faces=faces, rest=r0)


laid, again = [], []
for i, p in enumerate(parts):
    rng = np.random.default_rng(100 + i)
    if p["what"] == "whole":                                                         # those inside too: they are seen through the gaps
        laid.append(hips(i, rng))
        if (share := bare(i, laid[-1])) > 4:
            laid.append(under(i, laid[-1]))
            again.append((p["name"], round(share)))
        if p["name"] in RAGGED:
            laid.append(tail(i, laid[-1], rng))
    if p["what"] in ("whole", "top", "head") and not p["name"].startswith("inner"):
        laid += strands(i, rng)
    if i % 10 == 0:
        print("OM1 laid", i, len(laid), round(time.time() - t0), "s", flush=True)
q["laid"] = laid
pickle.dump(q, open(FILE, "wb"))
print("OM1 with a second layer", len(again), again)
print("OM1 done", len(laid), "seconds", round(time.time() - t0))
