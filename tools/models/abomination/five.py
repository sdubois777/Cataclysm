"""The five dead: the man with the open belly that exists already (`open`), and four more on the free base meshes (CC0), all on the same bones.

`python five.py` writes five.pickle: for each its corners in the pose of the base mesh, faces, weights, colours, which corners are cloth, and where hair grows.
heavy: a bearded man of fifty. young: a woman of twenty-five. crone: a woman of seventy. drowned: a man of thirty, cropped hair, a cloth tied round his jaw."""
# ruff: noqa: B023 -- the little function that adds a piece is used at once, inside its own round of the loop
import pickle, sys
sys.dont_write_bytecode = True
sys.path[:0] = ["C:/om1/tools/models", "C:/od1_shots/boss"]
import numpy as np
import man as m
from field import noise
from man import NAMES, S, unit

A = lambda *q: np.array(q, float)
step = lambda x: (lambda t: t * t * (3 - 2 * t))(np.clip(x, 0, 1))
KINDS = ("open", "heavy", "young", "crone", "drowned")
_b, _d = np.load("C:/od1_shots/boss/base.npz"), np.load("C:/om1_shots/work/real/man.npz", allow_pickle=True)
F = _b["male_faces_1"]
MAN, WOMAN = _b["male_1"].astype(float), _b["female_1"].astype(float)
_i = np.load("C:/od1_shots/boss/near.npz")["i"]
THIN = (_d["thin"] - _d["full"])[_i]
W = np.concatenate([_d["weights"][_i], np.zeros((len(MAN), 1), np.float32)], 1)
JAW, HEAD = NAMES.index("jaw"), NAMES.index("head")
_e = np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 3]], F[:, [3, 0]]])
_e = np.unique(np.sort(_e, 1), axis=0)
_a, _c = np.concatenate([_e[:, 0], _e[:, 1]]), np.concatenate([_e[:, 1], _e[:, 0]])
_n = np.bincount(_a, minlength=len(MAN)).astype(float)
MOUTH = 150.32          # height of the slit between the lips of the man


def smooth(x, times=1, by=.6):
    x = np.asarray(x, float).copy()
    for _ in range(times):
        x += by * ((np.bincount(_a, x[_c], len(x)) / _n - x) if x.ndim == 1 else np.stack([np.bincount(_a, x[_c, k], len(x)) for k in range(3)], 1) / _n[:, None] - x)
    return x


def normals(p, f=None):
    f = F if f is None else f
    n = np.cross(p[f[:, 2]] - p[f[:, 0]], p[f[:, -1]] - p[f[:, 1]])
    return unit(np.stack([sum(np.bincount(f[:, c], n[:, k], len(p)) for c in range(f.shape[1])) for k in range(3)], 1))


def jaw_weights():
    """The lower lip, chin and lower half of the mouth's inside go with the jaw."""
    x, y, z = MAN.T
    front = step((-y - 3.0) / 6.0)                                                   # nothing behind the ear
    line = MOUTH - .10 * np.maximum(np.abs(x) - 1.5, 0)
    wide = .05 + .55 * step((np.abs(x) - 2.6) / 2.5) * 6                              # sharp at the lips, soft in the cheeks
    under = step((line - z) / wide * .5 + .5)
    throat = step((z - 139.5 - .35 * np.maximum(-y - 6, 0)) / 5.0)
    inside = (np.abs(x) < 3.4) & (y > -14.3) & (y < -5) & (z > 146.5) & (z < 153.5) & (normals(MAN)[:, 1] > -.2)
    j = under * front * throat
    return np.where(inside, (z < MOUTH - .2) * 1.0, j)


_j = jaw_weights()
W[:, JAW] = W[:, HEAD] * _j
W[:, HEAD] *= 1 - _j
W /= W.sum(1, keepdims=True)


def woman_on_his_bones():
    """Her shape with every joint where his is, so that all five are posed by the same points."""
    big = MAN[:, 2].max() / WOMAN[:, 2].max()
    f = WOMAN * big
    out = np.zeros_like(f)
    for b, n in enumerate(NAMES):
        w = W[:, b]
        if w.max() < .01:
            continue
        s = np.exp(-np.linalg.norm(MAN - S[n], axis=1) ** 2 / (2 * 6.0 ** 2)) * (w > .05)
        out += w[:, None] * (f + ((MAN - f) * s[:, None]).sum(0) / max(s.sum(), 1e-9))
    return out


HER = woman_on_his_bones()


