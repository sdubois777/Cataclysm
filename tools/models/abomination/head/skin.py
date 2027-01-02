"""python head/skin.py   colours of the giant's own head, sewn from the skins of many dead, and the wet hair at its back.   writes head/skin.npz and head/skin.png (a rough look, not a render)"""
import pickle, sys
sys.dont_write_bytecode = True
sys.path[:0] = ["head", "."]
import numpy as np
from PIL import Image
import place
from dots import normals, picture, unit
from shape import noise
A = lambda *k: np.array(k, float)
ease = lambda x, a, b: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
h = np.load("head/head.npz")
v, quads, raw, groove, inner = (h[k] for k in ("flesh", "quads", "raw", "groove", "inner"))
rng = np.random.default_rng(77)
patchy = lambda p, r, seed, a, b: np.clip((noise(p, r, seed) + .5 * noise(p, r / 3, seed + 1) - a) / (b - a), 0, 1)

# ------------------------------------------------------------------ which piece of skin each place belongs to: grown from single places, stopped by the seams
SEED = [(-2, -14, 41), (3, -13, 40), (-3.5, -14, 31), (4.5, -11, 27), (0, 6, 36), (-5.5, -6, 25), (6.5, -4, 36), (-6.5, -3, 38)]
TONE = [A(.430, .400, .310), A(.355, .395, .310), A(.425, .385, .325), A(.375, .390, .385), A(.350, .365, .295), A(.415, .385, .290), A(.365, .380, .375), A(.360, .385, .300)]      # yellow, greenish, pale blue: different dead
use = np.unique(quads)
label = np.full(len(v), -1)
for i, s in enumerate(SEED):
    label[use[((raw[use] - s) ** 2).sum(1).argmin()]] = i
e = np.concatenate([quads[:, [0, 1]], quads[:, [1, 2]], quads[:, [2, 3]], quads[:, [3, 0]]])
e = e[(groove[e] > .75).all(1)]
for _ in range(900):
    a, b = label[e[:, 0]], label[e[:, 1]]
    to, back = (a >= 0) & (b < 0), (b >= 0) & (a < 0)
    if not to.any() and not back.any():
        break
    label[e[to, 1]], label[e[back, 0]] = a[to], b[back]
print("pieces, of 100:", np.round(100 * np.bincount(label[use] + 1, minlength=9) / len(use), 1))
tone = np.where(label[:, None] >= 0, np.array(TONE)[label], .36)
n_all = np.concatenate([quads[:, [0, 1]], quads[:, [1, 2]]])
n_all = n_all[(groove[n_all] > .9).all(1)]
for _ in range(60):                                                                  # where no seam lies between two pieces the colours run into each other
    s, m = np.zeros_like(tone), np.zeros(len(v))
    for x, y in ((0, 1), (1, 0)):
        m += np.bincount(n_all[:, x], minlength=len(v))
        for c in range(3):
            s[:, c] += np.bincount(n_all[:, x], tone[n_all[:, y], c], len(v))
    w = m > 0
    tone[w] = .4 * tone[w] + .6 * s[w] / m[w, None]

# ------------------------------------------------------------------ age, dirt, blood
mix = lambda t, c, a: t * (1 - a[:, None]) + A(*c) * a[:, None]
tone *= (1 + .10 * noise(v, 7, 61, 3) + .05 * noise(v, 1.6, 62))[:, None]
tone = tone * (1 - (.34 * patchy(v, 13, 63, .15, .6))[:, None] * (1 - A(.82, .66, .70)))      # livid spots
tone = mix(tone, (.110, .088, .062), .50 * patchy(v, 10, 65, .25, .80) * ease(groove, 1.5, 6))                       # soil
v_ = (29.0 - raw[:, 2]) / 10.1
off = np.hypot((np.abs(raw[:, 0] + 1.25 * np.clip(v_, 0, 1)) / 2.6), np.abs(v_ - .5) * 1.9) - 1      # nought at the lips
run = noise(raw * A(1, 1, .16), 1.1, 67, 2)                                                    # it ran down from the mouth
front = ease(-raw[:, 1], 5, 8)
blood = np.clip(1.15 - off * 2.6 + .9 * run, 0, 1) * front * (off > -.4)
blood = np.maximum(blood, np.clip(ease(raw[:, 2], 22, 19) * (.55 + 1.5 * run), 0, 1) * front * ease(np.abs(raw[:, 0] + 1.2), 4.4, 2.6))
blood = np.maximum(blood, np.clip(1.05 - groove / 2.6 + .5 * noise(v, 3.2, 69), 0, 1) * .92 * ease(noise(v, 15, 73), .22, .42))      # at a few of the stitches only
tone = mix(tone, (.052, .020, .014), .90 * blood)
gum = ease(inner, .80, .45)
tone = mix(tone, (.060, .026, .020), .85 * gum) * inner[:, None]


def bone(p, seed):
    return np.clip(mix(np.broadcast_to(A(.265, .218, .150), p.shape) * (1 + .12 * noise(p, 4, seed, 3))[:, None], (.075, .052, .034), .72 * patchy(p, 6, seed + 3, -.05, .5)), .02, .4)


def under(c, p, colour, a, b):
    """Bone that comes through at the back of the head or beside the neck looks like the dried skin round it."""
    return mix(c, colour, ease(p[:, 1], a, b))


def old_teeth(p):
    c = np.broadcast_to(A(.215, .160, .088), p.shape) * (1 + .22 * noise(p, 5.5, 81))[:, None]
    return mix(c, (.085, .048, .024), .70 * patchy(p, 2.6, 83, -.1, .55))


