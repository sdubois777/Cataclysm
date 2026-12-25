"""The War Banner: a tall pole with a yard and two cloths that are rolled up until it is planted, and the small flag that marks the edge of its reach.

Lengths are centimetres, z is up, its zero lies on the floor in its middle and its front looks toward +x. After the page of looks the owner approved on 2026-12-23.
`rolled` until it is planted, then the wide blue-grey cloth drops (`planted`), and once the ground was held a second one, narrow and signed, unrolls before it (`held`).
Each cloth is one piece that was let fall by simulation (`placed_parts.hung`). Its pictures are War's flags; the pole wears what the relics wear.
"""

from __future__ import annotations

import functools

import numpy as np
from cloth import looks
from placed_parts import hung, limb, ragged
from relic_shapes import Relic
from war_parts import turn, unit

NOWHERE = (0, 0, 0)
#: The yard: how high it is, how far before the pole, how long. Each cloth's zero lies where it hangs.
YARD, BEFORE, LONG = 338.0, 11.0, 184.0
WIDE_AT, NARROW_AT = (BEFORE + 1, 0, YARD - 6), (BEFORE + 11, 0, YARD - 5)
#: Where each cloth lies in the flags' picture: left, bottom, right, top.
WIDE_BOX, NARROW_BOX, SMALL_BOX = (0.004, 0.004, 0.246, 0.494), (0.254, 0.004, 0.446, 0.594), (0.830, 0.304, 0.994, 0.534)
CUTS = {"wide": ((34, 0.55), (13, 0.80)), "narrow": ((21, 0.74),), "small": ()}


class Banner(Relic):
    def drape(self, made, long, box, every, tears=()):
        """A simulated cloth as one sheet that wears its own piece of the flags' picture; its material shows both sides."""
        full, lies = made
        away = looks(full.reshape(-1, 3), *full.shape[:2])
        rows, columns = (np.unique(np.append(np.arange(0, size, step), size - 1)) for size, step in zip(full.shape[:2], every, strict=True))
        pick = np.ix_(rows, columns)
        points, away, flat = full[pick], away[pick], lies[pick]
        many = len(columns)
        spots = np.stack((box[0] + flat[..., 0] / flat[..., 0].max() * (box[2] - box[0]), box[3] - flat[..., 1] / long * (box[3] - box[1])), -1).reshape(-1, 2)
        faces = []
        for i in range(len(rows) - 1):
            for j in range(many - 1):
                torn = [first for column, share in tears for k in [int(np.searchsorted(columns, column, side="right")) - 1] if k == j for first in [int(np.searchsorted(rows, share * (full.shape[0] - 1)))]]
                a = (i * many + j, i * many + j + 1, (i + 1) * many + j + 1, (i + 1) * many + j)
                if not torn or i < torn[0]:
                    faces.append(a[::-1])
        used, new = np.unique(np.concatenate([np.array(f) for f in faces]), return_inverse=True)
        faces = [tuple(f) for f in new.reshape(-1, 4)]
        self.add(points.reshape(-1, 3)[used], faces, [spots[used][list(f)] for f in faces], shade=np.full(len(used), 0.55))
        return away


def line(half, columns, x=0.0):
    y = np.linspace(-half, half, columns)
    return np.column_stack((np.full(columns, x), y, 0 * y))


@functools.cache
def cloth(kind):
    p = Banner({"wide": 501, "narrow": 502, "small": 503}[kind])
    if kind == "wide":
        columns, long = 52, 222.0
        made = hung(line(70, columns), long * ragged(columns, 31, 0.10, ((0.86, 0.24, 0.16), (0.40, 0.13, 0.10), (0.02, 0.10, 0.14))), 1.16, 72, held=[0, 10, 20, 31, 41, 51], tears=CUTS[kind], push=70, waves=7, seed=5, seconds=2.4)
        p.drape(made, long, WIDE_BOX, (3, 2), CUTS[kind])
    elif kind == "narrow":
        columns, long = 32, 286.0
        made = hung(line(44, columns), long * ragged(columns, 37, 0.07, ((0.74, 0.17, 0.20), (0.10, 0.08, 0.12))), 1.10, 84, held=[0, 10, 21, 31], tears=CUTS[kind], push=95, waves=4, seed=8, seconds=2.4)
        p.drape(made, long, NARROW_BOX, (3, 2), CUTS[kind])
    return p