def push(p, at, by, wide, both=True):
    """Moves the skin round a place, softly."""
    for k in ((1, -1) if both and abs(at[0]) > .01 else (1,)):
        q = A(at[0] * k, at[1], at[2])
        p = p + np.exp(-((MAN - q) ** 2).sum(1) / (2 * wide**2))[:, None] * A(by[0] * k, by[1], by[2])
    return p


FACE = dict(brow=(A(2.6, -13.4, 159.6), 1.5), bridge=(A(0, -14.3, 157.3), .9), nose=(A(0, -16.4, 154.0), 1.0), wing=(A(1.7, -14.6, 153.4), .8), cheek=(A(5.2, -11.2, 155.2), 1.7), hollow=(A(5.0, -10.5, 150.5), 1.9), angle=(A(5.8, -5.0, 147.5), 2.2), chin=(A(0, -14.4, 146.6), 1.6), lip=(A(0, -15.4, 150.4), 1.2), eye=(A(3.3, -12.8, 157.4), 1.35), temple=(A(6.8, -7.5, 161.0), 2.6), crown=(A(0, -3, 168), 5.0), ear=(A(8.0, -2.0, 155.5), 1.6), jowl=(A(4.6, -10.0, 146.5), 1.8))


def face(p, **by):
    for k, v in by.items():
        p = push(p, FACE[k][0], A(*v), FACE[k][1])
    return p


def tear(p, at, wide, deep, seed, long=None):
    """A torn hole in the flesh: how far each corner lies inside it, 0 to 1, and the body with it."""
    d = MAN - at
    if long is not None:
        d = d - .62 * (d @ unit(long))[:, None] * unit(long)
    r = np.linalg.norm(d, axis=1) / wide + .28 * noise(MAN, 3.2, seed) + .14 * noise(MAN, 1.3, seed + 1)
    k = step((1.0 - r) / .22)
    rough = 1 + .35 * noise(MAN, 1.6, seed + 2)
    n = smooth(normals(p), 6)
    rim = np.exp(-((r - 1.05) / .10) ** 2) * .45
    return p - n * (k * deep * rough)[:, None] + n * rim[:, None], np.maximum(k, 0)


def body(kind):
    """Shape and the share of open flesh of each corner."""
    hurt = np.zeros(len(MAN))
    n0 = normals(MAN)

    def rip(p, at, wide, deep, seed, long=None):
        nonlocal hurt
        p, k = tear(p, A(*at), wide, deep, seed, None if long is None else A(*long))
        hurt = np.maximum(hurt, k)
        return p
    if kind == "heavy":
        p = MAN + .25 * THIN
        belly = np.exp(-(((MAN - A(0, -9, 104)) / (13, 10, 12)) ** 2).sum(1))
        p = p + n0 * (belly * 6.5)[:, None] + A(0, 0, -1) * (belly * 2.0)[:, None]
        p = p + n0 * (1.6 * np.exp(-(((np.abs(MAN) - A(11, 0, 124)) / (6, 40, 6)) ** 2).sum(1)))[:, None]
        p = face(p, brow=(0, -.7, -.3), nose=(0, -.5, -.3), wing=(.55, 0, 0), jowl=(1.3, -.4, -.7), hollow=(1.0, -.6, 0), angle=(.9, 0, 0), chin=(0, -.3, -.2), eye=(0, .8, 0))
        p = face(p, temple=(-1.5, 0, 0))                                             # the bald one: sunk temples, a dent in the crown, the scalp torn
        p = push(p, A(5, -4.5, 166.5), A(-1.7, .3, -1.9), 2.7, both=False)
        p = rip(p, (-4.0, -3.5, 168.5), 5.0, .8, 37, (.5, 1, 0))
        p = rip(p, (6, 9, 118), 11, 2.6, 31, (1, 0, 2))
        p = rip(p, (-15, -4, 76), 7, 2.0, 34, (0, 0, 1))
    elif kind == "young":
        p = HER + .75 * THIN * np.where(np.abs(MAN[:, 2] - 125) < 9, .5, 1)[:, None]
        p = face(p, brow=(0, .5, .2), nose=(0, .4, .5), wing=(-.3, 0, 0), cheek=(.2, -.3, .3), hollow=(-.7, .5, 0), angle=(-.8, 0, .3), chin=(0, .3, .5), eye=(0, .9, 0), lip=(0, -.2, 0))
        p = rip(p, (4, -8, 141), 5.5, 2.2, 41, (1, 0, 0))
        p = rip(p, (13, -6, 60), 7, 2.2, 44, (0, 0, 1))
    elif kind == "crone":
        p = HER + THIN * (1.45 - .75 * np.maximum(step((40 - MAN[:, 2]) / 20), step((np.abs(MAN[:, 0]) - 28) / 8)))[:, None]
        p = face(p, brow=(0, -.5, 0), bridge=(0, -.7, 0), nose=(0, -1.0, -1.0), cheek=(.4, -.8, 0), hollow=(-1.6, 1.4, 0), angle=(-.3, .3, 0), chin=(0, -1.2, .6), lip=(0, 1.3, 0), eye=(0, 1.5, 0), temple=(-.8, 0, 0), jowl=(-.4, .8, -.4))
        p = p + (noise(MAN, 1.5, 5) * .16 + noise(MAN * (1, 1, 2.2), 2.4, 6) * .22)[:, None] * n0
        p = rip(p, (-10, 4, 122), 8, 2.0, 51, (0, 0, 1))
    else:
        p = MAN + .85 * THIN
        p = face(p, brow=(0, -.2, .4), nose=(0, .5, .2), bridge=(0, .5, 0), wing=(.25, 0, 0), cheek=(-.3, .5, 0), hollow=(.3, .2, 0), angle=(.7, 0, -.4), chin=(0, .6, -.3), lip=(0, -.6, 0), eye=(0, .5, 0), crown=(0, 0, .9), ear=(.7, .3, 0))
        p = rip(p, (-14, -8, 131), 8, 2.6, 61, (1, 0, 1))
        p = rip(p, (17, 0, 45), 6, 1.8, 64, (0, 0, 1))
    return p, hurt


