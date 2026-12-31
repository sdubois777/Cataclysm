"""Putting worn pieces on a body, and measuring how they sit: for ANY piece, whoever made it.

A piece is what `player_armour.Set.put` keeps: its `kind` says what it is made of (plate, mail, strap, rim, gilt, rivet),
its `bone` which part of the body it lies on and moves with, `corners` and `faces` its net, and `rims` (where it has
them) which of its corners end at the neck, an armhole, the waist or a wrist. Nothing here knows a piece's name, a set's
numbers or which body it is: a second author's jerkin is put on and measured by the same functions as the first set.

    scaled_copy     a forged piece for another body: the master's own net, moved, turned and scaled, never bent
    stretch         how far a piece is from its master: the spread of its three directions, and what is left as a bend
    through         the body's corners that stand out through what covers them
    rim_gaps        how far each rim stands from the body
    open_edges      the edges of a net that one face alone holds
    triangles       what a set costs

The rays are cast by Blender's own tree where this runs inside Blender, and by plain numpy elsewhere (slow, for tests).
All lengths are centimetres.
"""
from __future__ import annotations

import numpy as np

SPREAD = 1.12          # a forged piece's three directions may differ by this much and no more
COVERS = ("plate", "mail")      # what hides the body under it
DEEP = 4.0             # a cover that lies deeper than this under the skin is the far side of a limb, not this side


def _turn(a, b):
    """The turn that lays the points `a` nearest onto `b` (both about their own middles): a @ turn.T is near b."""
    u, _, vt = np.linalg.svd(a.T @ b)
    sign = np.sign(np.linalg.det(vt.T @ u.T))
    return vt.T @ np.diag((1.0, 1.0, sign)) @ u.T


def _held(scales, weights, spread):
    """Three scales with no two further apart than `spread`: the nearest such, by the weight each direction carries."""
    if spread is None or scales.max() / scales.min() <= spread:
        return scales
    logs, half = np.log(scales), 0.5 * np.log(spread)
    middles = np.linspace(logs.min() + half, logs.max() - half, 81)
    cost = [float((weights * (np.clip(logs, middle - half, middle + half) - logs) ** 2).sum()) for middle in middles]
    middle = middles[int(np.argmin(cost))]
    return np.exp(np.clip(logs, middle - half, middle + half))


def scaled_copy(master, wanted, spread=SPREAD):
    """The master's net where another body wants it: moved, turned, and scaled along the master's own three directions
    (its longest, its widest, its deepest), which may differ by `spread` and no more; `None` lets them differ freely.
    Nothing is bent. `master` and `wanted` hold the same corners in the same order. Answers (the corners, the three
    scales)."""
    master, wanted = np.asarray(master, dtype=float).reshape(-1, 3), np.asarray(wanted, dtype=float).reshape(-1, 3)
    middle = master.mean(axis=0)
    _, _, own = np.linalg.svd(master - middle, full_matrices=False)
    own[2] *= np.sign(np.linalg.det(own))            # a right-handed frame: else no turn could lay the master onto itself
    flat, there = (master - middle) @ own.T, wanted - wanted.mean(axis=0)
    weights, scales = (flat * flat).sum(axis=0), np.ones(3)
    for _ in range(40):
        turn = _turn(flat * scales, there)
        scales = _held(np.clip((flat * (there @ turn)).sum(axis=0) / np.maximum(weights, 1e-9), 0.2, 5.0), weights, spread)
    turn = _turn(flat * scales, there)
    return (flat * scales) @ turn.T + wanted.mean(axis=0), scales


def stretch(master, made, least: float = 0.3):
    """How far a piece is from its master: (the share by which its most stretched direction outgrew its least, what is
    left between it and the nearest scaled copy at its worst corner, cm). A direction in which the master is thinner
    than `least` (a flat plate's thickness) says nothing and is left out."""
    master = np.asarray(master, dtype=float).reshape(-1, 3)
    copy, scales = scaled_copy(master, made, None)
    _, wide, _ = np.linalg.svd(master - master.mean(axis=0), full_matrices=False)
    told = scales[wide / np.sqrt(len(master)) >= least]
    spread = float(told.max() / told.min() - 1.0) if len(told) > 1 else 0.0
    return spread, float(np.linalg.norm(copy - np.asarray(made, dtype=float).reshape(-1, 3), axis=1).max())


def open_edges(faces) -> list:
    """The edges one face alone holds: a net's rim. [(corner, corner)]."""
    seen = {}
    for face in faces:
        for a, b in zip(face, (*face[1:], face[0]), strict=True):
            seen[tuple(sorted((a, b)))] = seen.get(tuple(sorted((a, b))), 0) + 1
    return [edge for edge, count in seen.items() if count == 1]


def triangles(pieces) -> int:
    return sum(len(face) - 2 for piece in pieces for face in piece["faces"])


def joined(pieces):
    """Several pieces as one net: (corners, faces)."""
    starts = np.cumsum([0] + [len(piece["corners"]) for piece in pieces])
    return (np.vstack([piece["corners"] for piece in pieces]),
            [tuple(int(i + start) for i in face) for piece, start in zip(pieces, starts, strict=False) for face in piece["faces"]])


