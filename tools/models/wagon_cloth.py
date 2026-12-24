"""The wagon's canvas and its sacks: made as fine cloth that falls, hangs and is filled, and then drawn onto a lighter one.

    python wagon_cloth.py <folder>     writes `wagon_cloth_colour.png`, `_normal.png` and `_orm.png`, 2048 by 2048

THE CANVAS is a net of 21,000 corners that is laid over the hoops, tied down at the holes in its hem and pressed by two ropes; between two hoops it sags
by its own weight. THREE SACKS are filled and laid where they lie on the wagon. The game's model takes every third corner of each; what is lost by that,
the small folds, stands in the picture of its normals. The weave, the seams, the patches with their thread, the hem and the dirt that lies in the
folds are drawn in centimetres of the cloth itself, so nothing is stretched.

Numbers only, no Blender. A place ON THE CLOTH is (s, t): for the canvas `s` runs from the wagon's right side over the top to its left, `t` from its front to
behind; for a sack `s` runs round it and `t` from its bottom to its mouth.
"""

from __future__ import annotations

import functools
import pathlib
import sys

import numpy as np
from cloth import Box, Cloth, Floor, Grain, Pressed, Rods, Threads, looks, woven
from war_parts import turn, unit
from war_surfaces import mix, noise, step

SIZE = 2048
#: Every how many corners of the fine cloth the light one has a corner: the canvas, and a sack.
EVERY, SACK_EVERY = 4, 3

# the wagon's frame, as far as the canvas has to know it --------------------------------------------------------------------------

#: The bed: its floor's height, half its width there, and where it begins and ends.
FLOOR, HALF, BACK, FRONT = 77.0, 55.0, -136.0, 124.0
#: Where the hoops stand, how high each is, how far its top hangs over to one side, and how far it is bent out of its round: no two alike.
HOOPS = (-121.0, -46.0, 32.0, 108.0)
BENT = {"high": (0.93, 1.07, 0.95, 1.04), "aside": (-5.0, 4.0, -3.0, 6.0), "kink": (0.05, -0.035, 0.045, -0.04)}
#: The hoops' feet stand in the tops of the posts.
FOOT, FOOT_UP = 66.0, 111.0


def hoop_line(x, count=17, lean=0.0):
    """The way of a bent hoop from the right side over the top to the left one; between two hoops it is the mean of both."""
    high, aside, kink = (np.interp(x, HOOPS, BENT[k]) for k in ("high", "aside", "kink"))
    a = np.linspace(0, np.pi, count)
    # FLATTER AT THE TOP than a round: green wood bent over a load.
    far = 1 + kink * np.sin(3 * a + 0.6) * np.sin(a)
    y, z = -FOOT * np.cos(a) * (1 + 0.03 * np.sin(a)) * far + aside * np.sin(a), FOOT_UP + 97 * high * np.sin(a) ** 0.75 * far
    return np.stack((x + lean * np.sin(a), y, z), 1)


def evenly(line, count):
    """The same way with its points at equal distances."""
    far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))))
    return np.stack([np.interp(np.linspace(0, far[-1], count), far, line[:, k]) for k in range(3)], 1), far[-1]


def outward(line):
    return unit(np.cross(AHEAD, np.gradient(line, axis=0)))


AHEAD = np.array((1.0, 0, 0))

# the canvas ------------------------------------------------------------------------------------------------------------------

#: Its size when it is flat, and the fine net's rows and columns: one more than a multiple of `EVERY`.
WIDE, LONG = 292.0, 226.0
ROWS, COLUMNS = 4 * 34 + 1, 4 * 44 + 1
#: Where along the wagon each length of it comes to lie: a little more cloth than way between two hoops, and that is what sags.
LIES = ((0.0, 18.5, 98.0, 179.5, 226.0), (127.0, 108.0, 31.0, -46.0, -91.0))
#: The burnt hole (s, t, how far it reaches), and the tear: beside which column it runs, and from which row back.
HOLE, TEAR = (206.0, 62.0, 13.0), (4 * 18, 4 * 16)
#: The holes in the hem through which the cord goes: how far from the edge, and how far apart.
HEM, APART = 3.6, 19.0
#: Two ropes over the top: where each begins at the right side and ends at the left one, and how deep it presses.
ROPES = ((76.0, 66.0, 13.0), (10.0, -18.0, 13.5))
#: The rain: how many streaks run down each side, and how much of the hem stays wet, in cm.
RAIN, WET = 74, 38.0
#: Behind each wheel, from its foremost place on the cloth on, the road throws dirt up at the cover (along the cloth, and how far up).
THROWN = ((44.0, 84.0), (200.0, 72.0))
#: The patches: where, how large, how much turned, and which cloth.
PATCHES = ((92, 44, 34, 27, 7, 0), (160, 128, 26, 33, -11, 1), (232, 104, 30, 24, 16, 2))


def cord_holes():
    """(s, t) of every hole in the hem, right side and left."""
    t = np.arange(8.0, 176.0, APART)
    return [np.stack((np.full(len(t), s), t), 1) for s in (HEM, WIDE - HEM)]


def laced():
    """(s, t) of the holes along the front edge, through which it is laced to the first hoop, and of the few places where it is tied to the last one."""
    front, rear = np.arange(24.0, WIDE - 20, 20.4), np.array((47.0, 97.0, 178.0, 239.0))
    return np.stack((front, np.full(len(front), HEM)), 1), np.stack((rear, np.full(len(rear), LIES[0][3] - 1.0)), 1)


