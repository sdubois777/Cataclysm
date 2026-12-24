"""Shapes as distance fields, in numpy only, so that a model comes out of a script the same way each time.

A `Field` is a box of samples holding the distance to the surface, in centimetres, negative inside. Shapes are joined to it
with a soft edge of a chosen width, or cut out of it. Each shape is worked out only inside its own box, so a body of a
hundred shapes takes seconds. Blender's `openvdb` turns the finished field into a surface (see `blender_kit.py`).

Every shape can name the bone it hangs on. `bone_weights` turns those names into the share each bone has in each point of
the surface, so a body made from nothing follows a skeleton without a single weight painted by hand.
"""

from __future__ import annotations

import numpy as np

FAR = 9.0
# How far from its surface a shape still has to be worked out: wider than the widest soft edge used.


def _rotation(euler_degrees) -> np.ndarray:
    x, y, z = np.radians(euler_degrees)
    cx, sx, cy, sy, cz, sz = np.cos(x), np.sin(x), np.cos(y), np.sin(y), np.cos(z), np.sin(z)
    about_x = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
    about_y = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    about_z = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
    return about_z @ about_y @ about_x


class Cone:
    """A round cone from `a` to `b`, `ra` thick at one end and `rb` at the other."""

    def __init__(self, a, b, ra, rb):
        self.a, self.b, self.ra, self.rb = np.array(a, float), np.array(b, float), float(ra), float(rb)

    def box(self):
        r = max(self.ra, self.rb)
        return np.minimum(self.a, self.b) - r, np.maximum(self.a, self.b) + r

    def __call__(self, p):
        line = self.b - self.a
        t = np.clip(((p - self.a) @ line) / max(line @ line, 1e-9), 0, 1)
        gap = p - self.a - t[..., None] * line
        return np.sqrt((gap * gap).sum(-1)) - (self.ra + (self.rb - self.ra) * t)


class Ball:
    """An egg shape: `radii` along its own three axes, turned by `turn` degrees about x, y and z."""

    def __init__(self, centre, radii, turn=(0, 0, 0)):
        self.c = np.array(centre, float)
        self.r = np.array(radii if np.ndim(radii) else (radii,) * 3, float)
        self.m = _rotation(turn)

    def box(self):
        reach = np.abs(self.m) @ self.r
        return self.c - reach, self.c + reach

    def __call__(self, p):
        q = (p - self.c) @ self.m
        k0 = np.sqrt(((q / self.r) ** 2).sum(-1))
        k1 = np.sqrt(((q / self.r**2) ** 2).sum(-1))
        return np.where(k1 > 1e-9, k0 * (k0 - 1.0) / np.maximum(k1, 1e-9), -self.r.min())


class Tube:
    """Round cones through a row of points, `radii` thick at each of them."""

    def __init__(self, points, radii):
        self.p = np.array(points, float)
        self.r = np.broadcast_to(np.array(radii, float), (len(self.p),))
        self.parts = [Cone(self.p[i], self.p[i + 1], self.r[i], self.r[i + 1]) for i in range(len(self.p) - 1)]

    def box(self):
        return self.p.min(0) - self.r.max(), self.p.max(0) + self.r.max()

    def __call__(self, p):
        out = self.parts[0](p)
        for part in self.parts[1:]:
            np.minimum(out, part(p), out=out)
        return out


