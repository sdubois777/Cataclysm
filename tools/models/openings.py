"""Whether one sees the floor through a head or a rib cage: from many directions the part alone is drawn as a black outline, and nothing light may be enclosed in it.

Eyes, teeth and horns are left out, so it is stricter than what one sees in the game. The same question can be asked of the shape (`of_field`) and of the
finished triangles (`of_mesh`, only inside Blender).
"""

from __future__ import annotations

import numpy as np


def views(ahead, up, count=300, widest=60.0):
    """`count` directions from which one looks, spread evenly within `widest` degrees of straight ahead."""
    ahead = np.asarray(ahead, float) / np.linalg.norm(ahead)
    side = np.cross(ahead, up)
    side /= np.linalg.norm(side)
    k = np.arange(count) + 0.5
    c = 1 - k / count * (1 - np.cos(np.radians(widest)))
    s, a = np.sqrt(1 - c * c), k * np.pi * (3 - np.sqrt(5))
    return c[:, None] * ahead + (s * np.cos(a))[:, None] * side + (s * np.sin(a))[:, None] * np.cross(side, ahead)


def enclosed(shut):
    """The light dots that cannot be reached from the picture's edge."""
    out = ~shut
    seen = np.zeros_like(out)
    seen[[0, -1]], seen[:, [0, -1]] = out[[0, -1]], out[:, [0, -1]]
    while True:
        new = seen.copy()
        new[1:] |= seen[:-1]
        new[:-1] |= seen[1:]
        new[:, 1:] |= seen[:, :-1]
        new[:, :-1] |= seen[:, 1:]
        new &= out
        if (new == seen).all():
            return out & ~seen
        seen = new


def of_field(flesh, belongs):
    """Which lines meet the flesh there where `belongs` says the part is: a function of the starts, the way and the reach."""
    axes = [flesh.low[k] + flesh.step * np.arange(flesh.size[k]) for k in range(3)]
    solid = flesh.d < 0
    some = np.argwhere(solid)
    solid[tuple(some.T)] = belongs(np.stack([axes[k][some[:, k]] for k in range(3)], 1))

    def meets(starts, way, reach):
        out = np.zeros(len(starts), bool)
        for t in np.arange(0, reach, flesh.step * 0.7):
            k = np.round((starts + t * way - flesh.low) / flesh.step).astype(int)
            fits = ((k >= 0) & (k < flesh.size)).all(1)
            out[fits] |= solid[tuple(k[fits].T)]
        return out

    return meets


def of_mesh(corners, faces):
    """The same for triangles; needs Blender."""
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree

    tree = BVHTree.FromPolygons([tuple(map(float, p)) for p in corners], [tuple(map(int, f)) for f in faces])

    def meets(starts, way, reach):
        way = Vector(way.tolist())
        return np.array([tree.ray_cast(Vector(p), way, reach)[0] is not None for p in starts.tolist()])

    return meets


def windows(meets, centre, looks, half, dot=0.7, deep=None, within=None, trunk=None):
    """For each view how many square centimetres of floor one sees enclosed in the part. `half`: how far the picture reaches to each side of `centre`.
    `deep`: how far behind it a line still has to meet something. `within`: only what lies that near to the line through `centre` counts.
    `trunk`: a place before which this stands is no floor; where a head is cut out of its body, the cut runs in teeth and they enclose such places."""
    line = np.arange(-half, half, dot) + dot / 2
    x, y = (k.ravel() for k in np.meshgrid(line, -line))
    out = []
    for look in looks:
        side = np.cross((0.0, 0.0, 1.0), look)
        side = side / np.linalg.norm(side) if np.linalg.norm(side) > 1e-3 else np.array((1.0, 0, 0))
        starts = np.asarray(centre) + 2 * half * look + x[:, None] * side + y[:, None] * np.cross(look, side)
        reach = 2 * half + (deep or 2 * half)
        light = enclosed(meets(starts, -look, reach).reshape(len(line), -1)).ravel()
        if trunk and light.any():
            light[light] = ~trunk(starts[light], -look, reach)
        out.append((light & (np.hypot(x, y) < (within or 9e9))).sum() * dot * dot)
    return np.array(out)


def head_windows(flesh, h, at, back, half, far, count=300, meets=None, widest=60.0, **more):
    """The windows in a head. `h` gives its directions; `at` is its middle, `back` how far behind its joint it ends, `far` how far from the middle it reaches."""
    middle, ahead, up = h(*at), h.ways[1], h.ways[2]
    joint = h(0, 0, 0)

    def belongs(p):
        return ((p - joint) @ ahead > back) & (np.linalg.norm(p - middle, axis=1) < far)

    return windows(meets or of_field(flesh, belongs), middle, views(ahead + (0.35 if widest > 45 else 0) * up, up, count, widest), half, **more)