def flat_canvas():
    """Where every corner lies on the flat cloth: an even net, drawn together at the tear and round the hole, and short where its rear edge is torn off."""
    rng = np.random.default_rng(31)
    t, s = np.meshgrid(np.linspace(0, LONG, ROWS), np.linspace(0, WIDE, COLUMNS), indexing="ij")
    j = np.arange(COLUMNS)
    torn = 0.93 + 0.05 * np.sin(j / 11 + 0.5) + 0.035 * np.sin(j / 3.7) + np.interp(j, np.arange(0, COLUMNS + 3, 4), rng.uniform(-0.035, 0.035, len(np.arange(0, COLUMNS + 3, 4))))
    torn -= 0.13 * np.exp(-(((j - TEAR[0] - 2) / 9) ** 2)) + 0.10 * np.exp(-(((j - 132) / 8) ** 2))
    # ONLY THE LAST THIRD is drawn together where the edge is torn off short: the hem and the front stay as they are.
    share = t / LONG
    t = t * (1 + (np.clip(torn, 0, 1) - 1) * np.clip((share - 0.55) / 0.45, 0, 1) ** 1.2)
    # THE TEAR begins as a slit no wider than a finger.
    first, begins = TEAR
    i = np.arange(ROWS)
    near = np.clip(1 - np.abs(j - first - 2) / 14, 0, 1) ** 1.5
    shut = np.clip((i - begins + 3) / 3, 0, 1)
    s = s - np.sign(j - first - 2) * near * shut[:, None] * (2.0 * WIDE / (COLUMNS - 1) - 0.35)
    # THE HOLE: a square of the net becomes a ragged round.
    x, y, reach = HOLE
    r0, c0, half = hole_at()
    dr, dc = i[:, None] - r0, j[None] - c0
    ring = np.maximum(np.abs(dr), np.abs(dc)) / half
    a = np.arctan2(dr, dc + 0.0 * dr)
    ragged = reach * (1 + 0.16 * np.sin(3 * a + 1) + 0.12 * np.sin(7 * a) + 0.08 * np.sin(11 * a + 2))
    pull = np.where(ring >= 0.99, np.exp(-(ring - 1) * 1.5), 0)
    s = s + pull * (x + np.cos(a) * ragged * np.maximum(ring, 1) ** 0.5 - s)
    t = t + pull * (y + np.sin(a) * ragged * np.maximum(ring, 1) ** 0.5 - t)
    return np.stack((s, t), -1)


def hole_at():
    """The row and column of the hole's middle, and how many steps it reaches: on corners that the light cloth has too."""
    x, y, _ = HOLE
    return round(y / LONG * (ROWS - 1) / EVERY) * EVERY, round(x / WIDE * (COLUMNS - 1) / EVERY) * EVERY, 2 * EVERY


def gone(rows, columns, every=1):
    """Which cells of the net are not there: the hole and the tear. `every`: of the light cloth."""
    i, j = np.meshgrid(np.arange(rows - 1), np.arange(columns - 1), indexing="ij")
    r0, c0, half = (k // every for k in hole_at())
    first, begins = (k // every for k in TEAR)
    return ((i >= r0 - half) & (i < r0 + half) & (j >= c0 - half) & (j < c0 + half)) | ((j >= first) & (j < first + EVERY // every) & (i >= begins))


def corners_there(cells):
    """A corner is there when one of the cells round it is."""
    out = np.zeros((cells.shape[0] + 1, cells.shape[1] + 1), bool)
    for a in (0, 1):
        for b in (0, 1):
            out[a : a + cells.shape[0], b : b + cells.shape[1]] |= ~cells
    return out


class Sides:
    """The wagon's side boards and the posts on them: cloth hangs down outside of both."""

    def __call__(self, p):
        out = p.copy()
        post = np.min(np.abs(p[:, 0, None] - np.array(HOOPS)), 1) < 4.6
        wall = 58.6 + 0.16 * (p[:, 2] - 78) + np.where(post & (p[:, 2] < FOOT_UP + 2), 6.6, 0.0)
        low = (p[:, 2] < 118) & (np.abs(p[:, 1]) < wall) & (np.abs(p[:, 1]) > 48)
        out[low, 1] = np.sign(p[low, 1]) * wall[low]
        return out


def rope_ways():
    """The two ropes over the top, from side board to side board."""
    out = []
    for x0, x1, deep in ROPES:
        line, _ = evenly(np.array([hoop_line(x, 90)[k] for k, x in enumerate(np.linspace(x0, x1, 90))]), 90)
        share = np.linspace(0, 1, 90)
        out.append((line - outward(line) * (deep * np.sin(np.pi * share) ** 0.5)[:, None], outward(line)))
    return out


def hem_drawn(p, there, deep=7, over=9):
    """A cord is sewn into the hem: near the front and the two side edges the cloth has only the wide waves, none of the small ones."""
    wide = np.exp(-(np.linspace(-1.8, 1.8, 2 * over + 1) ** 2))
    p = p.copy()
    for edge, good, share in ((p, there, 1.0), (p.swapaxes(0, 1), there.T, 0.8), (p.swapaxes(0, 1)[::-1], there.T[::-1], 0.8)):
        for i in range(deep):
            line, known = edge[i], good[i].astype(float)
            count = np.arange(len(line))
            soft = np.zeros_like(line)
            total = np.zeros(len(line))
            for k, w in zip(range(-over, over + 1), wide, strict=True):
                j = np.clip(count + k, 0, len(line) - 1)
                # AT ITS ENDS the line goes on as it came, so that it does not get shorter.
                soft += (w * known[j])[:, None] * line[j]
                total += w * known[j]
            end = np.clip(np.minimum(count, len(line) - 1 - count) / over, 0, 1)
            much = share * (1 - (i / deep) ** 2) * end * (total > 0.6 * wide.sum()) * (known > 0)
            edge[i] = line + much[:, None] * (soft / np.maximum(total, 1e-6)[:, None] - line)
    return p


@functools.cache
def canvas(seconds=1.5):
    """The fine canvas at rest: where its corners lie on the cloth, and in the world."""
    lies = flat_canvas()
    x = np.interp(lies[..., 1], *LIES)
    p = np.empty((ROWS, COLUMNS, 3))
    for i in range(ROWS):
        line = hoop_line(max(x[i].mean(), HOOPS[1]), 200)
        line = line + outward(line) * 4.5
        line = np.vstack((line[0] - np.array((0, -0.5, 1)) * np.linspace(24, 1, 24)[:, None], line, line[-1] - np.array((0, 0.5, 1)) * np.linspace(1, 24, 24)[:, None]))
        far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))))
        where = lies[i, :, 0] - WIDE / 2 + far[-1] / 2
        p[i] = np.stack((x[i], np.interp(where, far, line[:, 1]), np.interp(where, far, line[:, 2])), -1)
    p += 0.25 * np.stack([noise(np.dstack((lies, 0 * x)), 7, k) for k in range(3)], -1)
    there = corners_there(gone(ROWS, COLUMNS))
    cloth = Cloth(p.reshape(-1, 3), woven(ROWS, COLUMNS, there=there, lies=lies, stiff=0.16, broad=0.5))
    # THE CORD holds the hem at its holes.
    held, goal = [], []
    for sign, holes in zip((-1, 1), cord_holes(), strict=True):
        for s, t in holes:
            k = np.argmin(((lies - (s, t)) ** 2).sum(-1).ravel())
            held.append(k)
            post = np.min(np.abs(np.interp(t, *LIES) - np.array(HOOPS))) < 7
            goal.append((np.interp(t, *LIES), sign * (68.5 if post else 65.5), 99.5 + 1.2 * np.sin(t)))
    # AT THE FRONT it is drawn round the hoop and laced to it, at the last hoop tied to it in a few places.
    for holes, hoop, off in zip(laced(), (HOOPS[3], HOOPS[1]), ((4.5, 1.6), (0.0, 2.6)), strict=True):
        line = hoop_line(hoop, 400)
        far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))))
        out = outward(line)
        for s, t in holes:
            held.append(np.argmin(((lies - (s, t)) ** 2).sum(-1).ravel()))
            k = np.argmin(np.abs(far - far[-1] / 2 - (s - WIDE / 2) * 0.955))
            goal.append(line[k] + out[k] * off[1] + AHEAD * off[0])
    held, goal = np.array(held), np.array(goal)
    cloth.light[held] = 0
    # THE REAR EDGE of the hem is loose; the front one lies round its hoop.
    lines = [hoop_line(h, 160) for h in HOOPS]
    under = [Rods(lines, [outward(one) for one in lines], 2.3), Sides()]
    under += [Pressed(way, outs) for way, outs in rope_ways()]
    start = cloth.p[held].copy()
    parts = max(1, round(seconds * 6))
    # HEAVY CANVAS HARDLY STRETCHES: with half its weight it does so as little here, and hangs by its own slack.
    lifted = np.array((0, 0, 620.0))
    for k in range(parts):
        cloth.p[held] = start + (goal - start) * min(1.0, 2 * (k + 1) / parts)
        cloth.fall(1 / 6, under, push=lambda p, v: np.broadcast_to(lifted, p.shape), calm=0.965 if k < parts - 2 else 0.88, rounds=14, grip=0.97)
    return lies, hem_drawn(cloth.p.reshape(ROWS, COLUMNS, 3), there), there