class Field:
    def __init__(self, low, high, step, far=FAR):
        """`far` is the furthest distance it keeps, and has to be more than half the widest `soft` two shapes are joined with."""
        self.low, self.step, self.far = np.array(low, float), float(step), float(far)
        self.size = np.ceil((np.array(high, float) - self.low) / step).astype(int) + 1
        self.d = np.full(self.size, self.far, np.float32)
        self.hung: list[tuple[object, str]] = []

    def _part(self, shape, reach):
        low, high = shape.box()
        first = np.clip(np.floor((low - reach - self.low) / self.step).astype(int), 0, self.size - 1)
        last = np.clip(np.ceil((high + reach - self.low) / self.step).astype(int) + 1, 1, self.size)
        cut = tuple(slice(a, b) for a, b in zip(first, last, strict=True))
        axes = [self.low[i] + self.step * np.arange(first[i], last[i]) for i in range(3)]
        return cut, np.stack(np.meshgrid(*axes, indexing="ij"), -1)

    def add(self, shape, soft=2.0, bone=None):
        """Join a shape; the two surfaces run into each other over about `soft` centimetres."""
        cut, p = self._part(shape, soft + 3 * self.step)
        a, b = self.d[cut], shape(p)
        h = np.maximum(soft - np.abs(a - b), 0.0) / max(soft, 1e-6)
        self.d[cut] = np.minimum(np.minimum(a, b) - h * h * soft * 0.25, self.far)
        if bone:
            self.hung.append((shape, bone))
        return self

    def cut(self, shape, soft=1.0):
        """Take a shape away."""
        part, p = self._part(shape, soft + 3 * self.step)
        a, b = self.d[part], -shape(p)
        h = np.maximum(soft - np.abs(a - b), 0.0) / max(soft, 1e-6)
        self.d[part] = np.maximum(a, b) + h * h * soft * 0.25
        return self

    def at(self, points):
        """The distance at any points, between the samples in a straight line."""
        q = (np.asarray(points, float) - self.low) / self.step
        q = np.clip(q, 0, self.size - 1.001)
        i = q.astype(int)
        f = q - i
        out = 0.0
        for corner in range(8):
            o = np.array([corner & 1, corner >> 1 & 1, corner >> 2 & 1])
            weight = np.prod(np.where(o, f, 1 - f), -1)
            out = out + weight * self.d[tuple((i + o).reshape(-1, 3).T)].reshape(weight.shape)
        return out

    def slope(self, points):
        """The direction away from the surface."""
        e = self.step
        points = np.asarray(points, float)
        g = np.stack([self.at(points + e * u) - self.at(points - e * u) for u in np.eye(3)], -1)
        return g / np.maximum(np.linalg.norm(g, axis=-1, keepdims=True), 1e-9)

    def hit(self, start, towards, reach=200.0):
        """Walk from `start` in a direction until the surface; the point there and the direction away from it."""
        p, u = np.array(start, float), np.array(towards, float)
        u /= np.linalg.norm(u)
        gone = 0.0
        while gone < reach:
            d = float(self.at(p[None])[0])
            if d < 0.02:
                return p, self.slope(p[None])[0]
            go = max(min(d * 0.7, self.far * 0.5), 0.05)
            p, gone = p + u * go, gone + go
        raise ValueError(f"no surface from {start} towards {towards}")

    def shade(self, points, normals, steps=(1.5, 3.0, 6.0)):
        """How open each point is, 1 in the open and 0 in a deep fold."""
        out = np.zeros(len(points))
        for h in steps:
            out += np.clip(self.at(points + normals * h) / h, 0, 1)
        return out / len(steps)


def bone_weights(hung, points, soft=2.5, most=4):
    """Names of the bones and, for each point, the share of each: from the distance to every shape that names a bone."""
    names = sorted({bone for _, bone in hung})
    near = np.full((len(points), len(names)), 1e3)
    for shape, bone in hung:
        k = names.index(bone)
        near[:, k] = np.minimum(near[:, k], shape(points))
    share = np.exp(-(near - near.min(1, keepdims=True)) / soft)
    return names, keep_most(share, most)


def keep_most(share, most=4):
    """The `most` largest shares of each row, adding up to 1."""
    if share.shape[1] > most:
        limit = np.partition(share, -most, axis=1)[:, -most][:, None]
        share = np.where(share >= limit, share, 0.0)
    share = np.where(share < 0.01, 0.0, share)
    return share / share.sum(1, keepdims=True)


def noise(points, size, seed=0):
    """Smooth noise between -1 and 1 whose lumps are about `size` centimetres wide; the same for the same seed."""
    q = np.asarray(points, float) / size
    i = np.floor(q).astype(np.int64)
    f = q - i
    f = f * f * f * (f * (f * 6 - 15) + 10)
    out = np.zeros(q.shape[:-1])
    for corner in range(8):
        o = np.array([corner & 1, corner >> 1 & 1, corner >> 2 & 1])
        k = i + o
        h = (k[..., 0] * 374761393 + k[..., 1] * 668265263 + k[..., 2] * 2147483647 + seed * 1274126177) & 0xFFFFFFFF
        h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
        value = ((h ^ (h >> 16)) & 0xFFFF) / 32767.5 - 1.0
        out += np.prod(np.where(o, f, 1 - f), -1) * value
    return out