@functools.cache
def roll(half, thick, seed):
    """A cloth rolled up and tied: thick between its ties, drawn in under them, its hem hanging out a little."""
    p = Banner(seed)
    ties = np.linspace(-0.72, 0.72, 4 if half > 60 else 3) * half
    y = np.unique(np.concatenate((np.linspace(-half, half, 15), ties, ties - 4, ties + 4)))
    around = 14
    a = np.arange(around) / around * 2 * np.pi
    rings = []
    for one in y:
        near = np.min(np.abs(one - ties))
        r = thick * (1 - 0.30 * np.exp(-((near / 5.0) ** 2))) * (1 + 0.07 * np.sin(3 * a + one * 0.05) + 0.05 * np.sin(5 * a - one * 0.11 + 2))
        drop = 2.2 * np.sin(np.pi * (one / half + 1) / 2) + 1.5 * np.sin(one * 0.09)
        rings.append(np.column_stack((np.cos(a) * r * 0.92, np.full(around, one), np.sin(a) * r - thick - drop)))
    box = WIDE_BOX if half > 60 else NARROW_BOX
    rings = np.array(rings)
    faces, places = [], []
    corners = rings.reshape(-1, 3)
    spots = np.stack(np.broadcast_arrays(box[0] + (y[:, None] / half + 1) / 2 * (box[2] - box[0]), box[1] + 0.30 * np.abs(((np.arange(around + 1) / around)[None] * 2) - 1) * (box[3] - box[1])), -1)
    for i in range(len(y) - 1):
        for j in range(around):
            k = (j + 1) % around
            faces.append((i * around + j, i * around + k, (i + 1) * around + k, (i + 1) * around + j)[::-1])
            places.append((spots[i, j], spots[i, j + 1], spots[i + 1, j + 1], spots[i + 1, j])[::-1])
    for i, order in ((0, range(around)), (len(y) - 1, range(around - 1, -1, -1))):
        ring = tuple(i * around + j for j in order)
        faces.append(ring[::-1])
        places.append([(box[0] + 0.05 + corners[k, 0] / 600, box[1] + 0.05 + corners[k, 2] / 600) for k in ring[::-1]])
    p.add(corners, faces, places, shade=np.full(len(corners), 0.5))
    # ITS HEM hangs out of the roll.
    n = 13
    x = np.linspace(-half * 0.97, half * 0.93, n)
    low = thick * 0.75 + 9 * np.abs(np.sin(x * 0.045 + 1)) + p.rng.uniform(0, 4, n)
    sheet = np.stack([np.column_stack((np.full(n, thick * 0.80) + e * 3, x, -thick - 1.6 - s * low)) for s, e in ((0, 0), (0.5, 0.5), (1, 0.2))])
    flat = np.stack([np.column_stack((box[0] + (x / half + 1) / 2 * (box[2] - box[0]), np.full(n, box[1] + (1 - s) * 0.05))) for s in (0, 0.5, 1)]).reshape(-1, 2)
    faces = [(i * n + j, i * n + j + 1, (i + 1) * n + j + 1, (i + 1) * n + j)[::-1] for i in range(2) for j in range(n - 1)]
    p.add(sheet.reshape(-1, 3), faces, [flat[list(f)] for f in faces], shade=np.full(3 * n, 0.5))
    return p


@functools.cache
def ties(half, thick, seed):
    """The cords round a rolled cloth and over the yard."""
    p = Banner(seed + 40)
    for one in np.linspace(-0.72, 0.72, 4 if half > 60 else 3) * half:
        a = np.linspace(0, 2 * np.pi, 13, endpoint=False)
        off = 2.2 * np.sin(np.pi * (one / half + 1) / 2) + 1.5 * np.sin(one * 0.09)
        for more in (-1.3, 1.3):
            p.rope(np.column_stack((np.cos(a) * thick * 0.72, one + more + 0.6 * np.sin(2 * a), np.sin(a) * thick * 0.78 - thick - off)), 1.0, 5, closed=True)
        end = np.array((thick * 0.74, one, -thick - off))
        p.rope([end, end + (3, 2, -5), end + (2, 1, -15)], 0.9, 5, 6)
        p.rope([end, end + (3, -3, -4), end + (3, -4, -11)], 0.9, 5, 6)
    return p