FLIP = True
SKIN = dict(heavy=(A(.36, .30, .22), 1), young=(A(.44, .43, .38), 2), crone=(A(.42, .35, .23), 3), drowned=(A(.27, .32, .35), 4))


def colour(kind, p, hurt):
    """Dead skin: patches, veins, dark hands and feet, dark where it is hollow."""
    base, seed = SKIN[kind]
    n = normals(p)
    hollow = np.clip(((smooth(p, 10) - p) * n).sum(1), -1.2, 1.2)
    v = 1 + .16 * noise(MAN, 9, seed) + .13 * noise(MAN, 3.4, seed + 10) + .07 * noise(MAN, 1.4, seed + 20)
    c = base * v[:, None]
    livor = step((noise(MAN, 14, seed + 30) + .25 * n[:, 1] - .05) / .5)[:, None]
    c = c * (1 - livor * .42 * (1 - A(.74, .52, .60) / .74))
    vein = step(1 - np.abs(noise(MAN, 6.5, seed + 40) + .4 * noise(MAN, 2.6, seed + 41)) / .055) * step((noise(MAN, 18, seed + 42) + .15) / .3)
    c = c * (1 - .40 * vein[:, None] * A(1, .65, .55))
    far = np.maximum(step((np.abs(MAN[:, 0]) - 33) / 9), step((17 - MAN[:, 2]) / 15))
    c = c * (1 - (.68 if kind == "drowned" else .45) * far[:, None])
    sore = np.exp(-((np.abs(MAN) - A(3.3, 12.9, 157.4)) ** 2).sum(1) / 3.0) + .8 * np.exp(-(((MAN - A(0, -15.2, 150.3)) / (2.8, 1.5, .9)) ** 2).sum(1))
    c = c * (1 - .62 * np.clip(sore, 0, 1)[:, None])
    c = c * (1 - .55 * np.clip(hollow, 0, 1) + .22 * np.clip(-hollow, 0, 1))[:, None]
    if HAIR[kind] or kind == "drowned":                                               # the scalp is dark under the hair; his is cropped
        x, y, z = MAN.T
        top = step((z - 158.0 - .55 * np.maximum(-y - 4, 0) + .8 * noise(MAN, 2, seed)) / 1.6) + step((z - 150.5) / 2) * step((y - .5) / 2) * (np.abs(x) < 9)
        if kind == "heavy":
            top *= 1 - .8 * step((z - 162) / 3)
            top += .8 * step((151.0 - .25 * np.abs(x) - z) / 1.5) * step((z - 142.5) / 2) * step((-y - 7.5) / 2)
        top = np.clip(top, 0, 1)[:, None] * (.85 + .15 * noise(MAN, .8, seed + 60))[:, None]
        c = c * (1 - .85 * top) + A(*TONE[kind]) * .85 * top
    inside = (np.abs(MAN[:, 0]) < 3.6) & (MAN[:, 1] > -14.0) & (MAN[:, 1] < -5) & (MAN[:, 2] > 146) & (MAN[:, 2] < 154) & (np.linalg.norm(MAN - A(0, -9, 150), axis=1) < 6.0) & (n[:, 1] > -.35)
    c[inside] = (.030, .012, .010)
    flesh = A(.17, .055, .042) * (1 + .5 * noise(MAN, 1.2, seed + 50))[:, None]
    c = c * (1 - .55 * step((smooth(hurt, 14) * 3)))[:, None]
    return np.clip(c * (1 - hurt[:, None]) + flesh * hurt[:, None], .004, .9)


