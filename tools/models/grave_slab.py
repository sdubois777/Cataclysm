"""The slab of stone that the Barrow Guard carries on his arm and that lies on the graves: his own body and his own pictures, and how it breaks into ten.

`grave_slab.npz` holds what the session that built him gave out on 2026-12-23: 702 corners, 1,400 triangles, and his pictures seen straight onto its face and its
underside. Here the slab lies on its back: x runs along it toward its head, y to the reader's left, z up, its zero in the middle of its underside, in centimetres.
Numbers only: no Blender and no pictures are needed, so that a test can look at the pieces.
"""

from __future__ import annotations

import functools
import pathlib

import numpy as np
from field import noise

#: How long, how wide and how thick it is.
LONG, WIDE, THICK = 85.5, 65.6, 7.76
#: So large is one laid picture, and so many pixels it has for a centimetre.
SEEN, PIXELS = (88.0, 68.0), 5
#: On the shared set its face begins here, in centimetres from the left, and its underside there.
FIRST, UNDER_AT = 1.0, 91.0
#: The ten pieces have their middles here, along the slab and across it: small ones where the heels struck, large ones round them.
MIDDLES = ((-2, -2), (11, 8), (7, -13), (-15, -10), (30, -1), (25, -23), (23, 23), (-29, -24), (-22, 1), (-3, -27))


@functools.cache
def stored():
    with np.load(pathlib.Path(__file__).with_name("grave_slab.npz")) as file:
        return {name: file[name] for name in file.files}


def picture(name, x, y):
    """Colour (3), slope along x and y (2), roughness and openness (2) of the `face` or the `under` side at places of the slab, each 0 to 1. The slope: 0.5 is none."""
    pixels = stored()[name].astype(float) / 255
    high, wide = pixels.shape[:2]
    col = np.clip((np.asarray(x) + SEEN[0] / 2) * PIXELS - 0.5, 0, wide - 1.001)
    row = np.clip((np.asarray(y) * (1 if name == "face" else -1) + SEEN[1] / 2) * PIXELS - 0.5, 0, high - 1.001)
    i, j = col.astype(int), row.astype(int)
    s, t = (col - i)[..., None], (row - j)[..., None]
    return (pixels[j, i] * (1 - s) + pixels[j, i + 1] * s) * (1 - t) + (pixels[j + 1, i] * (1 - s) + pixels[j + 1, i + 1] * s) * t


def bent(p):
    """Where a place lies for a cut: the cuts are straight there, so they are crooked in the stone. It asks for the place alone, so both sides of a cut agree."""
    q = np.asarray(p, float) * (1, 1, 1.5)
    return np.stack([p[..., k] + 2.6 * noise(q, 12, 311 + k) + 0.8 * noise(q, 4.5, 321 + k) for k in (0, 1)], -1)


class Body:
    """A closed body of triangles. `kind` of a face: 0 is the slab's own skin, 1 and more are broken sides, one number for each cut."""

    def __init__(self, corners, normals, faces, kind):
        self.corners, self.normals, self.faces, self.kind = [np.array(c) for c in corners], [np.array(n) for n in normals], [tuple(f) for f in faces], list(kind)

    def cut(self, middle, way, number):
        """What lies on the near side of the crooked cut through `middle`, square to `way`; the cut is closed with a broken side."""
        way = way / np.linalg.norm(way)
        side = lambda p: (bent(p) - middle) @ way  # noqa: E731
        far = side(np.array(self.corners))
        faces, kinds, open_ = [], [], {}
        # WHERE THE CUT CROSSES an edge is looked for on all edges at once, always from the corner with the smaller number.
        over = sorted({(min(i, j), max(i, j)) for f in self.faces for i, j in zip(f, f[1:] + f[:1], strict=True) if (far[i] > 0) != (far[j] > 0)})
        between = {key: len(self.corners) + n for n, key in enumerate(over)}
        if over:
            one, two = np.array(over).T
            a, b = np.array(self.corners)[one], np.array(self.corners)[two]
            low, high = np.zeros((len(over), 1)), np.ones((len(over), 1))
            for _ in range(24):
                mid = (low + high) / 2
                same = ((side(a + (b - a) * mid) > 0) == (far[one] > 0))[:, None]
                low, high = np.where(same, mid, low), np.where(same, high, mid)
            looks = np.array(self.normals)[one] * (1 - low) + np.array(self.normals)[two] * low
            self.corners += list(a + (b - a) * low)
            self.normals += list(looks / np.maximum(np.linalg.norm(looks, axis=1), 1e-9)[:, None])

        for face, kind in zip(self.faces, self.kind, strict=True):
            keep = [far[k] <= 0 for k in face]
            if not any(keep):
                continue
            line, edge = [], []
            for n in range(3):
                i, j = face[n], face[(n + 1) % 3]
                if keep[n]:
                    line.append(i)
                if keep[n] != keep[(n + 1) % 3]:
                    line.append(between[min(i, j), max(i, j)])
                    edge.append((keep[n], line[-1]))
            if edge:
                # THE WAY OF THE CUT in this face runs from where the outline leaves the kept side to where it comes back.
                leaves, comes = next(k for out, k in edge if out), next(k for out, k in edge if not out)
                open_[comes] = leaves
            if len(line) == 4:
                a, b, c, d = (self.corners[k] for k in line)
                pair = ((0, 1, 2), (0, 2, 3)) if np.linalg.norm(a - c) <= np.linalg.norm(b - d) else ((0, 1, 3), (1, 2, 3))
                faces += [tuple(line[k] for k in tri) for tri in pair]
                kinds += [kind, kind]
            else:
                faces.append(tuple(line))
                kinds.append(kind)
        along = np.array((-way[1], way[0], 0.0))
        while open_:
            first, k = next(iter(open_.items()))
            del open_[first]
            loop = [first]
            while k != first:
                loop.append(k)
                k = open_.pop(k)
            flat = np.array([(self.corners[k] @ along, self.corners[k][2]) for k in loop])
            for tri in ears_off(flat):
                faces.append(tuple(loop[k] for k in tri))
                kinds.append(number)
        self.faces, self.kind = faces, kinds
        return self

    def tidy(self):
        """Only the corners that are used."""
        used = sorted({k for face in self.faces for k in face})
        new = {k: n for n, k in enumerate(used)}
        self.corners, self.normals = [self.corners[k] for k in used], [self.normals[k] for k in used]
        self.faces = [tuple(new[k] for k in face) for face in self.faces]
        return self