# ------------------------------------------------------------------ wet hair of many dead, from the back of the head only
t3 = np.concatenate([quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]])
n = normals(v, t3)
back = use[(raw[use, 1] > 1.2) & (raw[use, 2] > 28.5) & (raw[use, 2] < 42) & (groove[use] > 1.2) & (noise(v[use], 15, 91) > -.12)]
root = rng.choice(back, 330, replace=False)
world, out_ = place.world(v), n @ place.TURN.T
q = pickle.load(open("stand_parts.pickle", "rb"))
lo, hi = world[root].min(0) - A(35, 25, 75), world[root].max(0) + A(35, 45, 10)
P, Q = [world[use[::14]]], [out_[use[::14]]]
for p in q["parts"]:
    c = p["corners"]
    near = ((c > lo) & (c < hi)).all(1)
    if near.sum() > 20:
        f = p["faces"]
        m = normals(c, np.concatenate([f[:, [0, 1, 2]], f[:, [0, 2, 3]]]))
        j = np.flatnonzero(near)[::5]
        P.append(c[j])
        Q.append(m[j])
P, Q = np.concatenate(P).astype("f4"), np.concatenate(Q).astype("f4")
STEP, MANY = 3.0, 20
x, go = world[root] + out_[root] * .3, unit(out_[root] + .5 * rng.normal(size=(len(root), 3)))
line = [x]
for _ in range(MANY - 1):
    pull = A(0, 0, -1) + .16 * np.stack([noise(x + s, 9, 95 + i) for i, s in enumerate((0, 40, 80))], 1)
    mates = np.stack([x[((x - y) ** 2).sum(1) < 49].mean(0) - y for y in x])                    # wet strands stick together
    go = unit(go * .55 + pull * .55 + mates * .05)
    x = x + go * STEP
    for _i in range(3):
        d = ((x[:, None].astype("f4") - P[None]) ** 2).sum(-1)
        j = d.argmin(1)
        gap = ((x - P[j]) * Q[j]).sum(1)
        w = (d[np.arange(len(x)), j] < 64) & (gap < .55)
        x[w] += Q[j][w] * (.55 - gap[w])[:, None]
    go = unit(x - line[-1])
    line.append(x)
line = np.stack(line)
end = rng.integers(9, MANY, len(root))
wide = rng.uniform(.45, 1.0, len(root))
f_, c_ = [], []
for s in range(len(root)):
    l = line[:end[s] + 1, s]
    al = unit(np.gradient(l, axis=0))
    fl = unit(np.cross(al, out_[root[s]] + .3 * rng.normal(size=3)))
    th = np.cross(al, fl)
    r = (wide[s] * (1 - (np.arange(len(l)) / (len(l) - 1)) ** 1.6 * .85))[:, None]
    ring = np.stack([l + fl * r, l + th * r * .45, l - fl * r, l - th * r * .45], 1).reshape(-1, 3)
    o = sum(map(len, c_))
    c_.append(ring)
    f_ += [(o + i * 4 + c, o + i * 4 + (c + 1) % 4, o + i * 4 + 4 + (c + 1) % 4, o + i * 4 + 4 + c) for i in range(len(l) - 1) for c in range(4)]
hair, hair_q = np.concatenate(c_), np.array(f_)
shade = np.repeat(np.array([(.040, .032, .026), (.030, .026, .023), (.052, .040, .028), (.120, .112, .100)])[rng.choice(4, len(root), p=[.4, .3, .2, .1])], [len(c) for c in c_], 0)
np.savez_compressed("head/skin.npz", flesh=np.maximum(tone * .92, .006) / (1 + (tone @ A(.25, .60, .15) * .92 / .40)[:, None] ** 4) ** .25, skull=under(bone(h["skull"], 71), h["skull"], (.235, .215, .170), -12, -2), jaw=under(bone(h["jaw"], 75), h["jaw"], (.095, .062, .045), -22, -12), teeth=old_teeth(h["teeth"]), cord=np.full(h["cord"].shape, 1.) * A(.011, .010, .009), hair=hair, hair_q=hair_q, hair_c=shade)
lum = tone @ A(.21, .72, .07)
clean = use[(blood[use] < .1) & (inner[use] > .95)]
print("skin without blood", lum[clean].mean().round(3), "the darkest tenth", np.quantile(lum[clean], .1).round(3), "blood, share of 100", round(100 * float((blood[use] > .5).mean()), 1), "strands", len(root), "longest hanging", round(float((line[0, :, 2] - line[end, np.arange(len(root)), 2]).max())), "cm")
if __name__ == "__main__":
    s = np.load("head/skin.npz")
    tri = lambda f: np.concatenate([f[:, [0, 1, 2]], f[:, [0, 2, 3]]])
    views = []
    for cam in ((0, -.78 * 1 / 1, .62), (0, -1, 0), (.75, .75, .3)):
        rows = []
        for c in range(3):
            g = lambda k, c=c: (s[k][:, c] / .36) ** .8 if k != "hair" else (s["hair_c"][:, c] / .36) ** .8
            parts = [(place.world(h["flesh"]), t3, g("flesh")), (place.world(h["skull"]), h["skull_t"], g("skull")), (place.world(h["jaw"]), h["jaw_t"], g("jaw")), (place.world(h["teeth"]), h["teeth_t"], g("teeth")), (place.world(h["cord"]), tri(h["cord_q"]), g("cord")), (s["hair"], tri(s["hair_q"]), g("hair"))]
            rows.append(picture(parts, cam, place.AT, 150, 820))
        views.append(np.stack([np.array(p) for p in rows], -1))
    Image.fromarray(np.concatenate(views, 1)).save("head/skin.png")
