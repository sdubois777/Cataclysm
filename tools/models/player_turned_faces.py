"""Triangles that look another way than the surface they are part of: the engine shades them black from outside, two-sided or not.

    from player_turned_faces import turned, flipped
    turned(points, faces)                         # the rows of the triangles that are turned, the largest first
    faces, uv, many = flipped(points, faces, uv)  # the same net with such triangles laid across their other diagonal

WHERE THEY COME FROM. A fine net made lighter keeps a fold or a brim's edge as a sliver that stands across it: its own direction is
along the fold while its three points look out of the cloth on both sides. Two triangles that share a side can be laid across the other
diagonal instead: no point moves, no shape and no morph target changes, and the same picture lies on them.
Numpy and nothing else.
"""
from __future__ import annotations

import numpy as np

LEAST = 0.8                     # square centimetres: smaller than this none is seen
LOOKS = 0.35                    # the cosine between a triangle and its points' mean direction below which it counts as turned


def directions(points: np.ndarray, faces: np.ndarray) -> tuple:
    """(each triangle's direction, its area, each point's direction as Blender and the engine make it: by the corners' angles)."""
    a, b, c = (points[faces[:, k]] for k in range(3))
    across = np.cross(b - a, c - a)
    twice = np.linalg.norm(across, axis=1)
    own, out = across / np.maximum(twice, 1e-12)[:, None], np.zeros_like(points)
    for k in range(3):
        one, two = points[faces[:, (k + 1) % 3]] - points[faces[:, k]], points[faces[:, (k + 2) % 3]] - points[faces[:, k]]
        long = np.maximum(np.linalg.norm(one, axis=1) * np.linalg.norm(two, axis=1), 1e-12)
        np.add.at(out, faces[:, k], own * np.arccos(np.clip((one * two).sum(1) / long, -1, 1))[:, None])
    return own, twice / 2, out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-12)


def turned(points: np.ndarray, faces: np.ndarray, least: float = LEAST) -> np.ndarray:
    points, faces = np.asarray(points, float), np.asarray(faces, int)
    own, area, out = directions(points, faces)
    mean = out[faces].mean(1)
    mean /= np.maximum(np.linalg.norm(mean, axis=1, keepdims=True), 1e-12)
    bad = np.flatnonzero((area >= least) & ((own * mean).sum(1) < LOOKS))
    return bad[np.argsort(-area[bad])]


def _wrong(points: np.ndarray, faces: np.ndarray, least: float) -> float:
    return float(directions(points, faces)[1][turned(points, faces, least)].sum())


def _round(flat: np.ndarray) -> float:
    """Twice the area of a triangle in the picture, with its sign."""
    return float((flat[1, 0] - flat[0, 0]) * (flat[2, 1] - flat[0, 1]) - (flat[1, 1] - flat[0, 1]) * (flat[2, 0] - flat[0, 0]))


def _others(faces: np.ndarray, uv: np.ndarray, t: int) -> list:
    """Every way to lay triangle `t` and one beside it across their other diagonal: [(faces, uv, the two rows)]."""
    out = []
    for k in range(3):
        a, b, c = (faces[t, (k + n) % 3] for n in range(3))
        for u in np.flatnonzero((faces == b).any(1) & (faces == a).any(1)):
            m = next((m for m in range(3) if faces[u, m] == b and faces[u, (m + 1) % 3] == a), None)
            if u == t or m is None:
                continue
            d = faces[u, (m + 2) % 3]
            at = {a: uv[t, k], b: uv[t, (k + 1) % 3], c: uv[t, (k + 2) % 3], d: uv[u, (m + 2) % 3]}
            if d == c or np.abs(uv[u, m] - at[b]).max() > 1e-5 or np.abs(uv[u, (m + 1) % 3] - at[a]).max() > 1e-5:
                continue
            if ((faces == c).any(1) & (faces == d).any(1)).any():        # the two are joined already: a third face on that side
                continue
            pair = (a, d, c), (d, b, c)
            flat = [np.array([at[p] for p in one]) for one in pair]
            if min(_round(one) * np.sign(_round(uv[t])) for one in flat) <= 0:
                continue
            tried, places = faces.copy(), uv.copy()
            tried[t], tried[u], places[t], places[u] = *pair, *flat
            out.append((tried, places, (t, int(u))))
    return out


def flipped(points: np.ndarray, faces: np.ndarray, uv: np.ndarray, least: float = LEAST) -> tuple:
    """(the triangles, their places in the picture (N, 3, 2), how many pairs were laid anew). A pair is laid anew only where both lie side
    by side in the picture as well and stay the right way round there, and only where less is turned afterwards; where one pair
    alone gains nothing, two in a row are tried."""
    points, faces, uv, many = np.asarray(points, float), np.array(faces, int), np.array(uv, float), 0
    best, tried = _wrong(points, faces, least), True
    while best > 0 and tried:
        tried = False
        for t in turned(points, faces, least):
            once = _others(faces, uv, t)
            for some, steps in ((once, 1), ([more for f, u, rows in once for row in rows for more in _others(f, u, row)] if once else [], 2)):
                lefts = [_wrong(points, f, least) for f, _, _ in some]
                if lefts and min(lefts) < best - 1e-6:
                    best, (faces, uv, _) = min(lefts), some[int(np.argmin(lefts))]
                    many, tried = many + steps, True
                    break
            if tried:
                break
    return faces, uv, many
