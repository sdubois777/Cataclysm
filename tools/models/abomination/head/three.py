"""Three grey pictures without Blender (every face as many small dots, with a light from the upper left, cast shadow and darkened hollows)."""
import pickle, sys
sys.dont_write_bytecode = True
sys.path[:0] = ["head", "."]
import numpy as np
from PIL import Image, ImageDraw, ImageFont
import place
from dots import unit
A = lambda *k: np.array(k, float)
q = pickle.load(open("stand_parts.pickle", "rb"))
h = np.load("head/head.npz")
P, N, C = [], [], []


def put(v, f, tone, step):
    t = v[f]
    if t.shape[1] == 3:
        t = np.concatenate([t, t[:, 2:]], 1)
    n = np.cross(t[:, 2] - t[:, 0], t[:, 3] - t[:, 1])
    ok = np.linalg.norm(n, axis=1) > 1e-9
    m = np.stack([np.bincount(f.ravel(), np.repeat(n[:, i], f.shape[1]), len(v)) for i in range(3)], 1)
    m = unit(m)[f]
    if m.shape[1] == 3:
        m = np.concatenate([m, m[:, 2:]], 1)
    t, m = t[ok], m[ok]
    big = max(int(np.ceil(np.percentile(np.linalg.norm(t[:, 0] - t[:, 2], axis=1), 90) / step)), 1)
    for a in (np.arange(big) + .5) / big:
        for b in (np.arange(big) + .5) / big:
            w = A((1 - a) * (1 - b), a * (1 - b), a * b, (1 - a) * b)[None, :, None]
            P.append((t * w).sum(1).astype(np.float32))
            N.append((m * w).sum(1).astype(np.float32))
            C.append(np.full(len(t), tone, np.float32) if np.ndim(tone) == 0 else tone[f][ok].mean(1).astype(np.float32))


for r in q["parts"]:
    f = r["faces"]
    soft = np.isin(r["stuff"], ("cloth", "linen", "rope"))
    for part_, tone in ((~soft, .62), (soft, .48)):
        if part_.any():
            put(r["corners"], f[part_], tone * r["dark"], .6)
for r in q["laid"]:
    put(r["corners"], r["faces"], .48 * r.get("tone", 1.0) if r["stuff"] == "cloth" else .25, .7)
for part, face, tone in (("flesh", "quads", .80 * h["inner"]), ("skull", "skull_t", .62), ("jaw", "jaw_t", .62), ("teeth", "teeth_t", 1.0), ("cord", "cord_q", .22)):
    put(place.world(h[part]), h[face], tone, .5)
P, N, C = np.concatenate(P), unit(np.concatenate(N)), np.concatenate(C)
print("dots", len(P), flush=True)
sun = unit(A(-.50, -.42, .76))


def deepest(cam, up, mid, s, W, H, p):
    right = unit(np.cross(up, cam))
    up = np.cross(cam, right)
    x, y, z = ((p - mid) @ right * s + W / 2).astype(int), (H / 2 - (p - mid) @ up * s).astype(int), (p @ cam).astype(np.float32)
    ok = (x >= 0) & (x < W) & (y >= 0) & (y < H)
    return y * W + x, z, ok