def ears_off(outline):
    """An outline that runs counterclockwise as triangles, also where it goes inward."""
    left, out = list(range(len(outline))), []
    cross = lambda a, b, c: (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])  # noqa: E731
    while len(left) > 3:
        best, choice, flattest = None, None, None
        for n in range(len(left)):
            i, j, k = left[n - 1], left[n], left[(n + 1) % len(left)]
            a, b, c = outline[i], outline[j], outline[k]
            if cross(a, b, c) <= 1e-9:
                if flattest is None or cross(a, b, c) > flattest[0]:
                    flattest = (cross(a, b, c), n)
                continue
            if any(cross(a, b, outline[m]) >= 0 and cross(b, c, outline[m]) >= 0 and cross(c, a, outline[m]) >= 0 for m in left if m not in (i, j, k)):
                continue
            # THE SHORTEST CUT first, so that no thin fans arise.
            far = np.hypot(*(outline[i] - outline[k]))
            if best is None or far < best:
                best, choice = far, n
        if choice is None:
            # A SPLIT BENDS by less than a millimetre over itself: the flattest corner goes.
            if flattest is None or flattest[0] < -0.4:
                raise ValueError("this outline crosses itself")
            choice = flattest[1]
        out.append((left[choice - 1], left[choice], left[(choice + 1) % len(left)]))
        del left[choice]
    return [*out, tuple(left)]


def whole():
    one = stored()
    return Body(one["corners"].astype(float), one["normals"].astype(float), one["faces"].tolist(), [0] * len(one["faces"]))


@functools.cache
def thinned(most=950):
    """The whole slab with fewer triangles, for the ten pieces: a corner on a flat place goes, its neighbour takes over. The cuts need the triangles themselves."""
    body = whole()
    points, looks = np.array(body.corners), np.array(body.normals)
    faces = {n: face for n, face in enumerate(body.faces)}
    at = [set() for _ in points]
    for n, face in faces.items():
        for k in face:
            at[k].add(n)
    square = lambda f: np.cross(points[f[1]] - points[f[0]], points[f[2]] - points[f[0]])  # noqa: E731
    round_ = lambda i: {k for n in at[i] for k in faces[n]} - {i}  # noqa: E731

    def cost(i, j):
        """How far the skin moves, in centimetres, when corner `i` goes to `j`; None if the skin would fold over."""
        if len(round_(i) & round_(j)) != 2:
            return None
        most_ = 0.25 * (1 - looks[i] @ looks[j]) + 0.004 * np.linalg.norm(points[i] - points[j])
        for n in at[i]:
            if j in faces[n]:
                continue
            old, new = square(faces[n]), square([j if k == i else k for k in faces[n]])
            size = np.linalg.norm(new)
            if size < 0.15 or old @ new < 0.75 * size * np.linalg.norm(old):
                return None
            most_ = max(most_, abs((points[i] - points[j]) @ new) / size)
        return most_

    def best(i):
        found = [(c, j) for j in round_(i) if (c := cost(i, j)) is not None]
        return min(found) if found else None

    todo = {i: best(i) for i in range(len(points))}
    while len(faces) > most:
        i = min((k for k, one in todo.items() if one), key=lambda k: todo[k])
        j = todo[i][1]
        near = round_(i)
        for n in list(at[i]):
            for k in faces[n]:
                at[k].discard(n)
            face = tuple(j if k == i else k for k in faces[n])
            if len(set(face)) < 3:
                del faces[n]
                continue
            faces[n] = face
            for k in face:
                at[k].add(n)
        del todo[i]
        for k in near | round_(j):
            todo[k] = best(k)
    return Body(points, looks, faces.values(), [0] * len(faces)).tidy()


@functools.cache
def pieces():
    """The ten pieces, each at its place."""
    out, middles = [], np.array(MIDDLES, float)
    for k, here in enumerate(middles):
        start = thinned()
        body = Body(start.corners, start.normals, start.faces, start.kind)
        for n, other in enumerate(middles):
            if n != k:
                body.cut((here + other) / 2, other - here, 1 + n)
        out.append(body.tidy())
    return tuple(out)