def ridges(points, size, seed=0, layers=3):
    """Noise with sharp crests, between 0 and 1: wrinkles, veins, cracked stone."""
    out, strength, whole = 0.0, 1.0, 0.0
    for layer in range(layers):
        out = out + strength * (1 - np.abs(noise(points, size / 2**layer, seed + 17 * layer))) ** 2
        whole += strength
        strength *= 0.5
    return out / whole


def shards(points, size, seed=0):
    """Space broken into flat-sided pieces about `size` centimetres wide, each with a face of its own.

    Answers how far each point's face stands out, between about -1 and 1, and how far the point is from the next piece, in
    centimetres. The borders between pieces are straight, as cracks in stone are.
    """
    q = np.asarray(points, float) / size
    home = np.floor(q).astype(np.int64)
    near, second = np.full(len(q), 9e9), np.full(len(q), 9e9)
    face = np.zeros(len(q))
    for corner in range(27):
        cell = home + np.array([corner % 3, corner // 3 % 3, corner // 9]) - 1
        h = (cell[:, 0] * 374761393 + cell[:, 1] * 668265263 + cell[:, 2] * 2147483647 + seed * 1274126177) & 0xFFFFFFFF
        luck = []
        for _ in range(7):
            h = ((h ^ (h >> 13)) * 1274126177 + 12345) & 0xFFFFFFFF
            luck.append(((h ^ (h >> 16)) & 0xFFFF) / 65535.0)
        luck = np.stack(luck, 1)
        gap = q - cell - 0.1 - 0.8 * luck[:, :3]
        far = np.sqrt((gap * gap).sum(1))
        first = far < near
        second = np.where(first, near, np.minimum(second, far))
        face = np.where(first, (luck[:, 3] - 0.5) * 1.1 + (gap * (luck[:, 4:] - 0.5) * 2.0).sum(1), face)
        near = np.where(first, far, near)
    return face, (second - near) * size * 0.5


def sides_for(radius, off=0.2):
    """How many sides a round thing needs so that no edge is further than `off` centimetres from the true circle: 2 mm are half a dot on the screen at 5 m."""
    return max(5, int(np.ceil(np.pi / np.arccos(1 - off / max(radius, off)) - 1e-9)))


def spline(points, count):
    """`count` points on a smooth line through the given ones (Catmull-Rom)."""
    p = np.array(points, float)
    p = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]])
    out = []
    for t in np.linspace(0, len(p) - 3 - 1e-9, count):
        i, f = int(t), t - int(t)
        a, b, c, d = p[i : i + 4]
        out.append(0.5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f**2 + (3 * b - a - 3 * c + d) * f**3))
    return np.array(out)


def tube_mesh(points, radii, sides=8, squash=1.0):
    """A tube through the points as corner points and four-sided faces, closed at both ends with a point."""
    p = np.array(points, float)
    radii = np.broadcast_to(np.array(radii, float), (len(p),))
    along = np.gradient(p, axis=0)
    along /= np.maximum(np.linalg.norm(along, axis=1, keepdims=True), 1e-9)
    up = np.array([0.0, 0.0, 1.0]) if abs(along[0][2]) < 0.9 else np.array([1.0, 0.0, 0.0])
    corners, where = [], []
    for i in range(len(p)):
        up = up - along[i] * (up @ along[i])
        up /= np.linalg.norm(up)
        side = np.cross(along[i], up)
        turn = np.linspace(0, 2 * np.pi, sides, endpoint=False)
        corners.append(p[i] + radii[i] * (np.cos(turn)[:, None] * side + squash * np.sin(turn)[:, None] * up))
        where += [i / (len(p) - 1)] * sides
    n = len(p)
    corners = np.vstack([*corners, p[0] - along[0] * radii[0] * 0.5, p[-1] + along[-1] * radii[-1]])
    where += [0.0, 1.0]
    faces = []
    for i in range(n - 1):
        for j in range(sides):
            k = (j + 1) % sides
            faces.append((i * sides + j, i * sides + k, (i + 1) * sides + k, (i + 1) * sides + j))
    for j in range(sides):
        k = (j + 1) % sides
        faces.append((n * sides, k, j))
        faces.append((n * sides + 1, (n - 1) * sides + j, (n - 1) * sides + k))
    return corners, faces, np.array(where)
