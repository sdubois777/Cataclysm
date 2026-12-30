"""Flat pieces with straight edges: cutting one by a line or out of another, and iron plates with signs cut into them.

An outline is a list of (x, y) in cm, counterclockwise, and never turns inward. Numbers only: no Blender.
"""

from __future__ import annotations

import numpy as np
from war_parts import unit
from war_surfaces import LONG_CM


def clipped(outline, cut, side):
    """The part of a flat outline that lies on one side (1 or -1) of a line through two places."""
    (p, q), out = cut, []
    away = [side * ((q[0] - p[0]) * (c[1] - p[1]) - (q[1] - p[1]) * (c[0] - p[0])) for c in outline]
    for k in range(len(outline)):
        a, b, da, db = np.asarray(outline[k - 1], float), np.asarray(outline[k], float), away[k - 1], away[k]
        if (da > 0) != (db > 0):
            out.append(a + (b - a) * da / (da - db))
        if db > 0:
            out.append(b)
    return out


def within(outline, spots):
    """How far points lie inside an outline (more than 0) or outside it."""
    outline = np.asarray(outline, float)
    far = []
    for a, b in zip(outline, np.roll(outline, -1, 0), strict=True):
        along = unit(b - a)
        far.append((spots[..., 0] - a[0]) * -along[1] + (spots[..., 1] - a[1]) * along[0])
    return np.min(far, 0)


def area(outline):
    x, y = np.asarray(outline, float).T
    return (x @ np.roll(y, -1) - y @ np.roll(x, -1)) / 2


def without(outline, hole):
    """What is left of an outline when another is cut out of it: outlines again, side by side."""
    if within(hole, np.mean(outline, 0)[None])[0] < -np.linalg.norm(np.ptp(outline, axis=0)):
        return [outline]
    left, out = outline, []
    for a, b in zip(hole, np.roll(hole, -1, 0), strict=True):
        if len(left) < 3:
            break
        out.append(clipped(left, (a, b), -1))
        left = clipped(left, (a, b), 1)
    if len(left) < 3 or area(left) < 0.05:
        return [outline]
    return [one for one in out if len(one) > 2 and area(one) > 0.05]


def stroke(way, wide):
    """A stroke of a sign as outlines that overlap: one along each step of its way, and a small round one at each bend."""
    way, wide = np.asarray(way, float), np.asarray(wide, float)
    out = []
    for a, b, one, two in zip(way[:-1], way[1:], wide[:-1] / 2, wide[1:] / 2, strict=True):
        side = unit(b - a) @ np.array(((0, 1), (-1, 0)))
        out.append(np.array((a - side * one, b - side * two, b + side * two, a + side * one)))
        if area(out[-1]) < 0:
            out[-1] = out[-1][::-1]
    turn = np.arange(10) / 10 * 2 * np.pi
    out += [at + half / 2 * np.column_stack((np.cos(turn), np.sin(turn))) for at, half in zip(way[1:-1], wide[1:-1], strict=True)]
    return out