def shell(p, keep, thick, seed, fold=.5, tight=6):
    """Cloth over the faces `keep`: a copy of the skin, smoothed, lifted and folded."""
    f = F[keep]
    use, back = np.unique(f, return_inverse=True)
    n = smooth(normals(p), 8)
    q = smooth(p, tight)
    lift = thick + fold * np.abs(noise(MAN * (1, 1, .45), 3.0, seed)) + .25 * noise(MAN, 1.4, seed + 1)
    q = p + n * np.maximum(((q - p) * n).sum(1) + lift, .35)[:, None]
    q, f = q[use], back.reshape(f.shape)
    e = np.concatenate([f[:, [i, (i + 1) % 4]] for i in range(4)])                   # the torn edge: a smooth line first, then frayed
    rim = e[~np.isin(e[:, 0] * 10**6 + e[:, 1], e[:, 1] * 10**6 + e[:, 0])]
    on = np.unique(rim)
    for _ in range(4):
        total, count = np.zeros_like(q), np.zeros(len(q))
        for a, b in (rim.T, rim.T[::-1]):
            np.add.at(total, a, q[b])
            np.add.at(count, a, 1)
        q[on] += .6 * (total[on] / count[on][:, None] - q[on])
    q[on] += np.stack([noise(q[on], 1.1, seed + k) for k in (5, 6, 7)], 1) * .55
    return q, f, W[use], use


def cloths(kind, p):
    """What is left of their burial clothes on the body itself; what hangs is laid in later, by its weight."""
    mid = MAN[F].mean(1)
    x, y, z = mid.T
    arm = np.abs(x) > 17.5
    r = noise(mid, 7, 70 + len(kind)) + .5 * noise(mid, 2.5, 71)
    out = [((z > (80.5, 77.0, 78.5, 82.0)[KINDS.index(kind) - 1] + 5 * r) & (z < 99.5 + .5 * r) & (np.abs(x) < 24), 1.0, 77)]      # round the hips of everybody
    if kind in ("young", "crone"):                                                   # a wide band round the breast of the women
        out.append((((z > 109 + 2.5 * r) & (z < 130 + 2.0 * r) & ~arm), 1.5, 73))
    if kind == "drowned":                                                            # the cloth that held his jaw
        out.append(((np.abs(y + 6.0 + (z - 155) * .10) < 2.1 + .5 * r) & (z > 143) & (np.abs(x) < 9.6), .55, 76))
    return [shell(p, k, t, s) for k, t, s in out if k.any()]


TONE = dict(heavy=(.055, .035, .022), young=(.035, .025, .02), crone=(.30, .28, .25), drowned=(.045, .04, .035))
HAIR = dict(open=0, heavy=26, young=95, crone=60, drowned=80)


def roots(kind, p):
    """Where hair grows: places on the scalp or the jaw and the way out of the skin."""
    rng = np.random.default_rng(len(kind))
    n = normals(p)
    x, y, z = MAN.T
    scalp = (z > 158.5 + .55 * np.maximum(-y - 4, 0)) & (np.linalg.norm(MAN - A(0, -4, 158), axis=1) > 7) & (y > -11.5) | (z > 151) & (y > -.5) & (z < 169) & (np.abs(x) < 9)
    beard = (z < 151.5 - .25 * np.abs(x)) & (z > 143.5) & (y < -8.0) & (np.abs(x) < 6.5) & (n[:, 1] < .2) & (n[:, 2] < .8)
    out = [(rng.choice(np.flatnonzero(scalp), HAIR[kind], replace=False), "scalp")] if HAIR[kind] else []
    if kind == "heavy":
        thin = scalp & (z < 163)
        out = [(rng.choice(np.flatnonzero(thin), HAIR[kind], replace=False), "scalp"), (rng.choice(np.flatnonzero(beard), 46, replace=False), "beard")]
    return out


