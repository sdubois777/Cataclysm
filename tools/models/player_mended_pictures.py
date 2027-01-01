"""DARK SPOTS IN A BAKED PICTURE OF CLOTH: places where the ray met another layer than the cloth (a seam allowance under the arm, a lining). They are found in
the colour, field by field of the picture, and filled in colour, normal, shade and wear ALIKE with cloth of the same field, from one and the same place
beside them, with a soft border. Numbers and numpy only."""

from __future__ import annotations

from collections import deque

import numpy as np

DARK = 0.5                       # a spot is darker than this share of its field's middle brightness
ROUND, SOFT = 10, 10             # points of the picture: how far past a spot is filled whole, and over how many more the cloth's own comes back
NARROW = 100                     # a narrower field is the thickness of the cloth's edge, and its one half is the lining
LINING = 100                     # a field whose middle brightness (red, green and blue together) is less is the lining: it is dark of itself
COARSE = 8                       # where a piece of cloth is looked for, the picture is this many times smaller


def smaller(values: np.ndarray, times: int = COARSE, how=np.mean) -> np.ndarray:
    tall, wide = (n // times for n in values.shape[:2])
    return how(values[:tall * times, :wide * times].reshape(tall, times, wide, times, *values.shape[2:]), axis=(1, 3))


def parts(mask: np.ndarray) -> list:
    """The pieces of a mask that hang together (also over a corner), each as (rows, columns)."""
    left, out = mask.copy(), []
    for start in zip(*np.nonzero(mask), strict=True):
        if not left[start]:
            continue
        left[start], waiting, found = False, deque([start]), []
        while waiting:
            y, x = waiting.popleft()
            found.append((y, x))
            for b in range(max(y - 1, 0), min(y + 2, mask.shape[0])):
                for a in range(max(x - 1, 0), min(x + 2, mask.shape[1])):
                    if left[b, a]:
                        left[b, a] = False
                        waiting.append((b, a))
        out.append(tuple(np.array(found).T))
    return out


def wider(mask: np.ndarray, by: int) -> np.ndarray:
    """A mask with `by` points more on every side (a square)."""
    for axis in (0, 1):
        total = np.cumsum(np.pad(mask.astype(np.int32), [(by + 1, by) if n == axis else (0, 0) for n in (0, 1)]), axis)
        mask = np.diff(np.stack([np.take(total, np.arange(mask.shape[axis]), axis), np.take(total, np.arange(mask.shape[axis]) + 2 * by + 1, axis)]), axis=0)[0] > 0
    return mask


def lit(colour: np.ndarray) -> np.ndarray:
    """Where a colour picture has any colour at all (its fourth channel, if it has one, is not asked)."""
    return colour[..., :3].max(2) > 0


def fields_of(colour: np.ndarray) -> list:
    """The boxes (top, bottom, left, right) of the picture's fields: what is not black, each alone, with its ragged border."""
    there = smaller(lit(colour), how=np.all)
    return [tuple(int(n) for n in (max(ys.min() - 1, 0) * COARSE, (ys.max() + 2) * COARSE, max(xs.min() - 1, 0) * COARSE, (xs.max() + 2) * COARSE))
            for ys, xs in parts(there) if len(ys) > 30]


def dark_in(field: np.ndarray) -> np.ndarray:
    """The points of a field of a colour picture that no cloth of it is as dark as; none in the lining, nor in the edge where the lining begins."""
    bright, there = field[..., :3].astype(float).sum(2), lit(field)
    middle = np.median(bright[there])
    return there & (bright < DARK * middle) & (middle >= LINING and min(there.shape) >= NARROW)


def best_for(ys, xs, low, bad):
    """How far down and across the cloth lies that fits a spot best: like what is round the spot at the same places, and near. None when none is whole."""
    mine = np.zeros(bad.shape, bool)
    mine[ys, xs] = True
    b, a = np.nonzero(wider(mine, 3) & ~bad)
    about = np.median(low[b, a], 0) if len(b) else 0.0
    best = None
    for down in range(-ys.min(), bad.shape[0] - ys.max()):
        for across in range(-xs.min(), bad.shape[1] - xs.max()):
            if bad[ys + down, xs + across].any():
                continue
            within = (b + down >= 0) & (b + down < bad.shape[0]) & (a + across >= 0) & (a + across < bad.shape[1])
            off = np.abs(low[b[within] + down, a[within] + across] - low[b[within], a[within]]).mean() if within.any() else 0.0
            cost = off + 0.5 * np.abs(low[ys + down, xs + across] - about).mean() + 0.01 * np.hypot(down, across)
            if best is None or cost < best[0]:
                best = cost, down * COARSE, across * COARSE
    return None if best is None else (int(best[1]), int(best[2]))


def mend(pictures: dict, colour: str = "colour") -> list:
    """Fills the dark spots of `pictures` {kind: [side, side, n]}, IN PLACE and in all of them alike; answers for each (its box, its points, from where)."""
    out = []
    for top, bottom, left, right in fields_of(pictures[colour]):
        field = {kind: one[top:bottom, left:right] for kind, one in pictures.items()}
        dark = dark_in(field[colour])
        if not dark.any():
            continue
        grown = wider(dark, ROUND + SOFT)
        low, bad = smaller(field[colour][..., :3].astype(float)), smaller(grown, how=np.any) | smaller(~lit(field[colour]), how=np.any)
        waiting = parts(smaller(grown, how=np.any))
        while waiting:
            ys, xs = waiting.pop()
            best = best_for(ys, xs, low, bad)
            if best is None:                                            # no whole cloth of its size: each half from a place of its own
                along = ys if np.ptp(ys) >= np.ptp(xs) else xs
                if not np.ptp(along):
                    raise ValueError(f"a dark spot in the field at {left}, {top} finds no whole cloth in it")
                half = along > (along.min() + along.max()) // 2
                waiting += [(ys[half], xs[half]), (ys[~half], xs[~half])]
                continue
            mine = np.zeros(bad.shape, bool)
            mine[ys, xs] = True
            box = slice(ys.min() * COARSE, (ys.max() + 1) * COARSE), slice(xs.min() * COARSE, (xs.max() + 1) * COARSE)
            share = np.kron(mine[ys.min():ys.max() + 1, xs.min():xs.max() + 1], np.ones((COARSE, COARSE), bool)) & dark[box]
            # the border: a mean of squares, 1 on the spot and a little round it
            share = mean_of(wider(share, ROUND + SOFT // 2).astype(float), SOFT // 2)[..., None]
            there = lit(field[colour][box])[..., None]
            for one in field.values():
                given = one[box[0].start + best[0]:box[0].stop + best[0], box[1].start + best[1]:box[1].stop + best[1]]
                own = one[box]
                new = own + (given.astype(float) - own) * share * there
                one[box] = np.rint(new).astype(one.dtype) if one.dtype.kind == "u" else new
            out.append((tuple(int(n) for n in (left + box[1].start, top + box[0].start, left + box[1].stop, top + box[0].stop)), int(dark[box].sum()), best[::-1]))
    return out


def mean_of(values: np.ndarray, by: int) -> np.ndarray:
    """Each point's mean over the square `by` points round it; past the edge the edge goes on."""
    for axis in (0, 1):
        total = np.cumsum(np.pad(values, [(by + 1, by) if n == axis else (0, 0) for n in (0, 1)], mode="edge"), axis)
        at = np.arange(values.shape[axis])
        values = (np.take(total, at + 2 * by + 1, axis) - np.take(total, at, axis)) / (2 * by + 1)
    return values
