"""The burial cloth of `death_reach_shapes.py`: one heavy cloth that hangs from shoulders which are not there, torn into three large flaps, and let fall by simulation.

Only its collar and its shoulders are given; below them it is a net of 4,800 corners that hangs by its own weight, so its folds are few and deep, as in heavy linen.
Numbers only, no Blender. Lengths are centimetres, z is up, the front is +x.
"""

from __future__ import annotations

import functools
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from cloth import Cloth, woven  # noqa: E402
from field import noise  # noqa: E402

#: Corners of the net round the garment and down it.
AROUND, ROWS = 100, 48
#: So long is the cloth from where it hangs, and so wide at its hem: the more of it, the deeper the folds.
LONG, HEM_WIDE = 128.0, 520.0
#: The tears, each between one column of the net and the next: which one, and how far up it reaches (0 where the cloth hangs, 1 at its hem).
TEARS = ((11, 0.26), (43, 0.60), (70, 0.40))
#: How strongly the air presses each flap outward and lifts it: from one tear to the next.
AIR = (500.0, 150.0, 420.0)


def turned_from(a, b):
    return (a - b + np.pi) % (2 * np.pi) - np.pi


def hem(a):
    """How far down (1 is the whole length) the cloth reaches at each angle: long at the back, torn off slantwise at the left, two large bites out of it."""
    ring = np.column_stack((np.cos(a), np.sin(a), 0 * a))
    out = 0.90 + 0.09 * np.cos(a - 2.9) + 0.05 * noise(ring * 3.0, 1.0, 41)
    for at, deep, wide in ((1.45, 0.25, 0.60), (-0.75, 0.15, 0.40), (-2.7, 0.12, 0.35)):
        out -= deep * np.clip(1 - np.abs(turned_from(a, at)) / wide, 0, 1) ** 0.8
    return np.clip(out, 0.4, 1.0)


def angles():
    return np.arange(AROUND) / AROUND * 2 * np.pi


def flap_of():
    """Which flap each column belongs to."""
    cuts = [k for k, _ in TEARS]
    return np.searchsorted(cuts, np.arange(AROUND), side="left") % len(cuts)


def cut(row, left):
    """Whether the cloth is torn there between this column and the next."""
    return any(left % AROUND == k and row / (ROWS - 1) >= top for k, top in TEARS)


@functools.cache
def hung(ring):
    """The fallen cloth: ROWS x AROUND places. `ring` is where it hangs: AROUND places as a tuple of tuples."""
    ring = np.array(ring)
    a, t = angles(), np.linspace(0, 1, ROWS)
    round_ = np.linalg.norm(np.roll(ring, -1, 0) - ring, axis=1).sum()
    middle = ring.mean(0)
    # AS IT BEGINS it stands off its middle like a tent, already in a few broad folds.
    wide = np.interp(t, (0, 0.22, 1), (1.0, 1.12, HEM_WIDE / round_))
    folds = 1 + 0.20 * np.clip(t * 2.2, 0, 1)[:, None] * (np.sin(4 * a + 0.7) + 0.6 * np.sin(7 * a + 2.1))[None]
    corners = middle + (ring - middle)[None] * ((1 + (wide[:, None] - 1) * 0.8) * folds)[..., None]
    deep = t[:, None] * LONG * hem(a)[None]
    corners[..., 2] = ring[None, :, 2] - deep * 0.93
    # WHERE IT HANGS its corners do not lie equally far from each other, further down they do.
    near = np.linalg.norm(np.roll(ring, -1, 0) - np.roll(ring, 1, 0), axis=1) / 2
    even = np.clip(deep / LONG * 3, 0, 1)
    step = ((near * (1 - even) + round_ / AROUND * even) * np.interp(deep / LONG, (0, 0.22, 1), (1.0, 1.12, HEM_WIDE / round_))).ravel()
    deep = deep.ravel()
    threads = woven(ROWS, AROUND, step=(1.0, 1.0), closed=True, stiff=0.12, shear=0.12, broad=0.9)
    torn = np.array([[cut(i, k) for k in range(AROUND)] for i in range(ROWS)])
    for one in threads:
        for k, (p, q, _) in enumerate(one.groups):
            right = (q % AROUND - p % AROUND + AROUND // 2) % AROUND - AROUND // 2
            long = np.hypot(deep[p] - deep[q], right * (step[p] + step[q]) / 2)
            # NO THREAD goes across a tear.
            whole = np.ones(len(p), bool)
            low, first = np.maximum(p // AROUND, q // AROUND), np.where(right >= 0, p % AROUND, q % AROUND)
            for n in range(4):
                whole &= ~(torn[low, (first + n) % AROUND] & (n < np.abs(right)))
            one.groups[k] = (p[whole], q[whole], long[whole])
    weight = np.ones(ROWS * AROUND)
    weight[:AROUND] = 0
    cloth = Cloth(corners.reshape(-1, 3), threads, weight)
    out = np.tile(np.stack((np.cos(a), np.sin(a), 0 * a), 1), (ROWS, 1))
    low = np.repeat(t, AROUND)[:, None]
    # A FEW DEEP FOLDS, no two equally wide: between them the air draws the cloth in.
    waves = np.tile(np.sin(5 * a + 0.9 * np.sin(a + 1.0) + 0.6) + 0.55 * np.sin(8 * a + 1.3 * np.sin(2 * a)), ROWS)[:, None]
    lift = np.array(AIR)[np.tile(flap_of(), ROWS)][:, None]

    def air(p, v):
        # SLOW AIR stands under it, for each flap differently, and comes a little from the front: its lower half trails behind.
        return low * (out * lift * (1 + 1.35 * waves + 0.5 * noise(p, 40, 5)[:, None]) + (-170.0, 25.0, 40.0)) - 1.6 * v

    cloth.fall(1.5, push=air, rounds=16, calm=0.97)
    cloth.fall(0.6, push=air, rounds=22, calm=0.90)
    return cloth.p.reshape(ROWS, AROUND, 3)