def make():
    out = {}
    neutral = m.skin({n: np.eye(3) for n in NAMES}, S)
    kinds = np.array(["body"] * len(m.FACES), dtype="U8")
    for k, a, c in m.D["parts"]:
        kinds[int(a):int(a) + int(c)] = k
    from PIL import Image
    pic = (np.asarray(Image.open("C:/om1_shots/dead_game/dead_colour.png").convert("RGB")) / 255.0) ** 2.2
    h, wide = pic.shape[:2]
    u = np.clip(m.UV, 0, 1).reshape(-1, 2)
    seen = pic[np.minimum(((1 - u[:, 1] if FLIP else u[:, 1]) * h).astype(int), h - 1), np.minimum((u[:, 0] * wide).astype(int), wide - 1)]
    skin_, times = np.zeros((len(neutral), 3)), np.zeros(len(neutral))
    np.add.at(skin_, m.FACES.ravel(), seen)
    np.add.at(times, m.FACES.ravel(), 1)
    skin_ = np.minimum(skin_ / np.maximum(times, 1)[:, None] * 2.6, .5)               # his colours, from his own picture; its room was brighter
    out["open"] = dict(corners=neutral, faces=m.FACES, weights=m.W, stuff=kinds, uv=m.UV, colour=skin_, roots=[])
    teeth = np.unique(m.FACES[kinds == "teeth"])
    tf = np.searchsorted(teeth, m.FACES[kinds == "teeth"])
    for kind in KINDS[1:]:
        p, hurt = body(kind)
        c = colour(kind, p, hurt)
        P, Q, w, stuff, col, rest = [p], [F], [W], [np.full(len(F), "body", "U8")], [c], [MAN]
        at = len(p)

        def add(x, f, weights, name, colour_, where):
            nonlocal at
            P.append(x)
            f = np.asarray(f)
            Q.append(np.concatenate([f, f[:, 2:3]], 1) + at if f.shape[1] == 3 else f + at)
            w.append(weights)
            stuff.append(np.full(len(f), name, "U8"))
            col.append(np.broadcast_to(colour_, x.shape))
            rest.append(where)
            at += len(x)
        for x, f, ww, use in cloths(kind, p):
            add(x, f, ww, "cloth", (1., 1, 1), MAN[use])
        dy = .4 if kind in ("young", "crone") else 0
        if kind != "crone":
            above = (m.W[teeth][:, HEAD] > .5)[:, None]
            add(neutral[teeth] * A(.94, 1, 1) + A(0, 1.5 + dy, 0) - above * A(0, 0, .9), tf, m.W[teeth], "teeth", (.34, .27, .17), neutral[teeth])
        u, v = np.meshgrid(np.linspace(0, 2 * np.pi, 13)[:-1], np.linspace(0, np.pi, 8))
        ball = np.stack([np.sin(v) * np.cos(u), np.sin(v) * np.sin(u), np.cos(v)], -1).reshape(-1, 3)
        bf = [(i * 12 + j, i * 12 + (j + 1) % 12, i * 12 + 12 + (j + 1) % 12, i * 12 + 12 + j) for i in range(7) for j in range(12)]
        we = np.zeros((len(ball), len(NAMES)), np.float32)
        we[:, HEAD] = 1
        back = dict(heavy=1.0, young=1.0, crone=1.5, drowned=.7)[kind]
        for s in (1, -1):
            add(ball * 1.24 + A(3.3 * s, -11.6 + back, 157.4), bf, we, "eyes", (.42, .42, .36), ball + A(3.3 * s, -11.6, 157.4))
        out[kind] = dict(corners=np.concatenate(P), faces=np.concatenate(Q), weights=np.concatenate(w).astype(np.float32), stuff=np.concatenate(stuff), colour=np.concatenate(col), rest=np.concatenate(rest), roots=roots(kind, p), hurt=hurt)
        print(kind, len(out[kind]["corners"]), len(out[kind]["faces"]), {str(k): int((out[kind]["stuff"] == k).sum()) for k in np.unique(out[kind]["stuff"])}, "open flesh", round(100 * (hurt > .5).mean(), 1), "of 100")
    pickle.dump(out, open("C:/od1_shots/boss/five.pickle", "wb"))


def posed(dead, G, at):
    """The corners of one of the five after its bones are turned."""
    x = np.zeros_like(dead["corners"])
    for b, n in enumerate(NAMES):
        w = dead["weights"][:, b]
        k = w > 0
        if k.any():
            x[k] += w[k, None] * ((dead["corners"][k] - S[n]) @ G[n].T + at[n])
    return x


if __name__ == "__main__":
    make()