# the sacks -------------------------------------------------------------------------------------------------------------------

ROUND, TALL = 88.0, 82.0
SACK_ROWS, SACK_COLUMNS, TIED = 3 * 16 + 1, 57, 3 * 13
#: Each sack: its middle, which way its mouth looks, how full it is, and what it lies on.
SACKS = (
    ((-57.0, 22.0, 136.0), (0.25, 1, 0.0), 0.80, "crate"),
    ((-60.0, -29.0, 100.0), (1, 0.12, 0.0), 0.86, "bed"),
    ((84.0, -4.0, 100.0), (-0.2, 1, 0.0), 0.92, "bed"),
)
CRATE = ((-57.0, 22.0, FLOOR + 20.0), (62.0, 50.0, 47.0))


@functools.cache
def sack(number, seconds=1.6):
    """A filled sack at rest: rows from its sewn bottom to its open mouth, tied a hand's breadth below it."""
    middle, along, full, on = SACKS[number]
    along = unit(along)
    side = unit(np.cross((0, 0, 1), along))
    a = np.arange(SACK_COLUMNS) / SACK_COLUMNS * 2 * np.pi
    t = np.linspace(0, TALL, SACK_ROWS)
    radius = ROUND / (2 * np.pi)
    wave = 1 + 0.02 * noise(np.stack((np.cos(a) * 20, np.sin(a) * 20, 0 * a), -1), 6, number)
    flat = np.clip(t / 16, 0.12, 1) ** 0.5
    p = np.asarray(middle) + along * (t - TIED / SACK_ROWS * TALL / 2)[:, None, None]
    p = p + side * (radius * np.cos(a) * wave * (2 - flat[:, None]) ** 0.4)[..., None] + np.array((0, 0, 1)) * (radius * np.sin(a) * flat[:, None])[..., None]
    lies = np.stack(np.broadcast_arrays(a * radius, t[:, None]), -1)
    threads = woven(SACK_ROWS, SACK_COLUMNS, (TALL / (SACK_ROWS - 1), ROUND / SACK_COLUMNS), closed=True, stiff=0.04)
    # THE BOTTOM is sewn flat: each corner to the one over it.
    k = np.arange(1, SACK_COLUMNS // 2 + 1)
    threads.append(Threads(np.stack((k, SACK_COLUMNS - k), 1), 0.4, 0.8))
    n = np.arange(SACK_COLUMNS)
    ring = TIED * SACK_COLUMNS + n
    tie = [Threads(np.stack((ring, TIED * SACK_COLUMNS + (n + SACK_COLUMNS // 2) % SACK_COLUMNS), 1), 1.0, 1.0, slack=True)]
    under = [Floor(FLOOR + 0.6)]
    if on == "crate":
        under.append(Box(*CRATE))
    one = Cloth(p.reshape(-1, 3), threads)
    filled = TIED - 7
    grain = Grain(SACK_COLUMNS, filled, np.pi * radius**2 * filled / SACK_ROWS * TALL * full * 0.98)
    parts = max(2, round(seconds * 5))
    for k in range(parts):
        # THE CORD is drawn tight little by little.
        tie[0].long = np.full(SACK_COLUMNS, 2 * radius * max(0.0, 1 - 2.2 * (k + 1) / parts) + 4.6)
        tie[0].groups = [(b, c, np.full(len(b), tie[0].long[0])) for b, c, _ in tie[0].groups]
        one.threads = threads + tie
        one.fall(1 / 5, under, filled=(grain,), calm=0.95 if k < parts - 2 else 0.85, grip=0.97)
        # IT WOULD ROLL a hand's breadth while it settles: it is put back over its place.
        one.p[:, :2] += np.array(middle[:2]) - one.p[:, :2].mean(0)
    return lies, one.p.reshape(SACK_ROWS, SACK_COLUMNS, 3)


# what is left of the canvas on a damaged wagon and beside a broken one -------------------------------------------------------


@functools.cache
def rag(x, y0, y1, long, seed, step_=4.6):
    """A piece of the canvas that still hangs on the hoop at `x` between two sides, torn into strips below. Its corners are those the game gets."""
    rng = np.random.default_rng(seed)
    line = hoop_line(x, 300)
    line = line[(line[:, 1] >= min(y0, y1)) & (line[:, 1] <= max(y0, y1))]
    line = line + outward(line) * 1.6
    far = np.linalg.norm(np.diff(line, axis=0), axis=1).sum()
    columns, rows = max(5, round(1.12 * far / step_)) + 1, max(6, round(long / step_)) + 1
    top, _ = evenly(line, columns)
    j = np.arange(columns)
    slits = {int(c): int(rows * rng.uniform(0.2, 0.6)) for c in rng.choice(np.arange(2, columns - 2), max(1, columns // 6), replace=False)}
    ends = np.ones(columns)
    edges = [0, *sorted(slits), columns]
    for a, b in zip(edges[:-1], edges[1:], strict=True):
        ends[a:b] = rng.uniform(0.45, 1.0) * (1 - 0.22 * rng.uniform(0, 1, b - a))
    t = np.linspace(0, long, rows)[:, None] * np.where(np.linspace(0, 1, rows)[:, None] > 0.15, ends, 1)
    t = np.maximum.accumulate(t, 0)
    s = np.broadcast_to(j * step_, t.shape)
    lies = np.stack((s, t), -1)
    out = np.where(x > 0, 1.0, -1.0)
    p = top[None] + np.stack((out * (0.5 + 0.35 * t) + 2 * np.sin(s / 7 + seed), 0 * t, -0.8 * t), -1)
    there = np.ones((rows, columns), bool)
    cells = np.zeros((rows - 1, columns - 1), bool)
    for c, start in slits.items():
        cells[start:, c - 1] = True
    pairs = woven(rows, columns, there=there, lies=lies, stiff=0.05)
    # A SLIT cuts every thread that would cross it.
    for one in pairs:
        kept = []
        for a, b, far_ in one.groups:
            ra, ca, rb, cb = a // columns, a % columns, b // columns, b % columns
            cut = np.zeros(len(a), bool)
            for c, start in slits.items():
                cut |= (np.minimum(ca, cb) < c) & (np.maximum(ca, cb) >= c) & (np.maximum(ra, rb) > start)
            kept.append((a[~cut], b[~cut], far_[~cut]))
        one.groups = [k for k in kept if len(k[0])]
    cloth = Cloth(p.reshape(-1, 3), pairs)
    cloth.light[:columns] = 0
    lines = [hoop_line(x, 160)]
    cloth.fall(2.2, [Rods(lines, [outward(lines[0])], 1.4, 2.0), Sides()], calm=0.95)
    return lies + rng.uniform((20, 20), (WIDE - 110, LONG - 95)), cloth.p.reshape(rows, columns, 3), cells


@functools.cache
def fallen(middle, size, degrees, seed, over=(), step_=5.6):
    """A piece of the canvas that fell: it lies in the folds it made as it came down, over what lies there (`over`: middle and size of boxes)."""
    rng = np.random.default_rng(seed)
    rows, columns = (round(k / step_) + 1 for k in size)
    t, s = np.meshgrid(np.arange(rows) * step_, np.arange(columns) * step_, indexing="ij")
    ragged = 1 + 0.10 * noise(np.stack((s, t, 0 * s), -1), 26, seed)
    s = (s - size[1] / 2) * ragged + size[1] / 2
    lies = np.stack((s, t), -1)
    q = np.stack((t - size[0] / 2, s - size[1] / 2, 0 * s), -1)
    # IT COMES DOWN GATHERED: closer together than it is wide, and in waves.
    wave = noise(q * (0.6, 1.0, 1), 24, seed + 1) + 0.5 * noise(q, 11, seed + 2)
    q = q * (0.66, 0.58, 1) + np.stack((5 * noise(q, 19, seed + 3), 4 * noise(q, 23, seed + 4), 30 + 20 * wave), -1)
    q = turn(q.reshape(-1, 3), (0, 0, 1), degrees) + np.asarray(middle, float)
    cloth = Cloth(q, woven(rows, columns, lies=lies, stiff=0.10))
    cloth.fall(1.1, [Floor(0.5), *(Box(*one, 1.0) for one in over)], calm=0.93, grip=0.9)
    return lies + rng.uniform((10, 10), (WIDE - size[1] - 10, max(11, LONG - size[0] - 10))), cloth.p.reshape(rows, columns, 3), np.zeros((rows - 1, columns - 1), bool)


# from the fine cloth to the light one ----------------------------------------------------------------------------------------

#: Where each cloth lies in the picture: its lower left corner and its size, in shares of it, and how many centimetres of cloth that is.
SHARE = 0.755
PLACES = {"canvas": ((0.0, 0.0), (1.0, SHARE), (WIDE, LONG)), **{f"sack{k}": ((k / 3, SHARE), (1 / 3, 1 - SHARE), (ROUND, TALL)) for k in range(3)}}
RIM = 3 / SIZE


def spot(name, lies):
    """Where places on a cloth lie in the picture."""
    low, size, cm = (np.array(k) for k in PLACES[name])
    return low + RIM + lies / cm * (size - 2 * RIM)


def smooth_looks(p, closed, cells=None):
    """How the corners of a light cloth look outward, as the game will light them: the sum of the faces round each."""
    rows, columns = p.shape[:2]
    out = np.zeros_like(p)
    j = np.arange(columns if closed else columns - 1)
    k = (j + 1) % columns
    a, b, c, d = p[:-1][:, j], p[:-1][:, k], p[1:][:, k], p[1:][:, j]
    face = np.cross(c - a, d - b)
    if cells is not None:
        face = np.where(cells[..., None], 0, face)
    for i in (slice(0, rows - 1), slice(1, rows)):
        for one in (j, k):
            np.add.at(out, (np.arange(rows)[i][:, None], one[None]), face)
    return unit(out)


def between(light, rows, columns, closed, every):
    """What the light cloth has at the corners of the fine one: straight lines from corner to corner."""
    r, c = np.arange(rows) / every, np.arange(columns) / every
    i = np.minimum(r.astype(int), light.shape[0] - 2)
    j = c.astype(int) if closed else np.minimum(c.astype(int), light.shape[1] - 2)
    f, g = (r - i)[:, None, None], (c - j)[None, :, None]
    k = (j + 1) % light.shape[1]
    top = light[i][:, j] * (1 - g) + light[i][:, k] * g
    low = light[i + 1][:, j] * (1 - g) + light[i + 1][:, k] * g
    return top * (1 - f) + low * f


def folds(lies, p, closed=False, cells=None):
    """The fine folds as seen from the light cloth: its normals (along s, along t, outward) and how deep each corner lies in a fold, in centimetres."""
    rows, columns = p.shape[:2]
    every = SACK_EVERY if closed else EVERY
    light = p[::every, ::every]
    n = between(smooth_looks(light, closed, cells), rows, columns, closed, every)
    n = unit(n)
    across = np.roll(light, -1, 1) - np.roll(light, 1, 1) if closed else np.gradient(light, axis=1)
    one = between(unit(across), rows, columns, closed, every)
    one = unit(one - n * (one * n).sum(-1, keepdims=True))
    two = np.cross(n, one)
    down = between(unit(np.gradient(light, axis=0)), rows, columns, closed, every)
    two = two * np.sign((two * down).sum(-1, keepdims=True))
    own = looks(p, rows, columns, closed)
    own = own * np.sign((own * n).sum(-1, keepdims=True))
    calm = p.copy()
    for _ in range(10):
        wide = np.concatenate((calm[:, -1:], calm, calm[:, :1]), 1) if closed else np.concatenate((2 * calm[:, :1] - calm[:, 1:2], calm, 2 * calm[:, -1:] - calm[:, -2:-1]), 1)
        calm = (wide[:, :-2] + wide[:, 1:-1] * 2 + wide[:, 2:]) / 4
        tall = np.concatenate((2 * calm[:1] - calm[1:2], calm, 2 * calm[-1:] - calm[-2:-1]))
        calm = (tall[:-2] + tall[1:-1] * 2 + tall[2:]) / 4
    deep = ((calm - p) * n).sum(-1)
    return np.stack([(own * k).sum(-1) for k in (one, two, n)], -1), deep


def onto(lies, fields, wide, high, cm, closed=False):
    """Fields that are known at the corners of a cloth, for every dot of its picture (`high` x `wide` dots, `cm` of cloth)."""
    if closed:
        lies = np.concatenate((lies, lies[:, :1] + (cm[0], 0)), 1)
        fields = [np.concatenate((f, f[:, :1]), 1) for f in fields]
    rows, columns = lies.shape[:2]
    many = int(np.ceil(1.5 * max(wide / (columns - 1), high / (rows - 1))))
    r, c = np.linspace(0, rows - 1, (rows - 1) * many + 1), np.linspace(0, columns - 1, (columns - 1) * many + 1)

    def finer(f):
        f = f.reshape(rows, columns, -1).astype(np.float32)
        i, j = np.minimum(r.astype(int), rows - 2), np.minimum(c.astype(int), columns - 2)
        a, b = (r - i)[:, None, None].astype(np.float32), (c - j)[None, :, None].astype(np.float32)
        return (f[i][:, j] * (1 - b) + f[i][:, j + 1] * b) * (1 - a) + (f[i + 1][:, j] * (1 - b) + f[i + 1][:, j + 1] * b) * a

    at = finer(lies)
    x, y = np.clip((at[..., 0] / cm[0] * wide).astype(int), 0, wide - 1), np.clip((at[..., 1] / cm[1] * high).astype(int), 0, high - 1)
    hit = np.zeros((high, wide), bool)
    hit[y, x] = True
    out = []
    for f in fields:
        made = finer(f)
        one = np.zeros((high, wide, made.shape[-1]), np.float32)
        one[y, x] = made
        out.append(one)
    # DOTS THAT NO CLOTH COVERS take what lies before them on the same line, first down the picture and then across it.
    for axis in (0, 1):
        for flip in (False, True):
            if hit.all():
                break
            seen, own = (np.flip(hit, axis), [np.flip(one, axis) for one in out]) if flip else (hit, out)
            where = np.arange(seen.shape[axis]).reshape(-1, 1) if axis == 0 else np.arange(seen.shape[axis]).reshape(1, -1)
            last = np.maximum.accumulate(np.where(seen, where, -1), axis)
            good = last >= 0
            pick = np.maximum(last, 0)
            rows, columns = np.indices(seen.shape)
            own = [np.where(good[..., None], one[pick, columns] if axis == 0 else one[rows, pick], one) for one in own]
            hit, out = (np.flip(good, axis), [np.flip(one, axis) for one in own]) if flip else (good, own)
    return out


# what is drawn on them -------------------------------------------------------------------------------------------------------


class Sheet:
    """A piece of cloth as dots: its places in centimetres, its colour, its height and how rough it is."""

    def __init__(self, wide, high, cm, seed):
        self.s, self.t = np.meshgrid((np.arange(wide) + 0.5) / wide * cm[0], (np.arange(high) + 0.5) / high * cm[1])
        self.cm, self.seed = cm, seed
        self.colour, self.high, self.rough = np.zeros((high, wide, 3)), np.zeros((high, wide)), np.full((high, wide), 0.93)

    def n(self, size, seed, layers=4, stretch=(1, 1)):
        q = np.stack((self.s * stretch[0], self.t * stretch[1], 0 * self.s), -1)
        return sum(noise(q, size / 2**k, self.seed + seed + 7 * k) * 0.5**k for k in range(layers)) / 1.6

    def weave(self, thread, deep, slubs=0.35):
        """Threads that go over and under each other, some thicker than others. A thread is so many centimetres wide."""
        s, t = self.s + 0.05 * self.n(3, 1, 2), self.t + 0.05 * self.n(3, 2, 2)
        a, b = s / thread, t / thread
        over = ((np.floor(a) + np.floor(b)) % 2).astype(bool)
        warp, weft = np.sin(np.pi * (a % 1)) * (0.6 + 0.4 * np.sin(np.pi * (b % 1))), np.sin(np.pi * (b % 1)) * (0.6 + 0.4 * np.sin(np.pi * (a % 1)))
        thick = 1 + slubs * np.where(over, self.n(0.9, 3, 2, (1, 0.06)), self.n(0.9, 4, 2, (0.06, 1)))
        lies = np.where(over, warp, weft) * thick
        self.high += deep * lies
        return lies

    def stitches(self, a, b, every=0.9, long=0.55, thick=0.13, across=0.0, colour=(0.17, 0.145, 0.11), seed=0):
        """Thread along a line from a to b on the cloth. `across`: how far each stitch reaches to both sides, as when a patch is sewn on over its edge."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        far = np.linalg.norm(b - a)
        ahead = (b - a) / far
        side = np.array((-ahead[1], ahead[0]))
        rng = np.random.default_rng(self.seed + seed)
        dots = self.s.shape[1] / self.cm[0], self.s.shape[0] / self.cm[1]
        for k in range(int(far / every)):
            middle = a + ahead * (k + 0.5 + rng.uniform(-0.12, 0.12)) * every + side * rng.uniform(-0.08, 0.08)
            way = unit(side * across + ahead * (0.35 * across + rng.uniform(-0.15, 0.15))) if across else ahead
            half = across * rng.uniform(0.8, 1.2) if across else long / 2
            reach = half + 0.6
            box = tuple(slice(max(0, int((m - reach) * d)), max(0, int((m + reach) * d) + 1)) for m, d in ((middle[1], dots[1]), (middle[0], dots[0])))
            x, y = self.s[box] - middle[0], self.t[box] - middle[1]
            if not x.size:
                continue
            along, off = np.clip(x * way[0] + y * way[1], -half, half), None
            off = np.hypot(x - along * way[0], y - along * way[1])
            body = np.clip(1 - off / thick, 0, 1) ** 0.5
            pulled = np.exp(-((off / 0.45) ** 2))
            self.high[box] += 0.10 * body - 0.05 * pulled
            tone = np.array(colour) * rng.uniform(0.65, 1.1)
            self.colour[box] = self.colour[box] * (1 - 0.35 * pulled[..., None]) * (1 - (body > 0)[..., None] * 0.9) + tone * (body > 0)[..., None] * 0.9 * (0.6 + 0.4 * body[..., None])


#: The cloths that a soldier had at hand: old sail, sacking, War's faded blue-grey, and a piece of hide-brown blanket.
CLOTHS = {0: ((0.046, 0.053, 0.063), (0.085, 0.095, 0.108)), 1: ((0.080, 0.066, 0.044), (0.150, 0.127, 0.090)), 2: ((0.052, 0.038, 0.027), (0.096, 0.072, 0.052))}


def draw_canvas(sheet, deep, cells_hot):
    """Heavy sailcloth after years on the road: three lengths sewn together, streaked by the rain, wet along its hem, dirt behind the wheels, soot round the burnt hole."""
    s, t = sheet.s, sheet.t
    # COARSE enough for its threads to be seen from 1.5 m, and for the picture to hold them: four dots for each.
    lies = sheet.weave(0.60, 0.055, 0.5)
    # NO CLOUDS: whatever changes its colour runs down it, as the rain does.
    streaks = sheet.n(6, 10, 4, (0.10, 1))
    colour = mix((0.064, 0.056, 0.043), (0.128, 0.113, 0.088), step(streaks + 0.35 * sheet.n(60, 11, 2), -0.9, 1.0))
    # A WIDE LENGTH of War's blue-grey was sewn in between two of sail.
    band = step(t, 116.0, 116.25) * (1 - step(t, 150.0, 150.25))
    blue = mix((0.034, 0.040, 0.049), (0.078, 0.088, 0.101), step(streaks, -0.9, 1.0))
    sheet.colour = mix(colour, blue, 0.93 * band)
    for seam in (56.0, 116.0, 150.0):
        sheet.high += 0.14 * step(t, seam - 1.5, seam - 1.35) * (1 - step(t, seam + 0.2, seam + 0.3))
        for off in (-1.2, -0.15):
            sheet.stitches((0, seam + off), (WIDE, seam + off), 0.95, 0.6, 0.12, seed=int(seam + 10 * off))
    # THE HEM: folded over twice, sewn, and a hole with thread round it for the cord.
    edge = np.minimum(np.minimum(s, WIDE - s), t)
    sheet.high += 0.16 * (1 - step(edge, 5.3, 5.5))
    sheet.colour = mix(sheet.colour, (0.040, 0.033, 0.025), 0.45 * (1 - step(edge, 5.0, 5.6)))
    for a, b in (((5.0, 5.0), (5.0, LONG)), ((WIDE - 5.0, 5.0), (WIDE - 5.0, LONG)), ((5.0, 5.0), (WIDE - 5.0, 5.0))):
        sheet.stitches(a, b, 0.95, 0.6, 0.12, seed=70)
    for number, (x, y, wide, tall, degrees, kind) in enumerate(PATCHES):
        patch(sheet, x, y, wide, tall, degrees, CLOTHS[kind], number)
    wet = rained(sheet)
    x, y, reach = HOLE
    far = np.hypot(s - x, t - y) + 4 * sheet.n(6, 17)
    burnt = np.clip(1.9 - far / reach, 0, 1)
    sheet.colour = mix(sheet.colour, (0.008, 0.007, 0.006), burnt**0.8 * 0.97)
    sheet.colour = mix(sheet.colour, (0.070, 0.036, 0.016), 0.5 * np.clip(1 - np.abs(far - 1.75 * reach) / 5, 0, 1))
    for holes in (*cord_holes(), laced()[0]):
        for hx, hy in holes:
            eyelet(sheet, hx, hy)
    fold_dirt(sheet, deep, lies, 0.24, 0.32)
    sheet.rough = 0.92 + 0.05 * lies - 0.16 * wet
    del cells_hot


def rained(sheet):
    """What the weather and the road did to the cover: streaks that run down from the top, most of them beside the hoops, where the water gathers; a dark
    wet hem, whose lower half the lacing draws under the boards; dirt thrown up behind the wheels. Gives back how wet it is."""
    s, t = sheet.s, sheet.t
    # How far down the cloth lies from the ridge, and how far from its lower edge.
    down, up = np.abs(s - WIDE / 2), np.minimum(s, WIDE - s)
    rng = np.random.default_rng(sheet.seed + 77)
    dark, pale = np.zeros_like(s), np.zeros_like(s)
    sway = 0.8 * sheet.n(16, 80, 2, (1, 0.15)) + 0.12 * sheet.n(3, 81, 2, (1, 0.3))
    for side in (0, 1):
        there = (s >= WIDE / 2) == bool(side)
        for k in range(RAIN):
            at = rng.choice(LIES[0][1:4]) + rng.choice((-1, 1)) * (1.5 + rng.exponential(5.0)) if k % 5 else rng.uniform(4, LONG - 4)
            first = rng.uniform(4, 75)
            last = first + rng.uniform(35, 150)
            wide = rng.uniform(0.35, 1.0) if k % 4 else rng.uniform(1.2, 2.4)
            box = np.abs(t[:, 0] - at) < 6 + 2 * wide
            along = np.clip((down[box] - first) / (last - first), 0, 1)
            off = np.abs(t[box] - at - sway[box] * (0.3 + along)) / (wide * (0.45 + 0.75 * along))
            runs = there[box] * step(down[box], first, first + 14) * step(-down[box], -last, -last + 26) * rng.uniform(0.45, 1.0)
            # WATER WASHES the middle of its way and leaves the dirt at both sides of it.
            dark[box] = np.maximum(dark[box], runs * np.exp(-(((off - 1.0) / 0.42) ** 2)))
            pale[box] = np.maximum(pale[box], runs * np.exp(-((off / 0.70) ** 2)) * (wide > 0.6))
    sheet.colour = sheet.colour * (1 + 0.24 * pale)[..., None]
    sheet.colour = mix(sheet.colour, (0.026, 0.021, 0.016), 0.74 * dark)
    # THE HEM hangs in the wet: its upper edge is uneven, drawn up a little where a streak comes down.
    fine = sheet.n(1.6, 82, 3)
    wet = step(WET + 4.5 * sheet.n(13, 83, 3) + 4.0 * dark + 0.8 * fine - up, -4.0, 4.0)
    sheet.colour = sheet.colour * (1 - 0.66 * wet)[..., None]
    # DIRT from the road: thick below, single splashes further up, thrown backwards.
    thrown = np.zeros_like(s)
    for first, high in THROWN:
        back = t - first - 0.45 * up
        thrown = np.maximum(thrown, step(back, -12, 4) * step(-back, -62, -22) * np.clip(1.15 - up / high, 0, 1))
    drops = 0.9 * sheet.n(4.5, 84, 3, (1, 0.6)) + 0.7 * fine + 0.55 * sheet.n(0.9, 85, 2)
    mud = step(drops + 3.1 * thrown, 1.35, 1.8) * (thrown > 0)
    sheet.colour = mix(sheet.colour, mix((0.034, 0.025, 0.017), (0.082, 0.063, 0.044), step(fine + 0.6 * sheet.n(6, 86), -1, 1)), 0.88 * mud * (1 - 0.45 * wet))
    sheet.high += 0.05 * mud * (1 + 0.5 * fine)
    return wet * (1 - 0.6 * mud)


def patch(sheet, x, y, wide, tall, degrees, tones, number):
    """Another piece of cloth over a hole, cut by eye, sewn on with a thread that one sees from two metres."""
    s, t = sheet.s - x, sheet.t - y
    a = np.radians(degrees)
    p, q = np.cos(a) * s + np.sin(a) * t, -np.sin(a) * s + np.cos(a) * t
    rag = 0.5 * sheet.n(4, 30 + number, 3)
    inside = np.minimum(wide / 2 - np.abs(p) + rag + 0.05 * q, tall / 2 - np.abs(q) + rag - 0.04 * p)
    on = step(inside, 0.0, 0.18)
    other = np.sin(np.pi * p / 0.30) * np.sin(np.pi * q / 0.30)
    tone = mix(*tones, step(sheet.n(7, 40 + number) + 0.25 * other, -0.7, 0.8))
    frayed = np.clip(1 - np.abs(inside - 0.3) / 0.5, 0, 1)
    sheet.colour = mix(sheet.colour, tone * (1 + 0.20 * other[..., None]) * (1 - 0.3 * frayed[..., None]), on)
    sheet.high = sheet.high * (1 - 0.7 * on) + on * (0.22 + 0.02 * other + 0.10 * np.exp(-(((inside - 1.8) / 1.4) ** 2)) * sheet.n(3.0, 50, 2))
    sheet.colour *= (1 - 0.55 * np.exp(-((inside + 0.35) ** 2) / 0.25))[..., None]
    corners = [np.array((x, y)) + (np.cos(a) * u - np.sin(a) * v, np.sin(a) * u + np.cos(a) * v) for u, v in ((-wide / 2, -tall / 2), (wide / 2, -tall / 2), (wide / 2, tall / 2), (-wide / 2, tall / 2))]
    for k in range(4):
        sheet.stitches(corners[k], corners[(k + 1) % 4], 2.1, thick=0.20, across=1.05, colour=(0.20, 0.175, 0.135), seed=90 + 10 * number + k)


def eyelet(sheet, x, y):
    far = np.hypot(sheet.s - x, (sheet.t - y) * 0.9)
    near = far < 3
    turn_ = np.arctan2(sheet.t - y, sheet.s - x)
    ring = np.exp(-(((far - 1.25) / 0.38) ** 2)) * near
    sheet.high += 0.16 * ring * (0.75 + 0.25 * np.sin(turn_ * 14)) - 0.35 * np.exp(-((far / 0.75) ** 4)) * near
    sheet.colour = mix(sheet.colour, (0.13, 0.11, 0.083), 0.85 * ring * (0.65 + 0.35 * np.sin(turn_ * 14)))
    sheet.colour = mix(sheet.colour, (0.004, 0.003, 0.003), np.exp(-((far / 0.85) ** 4)) * near)


def fold_dirt(sheet, deep, lies, thread, dirt=0.70):
    """Dirt settles in the folds, their backs are rubbed paler; the threads show in the colour too."""
    sheet.colour = mix(sheet.colour, (0.016, 0.012, 0.009), dirt * step(deep, 0.05, 1.1 if dirt > 0.5 else 2.2))
    sheet.colour = sheet.colour * (1 + 0.32 * step(-deep, 0.05, 0.9) * min(1, dirt / 0.5))[..., None]
    sheet.colour = sheet.colour * (1 - thread + 2 * thread * lies)[..., None]


def draw_sack(sheet, deep, number):
    """Sacking: coarse, unbleached, a seam down one side and along its bottom, brown where it stood in water, a mark of War burnt into one."""
    s, t = sheet.s, sheet.t
    lies = sheet.weave(0.44, 0.050, 0.6)
    tone = ((0.086, 0.070, 0.046), (0.190, 0.160, 0.114))
    sheet.colour = mix(*tone, step(sheet.n(5, 10, 4) + 0.5 * sheet.n(16, 11), -0.8, 0.9))
    wet = step(sheet.n(15, 12, 4) + 0.5 - t / 30, -0.1, 0.5)
    sheet.colour = mix(sheet.colour, (0.040, 0.028, 0.017), 0.55 * wet)
    sheet.colour = mix(sheet.colour, (0.030, 0.023, 0.016), 0.32 * step(sheet.n(8, 13, 4), 0.1, 0.8))
    at = 27.0 + 9 * number
    sheet.high += 0.22 * np.exp(-(((s - at) / 0.5) ** 2)) - 0.10 * np.exp(-(((s - at - 0.9) / 0.3) ** 2))
    sheet.stitches((at, 0), (at, TALL), 1.7, thick=0.17, across=0.75, colour=(0.21, 0.18, 0.13), seed=5)
    sheet.stitches((0, 1.3), (ROUND, 1.3), 1.5, thick=0.17, across=0.8, colour=(0.21, 0.18, 0.13), seed=6)
    if number == 0:
        # TWO CROSSED STROKES in a square: painted on with a stencil, half of it worn off.
        p, q = s - 78, t - 27
        mark = np.maximum(step(-np.abs(np.abs(p + q) - 0) + 1.5, 0, 0.4) * (np.abs(p) < 7), step(-np.abs(p - q) + 1.5, 0, 0.4) * (np.abs(p) < 7))
        frame = step(-np.abs(np.maximum(np.abs(p), np.abs(q)) - 9.5) + 0.9, 0, 0.3)
        sheet.colour = mix(sheet.colour, (0.012, 0.012, 0.014), 0.8 * np.maximum(mark, frame) * step(sheet.n(2.2, 14, 3) + 0.35 * lies, -0.35, 0.25))
    fold_dirt(sheet, deep, lies, 0.24)
    sheet.rough = 0.95 + 0.04 * lies


def drawn(name, made):
    """One cloth's piece of the three pictures."""
    from wagon_surfaces import finished

    lies, p, cells = made
    low, size, cm = PLACES[name]
    x0, x1, y0, y1 = (round(k * SIZE) for k in (low[0], low[0] + size[0], low[1], low[1] + size[1]))
    wide, high = x1 - x0, y1 - y0
    closed = name != "canvas"
    way, deep = folds(lies, p, closed, cells)
    way, deep = onto(lies, (way, deep), wide, high, cm, closed)
    sheet = Sheet(wide, high, cm, 300 + 1000 * list(PLACES).index(name))
    if closed:
        draw_sack(sheet, deep[..., 0], int(name[-1]))
    else:
        draw_canvas(sheet, deep[..., 0], None)
    colour, normal, orm = finished(sheet.colour * 0.80, sheet.high, sheet.rough, 0 * sheet.high, cm[0] / wide, closed)
    # THE FOLDS and the threads together: the slopes of both are added.
    fine = (normal - 0.5) * (2, -2, 2)
    up = np.maximum(way[..., 2:], 0.25)
    both = np.concatenate((way[..., :2] / up + fine[..., :2] / fine[..., 2:], np.ones_like(up)), -1)
    both = unit(both)
    orm[..., 0] = np.minimum(orm[..., 0], 1 - 0.55 * step(deep[..., 0], 0.1, 1.6))
    return (slice(y0, y1), slice(x0, x1)), (colour, both * (0.5, -0.5, 0.5) + 0.5, orm)


def pictures():
    out = {name: np.zeros((SIZE, SIZE, 3), np.float32) for name in ("colour", "normal", "orm")}
    lies, p, _ = canvas()
    made = {"canvas": (lies, p, gone((ROWS - 1) // EVERY + 1, (COLUMNS - 1) // EVERY + 1, EVERY)), **{f"sack{k}": (*sack(k), None) for k in range(3)}}
    for name, one in made.items():
        box, parts = drawn(name, one)
        for kind, part in zip(out, parts, strict=True):
            out[kind][box] = part
    return out


def light(name):
    """The light model of a cloth: where its corners lie on it and in the world, and which cells are not there."""
    if name == "canvas":
        lies, p, _ = canvas()
        return lies[::EVERY, ::EVERY], p[::EVERY, ::EVERY], gone((ROWS - 1) // EVERY + 1, (COLUMNS - 1) // EVERY + 1, EVERY)
    lies, p = sack(int(name[-1]))
    lies, p = lies[::SACK_EVERY, ::SACK_EVERY], p[::SACK_EVERY, ::SACK_EVERY]
    return lies, p, np.zeros((len(p) - 1, p.shape[1]), bool)


__all__ = ["BACK", "CRATE", "FLOOR", "FOOT", "FOOT_UP", "FRONT", "HALF", "HOOPS", "ROUND", "cord_holes", "fallen", "hoop_line", "light", "outward", "rag", "rope_ways", "smooth_looks", "spot"]

if __name__ == "__main__":
    from wagon_surfaces import write

    write(pathlib.Path(sys.argv[1]), "wagon_cloth", pictures())