def view(cam, mid, wide, W, H, floor=True):
    p, n, c = P, N, C
    k, z, ok = deepest(cam, A(0, 0, 1), mid, W / wide, W, H, p)
    d = np.full(W * H, -1e9, np.float32)
    np.maximum.at(d, k[ok], z[ok])
    d = d.reshape(H, W)
    for _ in range(max(int(np.ceil(.45 * W / wide)), 1)):                                # a dot covers its neighbours too
        e = np.pad(d, 1, constant_values=-1e9)
        d = np.max([e[1:-1, 1:-1], e[:-2, 1:-1], e[2:, 1:-1], e[1:-1, :-2], e[1:-1, 2:]], 0)
    d = d.ravel()
    pic, w = np.zeros(W * H), np.zeros(W * H)
    front = ok.copy()
    front[ok] = z[ok] > d[k[ok]] - .9
    k, p, n, c, z = k[front], p[front], n[front], c[front], z[front]
    ks, zs, oks = deepest(sun, A(0, 0, 1), A(0, 0, 230), 1400 / 900, 1400, 1400, P)     # its own shadow
    ds = np.full(1400 * 1400, -1e9, np.float32)
    np.maximum.at(ds, ks[oks], zs[oks])
    k2, z2, ok2 = deepest(sun, A(0, 0, 1), A(0, 0, 230), 1400 / 900, 1400, 1400, p)
    lit = np.where(ok2, z2 > ds[np.clip(k2, 0, 1400 * 1400 - 1)] - 4.5, True)
    n = np.where((n @ cam < 0)[:, None], -n, n)
    L = c * (.10 + .16 * np.clip(n[:, 2] * .5 + .5, 0, 1) + .10 * np.clip(n @ cam, 0, 1) + .80 * np.clip(n @ sun, 0, 1) * lit)
    np.add.at(pic, k, L)
    np.add.at(w, k, 1)
    pic = np.where(w > 0, pic / np.maximum(w, 1), 0).reshape(H, W)
    w = (w > 0).reshape(H, W).astype(float)
    d = d.reshape(H, W)
    for _ in range(max(int(np.ceil(.8 * W / wide)), 1)):                                 # the few points between dots take the mean of their neighbours
        a = sum(np.roll(pic * w, r, (0, 1)) for r in ((0, 1), (0, -1), (1, 0), (-1, 0)))
        b = sum(np.roll(w, r, (0, 1)) for r in ((0, 1), (0, -1), (1, 0), (-1, 0)))
        go = (w == 0) & (b > 0) & (d > -1e8)
        pic, w = np.where(go, a / np.maximum(b, 1), pic), np.where(go, 1.0, w)
    pic = np.where(w > 0, pic, .10)
    d = np.where(d > -1e8, d, d[d > -1e8].min())
    s = W / wide
    dark, m = np.zeros((H, W)), 0
    for r in (2, 5, 11, 22):
        rr = max(r * s, 1.5)
        for a in np.arange(10) * np.pi / 5 + r:
            v = np.roll(d, (int(round(rr * np.sin(a))), int(round(rr * np.cos(a)))), (0, 1))
            dark += np.clip((v - d) / r - .15, 0, 1.0)
            m += 1
    pic = pic * (1 - np.clip(dark / m * 1.5, 0, .9))
    return Image.fromarray((255 * np.clip(pic, 0, 1) ** .62).astype("uint8"))


font = ImageFont.truetype("arial.ttf", 26)
fight = unit(A(0, -.62, .78))
big = 2
one = view(fight, A(0, -20, 215), 1400 / .655, 1400 * big, 800 * big).resize((1400, 800), Image.LANCZOS)
two = view(fight, A(0, -20, 370), 330, 1400, 900)
four = view(unit(A(-60, 900, 180)), A(0, 0, 262), 660, 1400, 1100); four.save("head/back.jpg")
three = view(unit(A(0, -900, 150)), A(0, 0, 262), 660, 1400 * 2, 1100 * 2).resize((1400, 1100), Image.LANCZOS)
sheet = Image.new("L", (1400, 800 + 900 + 1100 + 3 * 44), 20)
y = 0
for pic, text in ((one, "1  the fight's camera, the giant in the size he has on a 2560 wide screen"), (two, "2  the same, enlarged 6.5 times"), (three, "3  the front, camera at 4.2 m")):
    ImageDraw.Draw(sheet).text((14, y + 8), text, 235, font)
    sheet.paste(pic, (0, y + 44))
    y += 44 + pic.height
sheet.save("head/three.jpg", quality=90)
s = one.crop((700 - 240, 200, 700 + 240, 590))                                      # as small as 60 dots high
s.resize((74, 60), Image.LANCZOS).resize((740, 600), Image.NEAREST).save("head/sixty.png")