class Net:
    """A net one can cast lines at: `first(origins, ways, far)` is how far along each line the net is first met (nan
    where it is not), `near(points)` how far each point lies from it."""

    def __init__(self, corners, faces) -> None:
        self.corners, self.faces = np.asarray(corners, dtype=float), [tuple(face) for face in faces]
        try:
            from mathutils.bvhtree import BVHTree

            self.tree = BVHTree.FromPolygons(self.corners.tolist(), self.faces)
        except ImportError:
            self.tree = None
            self.three = np.array([(face[0], face[k], face[k + 1]) for face in self.faces for k in range(1, len(face) - 1)])
            self.owner = [n for n, face in enumerate(self.faces) for _ in range(len(face) - 2)]

    def first(self, origins, ways, far: float, faces: bool = False):
        """With `faces`, answers (how far, which face was met: -1 where none)."""
        origins, ways = np.asarray(origins, dtype=float), np.asarray(ways, dtype=float)
        if self.tree is not None:
            hits = [self.tree.ray_cast(origin.tolist(), way.tolist(), far) for origin, way in zip(origins, ways, strict=True)]
            met = np.array([np.nan if hit[0] is None else hit[3] for hit in hits])
            return (met, np.array([-1 if hit[0] is None else hit[2] for hit in hits])) if faces else met
        a, b, c = (self.corners[self.three[:, k]] for k in range(3))
        met, which = np.full(len(origins), np.nan), np.full(len(origins), -1)
        for n, (origin, way) in enumerate(zip(origins, ways, strict=True)):        # Moeller and Trumbore, one line against all
            p = np.cross(way, c - a)
            det = ((b - a) * p).sum(axis=1)
            with np.errstate(divide="ignore", invalid="ignore"):
                u = ((origin - a) * p).sum(axis=1) / det
                q = np.cross(origin - a, b - a)
                v, t = (q * way).sum(axis=1) / det, (q * (c - a)).sum(axis=1) / det
            good = (np.abs(det) > 1e-12) & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 1e-6) & (t <= far)
            if good.any():
                met[n] = t[good].min()
                which[n] = self.owner[int(np.where(good, t, np.inf).argmin())]
        return (met, which) if faces else met

    def near(self, points, where: bool = False):
        """With `where`, answers (how far, the net's nearest point)."""
        points = np.asarray(points, dtype=float)
        if self.tree is not None:
            found = [self.tree.find_nearest(point.tolist()) for point in points]
            far, at = np.array([one[3] for one in found]), np.array([tuple(one[0]) for one in found])
        else:                                               # to its corners: a little too far
            nearest = [int(np.linalg.norm(self.corners - point, axis=1).argmin()) for point in points]
            at = self.corners[nearest]
            far = np.linalg.norm(at - points, axis=1)
        return (far, at) if where else far


def corner_normals(corners, faces):
    """Each corner's outward direction, for a closed body whose faces are wound either way."""
    normals = np.zeros_like(corners)
    for face in faces:
        ring = corners[list(face)]
        way = np.cross(ring[1] - ring[0], ring[-1] - ring[0])
        normals[list(face)] += way
    normals /= np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-12)
    return -normals if ((corners - corners.mean(axis=0)) * normals).sum() < 0 else normals


def through(body: Net, normals, pieces, deep: float = DEEP):
    """The body's corners that stand out through what covers them, standing at rest: a corner counts when a cover (a
    plate or mail) lies UNDER the skin there, nearer than the body's own middle (a thin limb has a cover on its far side
    too, and that is not this). Answers (which corners, how deep under the skin the cover lies there in cm, which of
    `pieces` each stands through: -1 for none)."""
    covers = [n for n, piece in enumerate(pieces) if piece["kind"] in COVERS]
    none = np.full(len(body.corners), -1)
    if not covers:
        return np.zeros(len(body.corners), bool), np.zeros(len(body.corners)), none
    cover = Net(*joined([pieces[n] for n in covers]))
    owner = np.array([n for n in covers for _ in pieces[n]["faces"]])
    start = body.corners - normals * 0.02
    under, met = cover.first(start, -normals, deep, faces=True)
    thick = body.first(start, -normals, 2.0 * deep + 1.0)
    out = np.isfinite(under) & (under < 0.5 * np.where(np.isfinite(thick), thick, 2.0 * deep + 1.0))
    return out, np.where(out, under, 0.0), np.where(out, owner[np.maximum(met, 0)], none)


RIM = (0.5, 3.0)       # a rim stands this far from the body: nearer it cuts in, further one looks under it


def rim_gaps(body: Net, pieces, least: float = RIM[0]):
    """How far each rim stands from the body: {rim's name: (its nearest corner, its furthest), cm}, over all pieces that
    name such a rim; and for each piece with a rim nearer than `least`, the way that would bring it clear:
    {piece's number: (how many of its corners are too near, the move)}."""
    found, tight = {}, {}
    for n, piece in enumerate(pieces):
        for name, corners in (piece.get("rims") or {}).items():
            rim = piece["corners"][np.asarray(corners, dtype=int)]
            gaps, at = body.near(rim, where=True)
            low, high = found.get(name, (np.inf, 0.0))
            found[name] = (min(low, float(gaps.min())), max(high, float(gaps.max())))
            near = gaps < least
            if near.any():
                way = ((rim - at)[near] / np.maximum(gaps[near], 1e-6)[:, None]).mean(axis=0)
                move = way / max(np.linalg.norm(way), 1e-6) * (least - float(gaps.min()) + 0.05)
                count, before = tight.get(n, (0, np.zeros(3)))
                tight[n] = (count + int(near.sum()), before + move)
    return found, tight