@functools.cache
def pole():
    p = Banner(511)
    p.beam([(0, 0, -22), (1.5, -1, 120), (-1, 1, 250), (0, 0, 372)], (12, 11, 9), (12, 11, 9), (1, 0, 0), every=32)
    # ITS HEAD: a broad iron blade with a cross under it, and an iron shoe.
    p.iron([(0, 0, 352), (0, 0, 374)], 11.6, 11.6, (1, 0, 0), every=20)
    p.blade([(0, 0, 370), (0, 0, 392), (0, 0, 420)], (9, 15, 1.5), 2.6, (0, 1, 0), 7, True, 0.04)
    p.iron([(0, -13, 377), (0, 0, 375), (0, 13, 377)], 3.6, 3.0, (0, 0, 1), every=9)
    for z in (6, 60, 238):
        p.band((0, 0, z), (0, 0, 1), 12.0 - z * 0.008, 12.0 - z * 0.008, 6.0, 0.9, (1, 0, 0))
    # THE YARD, lashed crosswise, with iron at its ends.
    p.beam([(BEFORE, -LONG / 2, YARD - 2), (BEFORE, 0, YARD + 1.5), (BEFORE, LONG / 2, YARD - 1)], (7, 9, 7), (7, 9, 7), (0, 0, 1), every=30)
    for sign in (-1, 1):
        p.iron([(BEFORE, sign * (LONG / 2 - 9), YARD - 1.6), (BEFORE, sign * (LONG / 2 + 2), YARD - 1.6)], 8.6, 8.6, UP_, every=20)
        limb(p, [(BEFORE, sign * (LONG / 2 + 1), YARD - 1.6), (BEFORE, sign * (LONG / 2 + 13), YARD)], (3.4, 0.7), "iron", 6)
        for turned in (0, 1, 2):
            a = np.linspace(0, 2 * np.pi, 14, endpoint=False)
            slant = unit((0, sign * 0.75, 1))
            across = np.cos(a)[:, None] * np.array((11.6, 0, 0)) + np.sin(a)[:, None] * slant * 9.4
            p.rope(across + (BEFORE / 2, sign * turned * 2.1 - sign * 2.1, YARD), 1.1, 5, closed=True)
        # TWO STAYS from the yard to the pole.
        p.rope([(BEFORE, sign * 64, YARD + 4), (4, sign * 30, YARD + 14), (1, sign * 5, 364)], 1.0, 5, 16)
    # WEDGES and thrown up earth hold it.
    for degrees in (25, 150, 265):
        out = turn((1.0, 0, 0), (0, 0, 1), degrees)
        p.beam([out * 24 + (0, 0, -4), out * 7 + (0, 0, 30)], (9, 6), (6, 3), out, every=40)
    p.heap(NOWHERE, (46, 42), 512, 17, 620, 6, 7, (np.zeros(2), 14))
    return p


UP_ = (0, 0, 1)


@functools.cache
def flag():
    """One of the small flags that stand 12 m from the banner all round it."""
    p = Banner(521)
    p.beam([(0, 0, -12), (1, 1, 60), (-1, 2, 128)], (4.6, 3.6), (4.6, 3.6), (1, 0, 0), cut=0.7, every=34)
    limb(p, [(-1, 2, 126), (-1, 2, 139)], (2.2, 0.4), "iron", 6)
    p.rope([(3.0 * np.cos(a), 3.0 * np.sin(a) + 1.8, 116 + 0.5 * np.sin(2 * a)) for a in np.arange(9) / 9 * 2 * np.pi], 0.8, 5, closed=True)
    p.heap(NOWHERE, (19, 17), 522, 7, 160, 2, 3, (np.zeros(2), 6))
    return p


@functools.cache
def flag_cloth():
    p = Banner(523)
    # IT HANGS from its one edge at the stick and droops, as a wet cloth does in still air.
    columns, long = 20, 46.0
    top = np.column_stack((np.linspace(0, 6, columns), np.linspace(3, 45, columns), np.linspace(-2, -11, columns)))
    made = hung(top, long * ragged(columns, 53, 0.20, ((0.95, 0.35, 0.35),)), 1.12, 26, held=[0, 1, 9, 19], waves=3, seed=4)
    p.drape(made, long, SMALL_BOX, (3, 2))
    return p


def banner(state):
    def made():
        if state == "flag":
            return {"flag": (flag(), NOWHERE, NOWHERE), "flag_cloth": (flag_cloth(), (0, 0, 120), NOWHERE)}
        parts = {"pole": (pole(), NOWHERE, NOWHERE)}
        if state == "rolled":
            parts |= {"cloth_rolled": (roll(70, 11, 531), WIDE_AT, NOWHERE), "ties": (ties(70, 11, 531), WIDE_AT, NOWHERE)}
        else:
            parts["cloth_planted"] = (cloth("wide"), WIDE_AT, NOWHERE)
        if state == "held":
            parts["cloth_held"] = (cloth("narrow"), NARROW_AT, NOWHERE)
        else:
            parts |= {"cloth_second": (roll(44, 8.5, 532), NARROW_AT, NOWHERE), "ties_second": (ties(44, 8.5, 532), NARROW_AT, NOWHERE)}
        return parts

    return made


BANNER = {name: (banner(name), 1.0) for name in ("rolled", "planted", "held", "flag")}