def deck(p, plates, holes, top, low, shades, lip=0.9, surface="iron", glow=None, whole=None):
    """Plates that lie side by side at the height `top`, with `holes` cut through them; every edge is struck off narrow and goes down to `low`.

    `glow` (place, reach): what burns below lights the lower part of the walls of the holes there.
    `whole`: the outline of one plate that turns inward somewhere; then `plates` are its parts, and between them there is no edge."""
    low_, high_ = p.strip(surface)
    # DRAWN HALF AS LARGE AGAIN as on small pieces, so that a broad plate has fewer strips.
    larger = 1.5
    tall = high_ * larger
    for plate, shade in zip(plates, shades, strict=True):
        pieces = [np.asarray(plate, float)]
        for hole in holes:
            pieces = [np.asarray(one) for piece in pieces for one in without(piece, hole)]
        # ONE PICTURE over the whole plate: its strips lie side by side, and there the plate is parted once more.
        if whole is None or plate is plates[0]:
            # EACH STRIP HAS A PLACE OF ITS OWN in the picture: laid back on itself, its rust would show in pairs like wallpaper.
            starts, base = p.rng.uniform(0, LONG_CM, 40), np.min(plate if whole is None else whole, 0)[1] - p.rng.uniform(0, tall)
        for line in np.arange(base + tall, np.max(plate, 0)[1], tall):
            halves = [clipped(piece, ((0, line), (1, line)), side) for piece in pieces for side in (1, -1)]
            pieces = [np.asarray(half) for half in halves if len(half) > 2 and area(half) > 0.01]
        edges, all_ = [], np.vstack(pieces)
        for piece in pieces:
            spots = np.column_stack((piece, np.full(len(piece), top)))
            row = int((piece[:, 1].mean() - base) / tall)
            up = piece[:, 1] - base - row * tall
            laid = np.column_stack(((piece[:, 0] / larger + starts[row]) / LONG_CM, low_ + up / larger / LONG_CM))
            p.add(spots, [tuple(range(len(piece)))], [laid], shade=np.full(len(piece), shade))
            # AN EDGE IS PARTED wherever another piece has a corner on it: on one side of that corner may lie a hole and on the other side none.
            steps = []
            for a, b in zip(piece, np.roll(piece, -1, 0), strict=True):
                s = np.clip((all_ - a) @ (b - a) / max((b - a) @ (b - a), 1e-9), 0, 1)
                on = np.unique(np.concatenate(((0, 1), s[np.linalg.norm(a + s[:, None] * (b - a) - all_, axis=1) < 0.02])).round(4))
                steps += [(a + (b - a) * one, a + (b - a) * two) for one, two in zip(on[:-1], on[1:], strict=True)]
            for a, b in steps:
                along = b - a
                if np.linalg.norm(along) < 0.05:
                    continue
                out = np.array((along[1], -along[0])) / np.linalg.norm(along)
                middle = ((a + b) / 2 + out * 0.08)[None]
                # AN EDGE BETWEEN TWO PIECES of the same plate is none.
                cut = any(within(hole, middle)[0] > 0 for hole in holes)
                if cut or (within(plate, middle)[0] < 0 if whole is None else not any(within(one, middle)[0] > 0 for one in plates)):
                    edges.append((a, b, out, cut))
        # HOW FAR each corner is set back: square to both edges that meet there, so that the struck edge has no gap.
        at_corner = {}
        for a, b, out, _ in edges:
            for corner in (a, b):
                at_corner.setdefault(tuple(np.round(corner, 1)), []).append(out)
        back = {}
        for corner, outs in at_corner.items():
            both = np.sum(outs, 0)
            back[corner] = both / max(1 + float(np.dot(outs[0], outs[-1])), 0.45) if len(outs) == 2 else outs[0]
        for a, b, _, cut in edges:
            one, two = (back[tuple(np.round(k, 1))] for k in (a, b))
            rows = [(a, b, top), (a + one * lip, b + two * lip, top - lip), (a + one * lip * 1.3, b + two * lip * 1.3, low)]
            spots = np.array([(*q[k], q[2]) for q in rows for k in (0, 1)])
            burn = None
            if glow is not None and cut:
                near = np.clip(1.3 - np.linalg.norm(spots[:, :2] - glow[0], axis=1) / glow[1], 0, 1)
                burn = near * (0, 0, 0.05, 0.05, 0.8, 0.8)
            # SEEN FROM OUTSIDE: the way along an edge has the plate at its left.
            faces = [(1, 0, 2, 3), (3, 2, 4, 5)]
            flat = p.flat(np.column_stack((spots[:, :2] @ unit(b - a), spots[:, 2], 0 * spots[:, 2])), surface)
            p.add(spots, faces, [[flat[k] for k in f] for f in faces], wear=(0.75, 0.15), shade=np.array((1.0, 1.0, 0.7, 0.7, 0.05, 0.05)), burn=burn)


__all__ = ["area", "clipped", "deck", "stroke", "within", "without"]
