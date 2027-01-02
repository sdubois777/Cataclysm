"""Pictures without Blender: every corner of a dense mesh as a small dot, lit from the upper left, with a depth buffer."""
import numpy as np
from PIL import Image


def unit(a):
    return a / np.maximum(np.linalg.norm(a, axis=-1, keepdims=True), 1e-12)


def fan(f, c):
    """Triangles of a mesh given as corners of loops and number of corners of each face."""
    s = np.concatenate([[0], np.cumsum(c)[:-1]])
    out = []
    for k in range(1, int(c.max()) - 1):
        w = c > k + 1
        out.append(np.stack([f[s[w]], f[s[w] + k], f[s[w] + k + 1]], 1))
    return np.concatenate(out)


def normals(v, t):
    n = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
    out = np.stack([np.bincount(t.ravel(), np.repeat(n[:, i], 3), len(v)) for i in range(3)], 1)
    return unit(out)


def picture(parts, cam, mid, wide, size=700, sun=(-.55, -.45, .7), shade=True):
    """parts: (corners, triangles, grey). cam points from the thing to the camera."""
    cam = unit(np.array(cam, float))
    right = unit(np.cross((0, 0, 1.), cam))
    up = np.cross(cam, right)
    s = size / wide
    deep = np.full(size * size, -1e9)
    pic = np.full(size * size, 38.)
    for v, t, g in parts:
        n = normals(v, t)
        edge = max(np.linalg.norm(v[t[:, 0]] - v[t[:, 1]], axis=1).mean() * s, 1)
        m = int(min(np.ceil(edge) + 1, 7))
        g = np.broadcast_to(np.asarray(g, float), len(v))
        P, N, T = [], [], []
        for i in range(m + 1):
            for k in range(m + 1 - i):
                w = np.array([i, k, m - i - k]) / m
                P.append((v[t] * w[None, :, None]).sum(1))
                N.append((n[t] * w[None, :, None]).sum(1))
                T.append((g[t] * w[None]).sum(1))
        P, N, T = np.concatenate(P), unit(np.concatenate(N)), np.concatenate(T)
        x = ((P - mid) @ right * s + size / 2).astype(int)
        y = (size / 2 - (P - mid) @ up * s).astype(int)
        z = P @ cam
        ok = (x >= 0) & (x < size) & (y >= 0) & (y < size)
        k, z, N, T = (y * size + x)[ok], z[ok], N[ok], T[ok]
        o = np.argsort(z)
        k, z, N, T = k[o], z[o], N[o], T[o]
        last = np.full(size * size, -1)
        last[k] = np.arange(len(k))
        hit = np.nonzero(last >= 0)[0]
        i = last[hit]
        w = z[i] > deep[hit]
        hit, i = hit[w], i[w]
        deep[hit] = z[i]
        L = np.clip(N[i] @ unit(np.array(sun, float)), 0, 1) * .8 + .12 + .12 * np.clip(N[i] @ cam, 0, 1)
        pic[hit] = 255 * np.clip(L * T[i], 0, 1) ** .8
    d = deep.reshape(size, size)
    if shade:                                                                        # hollows darker than their surroundings
        dark = np.zeros((size, size))
        n = 0
        for r in (4, 9, 18):
            for a in np.arange(8) * np.pi / 4:
                q = np.roll(d, (int(r * np.sin(a)), int(r * np.cos(a))), (0, 1))
                dark += np.clip((q - d) * s / r - .3, 0, 1.2)
                n += 1
        pic = pic.reshape(size, size) * (1 - np.clip(dark / n * 1.1, 0, .85))
    return Image.fromarray(np.clip(pic.reshape(size, size), 0, 255).astype("uint8"))


def row(pictures):
    out = Image.new("L", (sum(p.width for p in pictures), max(p.height for p in pictures)))
    x = 0
    for p in pictures:
        out.paste(p, (x, 0))
        x += p.width
    return out
