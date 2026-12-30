"""The Void's dark seal: a great eye that came up through the floor, on which the player stands while its two lids shut.

    python dark_seal.py <folder>        writes its pictures: void_seal_colour/normal/orm.png (2048) and void_eye_colour/normal/orm.png (1024)

NEARLY EVERYTHING LIES FLAT and is seen from above, so it is made as heights over the floor on a grid of 2 mm. The picture of the normals comes straight
from those heights, and the light model's corners take their height from them too. The slabs of the floor that the eye broke and pushed aside are bodies of
their own (`slabs`), and only their upper sides wear that picture.

EACH LID SLIDES ROW BY ROW, along x and by as much as the eye is wide there: `slide(y, shut)`. So its edge is an almond in every state, never a
straight line. A lid's corner colour holds the eye's width at its row in red (`half_open(y) / OPEN`); the game moves each corner by it. What of a lid
lies further than `TUCKED` cm behind the opening's edge is under the skin and is not drawn.
"""

from __future__ import annotations

import functools
import pathlib
import sys

import numpy as np
from flat_shapes import clipped, within
from war_parts import Pile, turn, unit

AHEAD, LEFT, UP = np.eye(3)
#: The picture covers this much from its middle to each side, in cm, and has so many points along each side.
REACH, SIZE = 232.0, 2048
CM = 2 * REACH / SIZE
#: The eye's opening is an almond with its corners at y = +-CORNER, half as wide as OPEN at its middle. The skin round it ends at INNER in black slime; from
#: SLABS on lie the broken slabs of the floor, whose outer edges reach anywhere between the two numbers of OUTER.
OUTER, SLABS, INNER, CORNER, OPEN = (192.0, 227.0), 181.0, 164.0, 160.0, 130.0
#: A lid is drawn no further than this behind the edge of the opening, and an open lid is drawn back so much further than the eye is wide.
TUCKED, BACK = 16.0, 4.0
#: Where the three teeth stand that count the waves (degrees), and how long they are. They fall over counterclockwise into the slime.
WAVES, WAVE_LONG, WAVE_AT, WAVE_HIGH = (87.0, 177.0, 268.0), 57.0, 172.0, 3.9
#: The twelve teeth that grow out of the slime over the skin: at which angle, how far they reach toward the eye's edge (1 = to it), how wide, how much they lean.
TEETH = ((120, 0.95, 9.5, 9), (142, 0.74, 8.0, -7), (162, 0.90, 10.5, 5), (209, 0.98, 9.0, -9), (231, 0.70, 8.5, 8), (254, 0.93, 7.5, 4),
         (300, 0.86, 8.0, -6), (321, 1.00, 9.5, 7), (343, 0.72, 10.5, -5), (7, 0.94, 9.0, 6), (33, 0.78, 8.0, -9), (61, 0.97, 9.0, 5))
#: The picture's free corners: the bone that the three teeth wear, the light, and the broken sides of the slabs.
BONE_PATCH, LIGHT_PATCH, SIDE_PATCH = (170.0, 170.0), (-222.0, 222.0), (172.0, -172.0)


def step(x, low, high):
    t = np.clip((x - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, share):
    share = np.asarray(share)[..., None]
    return np.asarray(a) * (1 - share) + np.asarray(b) * share


def half_open(y):
    """Half the width of the eye's opening at this place between its corners."""
    return OPEN * np.clip(1 - (np.asarray(y, float) / CORNER) ** 2, 0, 1) ** 1.12


def slide(y, shut):
    """How far a lid is drawn back at this place between the eye's corners: nothing when shut, everything when open."""
    return (half_open(y) + BACK) * (1 - shut)


class Grid:
    """The points of the picture, and clouds of chance on them."""

    def __init__(self, size=SIZE, reach=REACH, seed=0):
        self.size, self.cm, self.seed = size, 2 * reach / size, seed
        line = (np.arange(size) + 0.5) * self.cm - reach
        self.x, self.y = np.meshgrid(line.astype(np.float32), line.astype(np.float32))
        f = np.fft.fftfreq(size, self.cm)
        self.far = np.hypot(f[: size // 2 + 1][None], f[:, None]) if size % 2 else np.hypot(np.fft.rfftfreq(size, self.cm)[None], f[:, None])

    def soft(self, values, size):
        """The same with everything smaller than about `size` cm smoothed away."""
        return np.fft.irfft2(np.fft.rfft2(values) * np.exp(-2 * (np.pi * self.far * size / 2.5) ** 2), values.shape).astype(np.float32)

    def cloud(self, size, seed):
        """Soft chance with bumps about `size` cm wide; about two thirds of it lie between -1 and 1."""
        made = self.soft(np.random.default_rng(1000 * self.seed + seed).normal(size=self.x.shape), size)
        return (made - made.mean()) / made.std()

    def rough(self, size, seed, layers=4):
        return sum(self.cloud(size / 2**k, seed + 57 * k) * 0.55**k for k in range(layers)) / 1.4

    def cracks(self, size, seed, wide):
        """Thin crooked lines: where a cloud passes through zero. 1 in the middle of a line."""
        cloud = self.cloud(size, seed) + 0.16 * self.cloud(size / 5, seed + 1) + 0.05 * self.cloud(size / 16, seed + 2)
        up, along = np.gradient(cloud, self.cm)
        return np.exp(-((cloud / (np.hypot(up, along) + 0.004) / wide) ** 2))


# where things lie --------------------------------------------------------------------------------------------------------------


@functools.cache
def seam(points=7):
    """The line where both lids meet when the eye is shut: it goes to and fro between their teeth. Rows of (x, y), from the lower corner to the upper one,
    and for each row the number of the tip before it (as a share between two tips).

    Each tip is pulled a little aside, the right lid's upward and the left lid's downward, so that a tooth hooks behind its neighbour."""
    rng = np.random.default_rng(23)
    y, side, tips = -CORNER + 5.0, 1, [(0.0, -CORNER)]
    while y < CORNER - 5:
        wide = half_open(y) / OPEN
        far = (2.0 + 9.5 * wide**0.7) * rng.uniform(0.78, 1.18)
        tips.append((side * far, y + side * -1.2 * wide * rng.uniform(0.5, 1.3)))
        y += (3.6 + 7.6 * wide**0.7) * rng.uniform(0.8, 1.2)
        side = -side
    tips.append((0.0, CORNER))
    tips = np.array(tips)
    line, number = [], []
    for k, (a, b) in enumerate(zip(tips[:-1], tips[1:], strict=True)):
        along = b - a
        aside = np.array((-along[1], along[0])) * rng.uniform(-0.13, 0.13)
        for s in np.arange(points) / points:
            line.append(a + along * s + aside * 4 * s * (1 - s))
            number.append(k + s)
    return np.array([*line, tips[-1]]), np.array([*number, len(tips) - 1.0]), tips


def seam_field(grid):
    """How far each point near the seam is from it, and whether it lies on the right lid's side. Far from the seam the distance is simply |x|."""
    line, *_ = seam()
    far = np.abs(grid.x).copy()
    band = np.abs(grid.x[0]) < 24
    x, y, near = grid.x[:, band], grid.y[:, band], np.full((grid.size, band.sum()), 99.0, np.float32)
    right = np.zeros(x.shape, int)
    rows = grid.y[:, 0]
    for a, b in zip(line[:-1], line[1:], strict=True):
        ab = b - a
        those = slice(*np.searchsorted(rows, (min(a[1], b[1]) - 14, max(a[1], b[1]) + 14)))
        px, py = x[those] - a[0], y[those] - a[1]
        t = np.clip((px * ab[0] + py * ab[1]) / (ab @ ab), 0, 1)
        near[those] = np.minimum(near[those], np.hypot(px - t * ab[0], py - t * ab[1]))
        crossed = (y >= min(a[1], b[1])) & (y < max(a[1], b[1]))
        right += crossed & (x > a[0] + (y - a[1]) * ab[0] / (ab[1] if ab[1] else 1e-9))
    far[:, band] = np.minimum(near, 24)
    side = grid.x > 0
    side[:, band] = right % 2 == 1
    outside = np.abs(grid.y) > CORNER
    side[outside] = (grid.x > 0)[outside]
    return far, side


def tooth_way(number, many=24):
    """The middle line of one of the twelve teeth from its root on the ring to its tip, and half its width along the way."""
    degrees, reach, wide, lean = TEETH[number]
    t = np.linspace(0, 1, many)
    out = np.radians(degrees)
    root = np.array((np.cos(out), np.sin(out))) * 173.0
    y = np.linspace(-CORNER, CORNER, 700)
    edge = np.column_stack((np.sign(root[0]) * half_open(y), y))
    end = edge[np.argmin(np.abs(np.arctan2(edge[:, 1], edge[:, 0]) - np.arctan2(root[1], root[0])))]
    tip = root + (end - root) * (reach - 3.5 / max(np.linalg.norm(end - root), 8))
    along = tip - root
    aside = np.array((-along[1], along[0])) * np.tan(np.radians(lean))
    way = root + along * t[:, None] + aside * (t * (1 - t) * 1.6)[:, None]
    return way, wide / 2 * (1 - t**1.7) ** 0.72 * (0.86 + 0.14 * np.sin(np.pi * np.clip(t * 2.2, 0, 1))) + 0.15


def tooth_field(grid, number):
    """For the points near a tooth: how far aside they lie (1 = its edge), how far along (0 root, 1 tip); and which points those are."""
    way, wide = tooth_way(number, 40)
    low, high = way.min(0) - 9, way.max(0) + 9
    line = grid.x[0]
    those = np.ix_(np.flatnonzero((line > low[1]) & (line < high[1])), np.flatnonzero((line > low[0]) & (line < high[0])))
    spots = np.stack((grid.x[those], grid.y[those]), -1)
    best, along = np.full(spots.shape[:2], 99.0), np.zeros(spots.shape[:2])
    for k, (a, b) in enumerate(zip(way[:-1], way[1:], strict=True)):
        ab = b - a
        t = np.clip((spots - a) @ ab / (ab @ ab), 0, 1)
        far = np.linalg.norm(spots - a - t[..., None] * ab, axis=-1) / (wide[k] + (wide[k + 1] - wide[k]) * t)
        closer = far < best
        best[closer], along[closer] = far[closer], ((k + t) / (len(way) - 1))[closer]
    return best, along, those


# the heights -------------------------------------------------------------------------------------------------------------------


STONE, SKIN, BONE, SLIME = 0, 1, 2, 3


@functools.cache
def slabs():
    """The floor's slabs round the eye, seen from above: for each its outline (counterclockwise, no corner turns inward), how high its inner edge was
    lifted, how far it leans to one side, how far it was pushed out, and how many degrees it was turned.

    NO TWO ALIKE: from 20 to 60 cm long, some split across, each at its own height."""
    rng, made = np.random.default_rng(41), []
    joints = np.cumsum(rng.uniform(0.5, 1.6, 23))
    joints = np.degrees(joints / joints[-1] * 2 * np.pi) + 11
    ends = np.concatenate((joints[-1:] - 360, joints))
    reach = rng.uniform(*OUTER, 24)
    reach[-1] = reach[0]
    # THE JOINTS LEAN: a slab is not a slice of a cake.
    lean = rng.uniform(-4.5, 4.5, 24)
    lean[-1] = lean[0]
    place = lambda degrees, r: r * np.array((np.cos(np.radians(degrees)), np.sin(np.radians(degrees))))  # noqa: E731
    for k, (a, b) in enumerate(zip(ends[:-1], ends[1:], strict=True)):
        near, far = SLABS + rng.uniform(-1.5, 4.0, 2), np.clip(reach[k : k + 2] + rng.uniform(-11, 11, 2), *OUTER)
        outline = [place(a, near[0]), place(a + lean[k], far[0]), place(b + lean[k + 1], far[1]), place(b, near[1])]
        if b - a > 18:
            # One more corner outside, so that a long slab does not end in one straight line.
            s = rng.uniform(0.35, 0.65)
            outline.insert(2, place(a + lean[k] + (b + lean[k + 1] - a - lean[k]) * s, min(max(far) + rng.uniform(1, 6), 228)))
        some = [outline]
        if b - a > 17:
            s = rng.uniform(0.35, 0.65)
            cut = np.stack((place(a + (b - a) * s, 100), place(a + (b - a) * np.clip(s + rng.uniform(-0.25, 0.25), 0.2, 0.8), 260)))
            some = [clipped(outline, cut, side) for side in (1, -1)]
        for one in some:
            one = np.array(one)
            middle = one.mean(0)
            one = middle + (one - middle) * (1 - rng.uniform(1.2, 3.4) / np.linalg.norm(one - middle, axis=1).mean())
            made.append((one, rng.choice((1.0, 4.0, 8.5)) + rng.uniform(0, 2.5), rng.uniform(-4, 4), rng.choice((0.0, 0.0, 5.0)) + rng.uniform(0, 2.5), rng.uniform(-6, 6)))
    return made


def fixed(grid):
    """The skin round the eye, the slime it lies in, the slabs' upper sides and the twelve teeth: heights in cm, what each point is made of, how dark it is
    of its own, and how wet."""
    x, y = grid.x, grid.y
    r, angle = np.hypot(x, y), np.arctan2(y, x)
    # THE SLIME: black, lumpy, drawn up a little wherever something stands in it.
    high = 1.9 + 0.24 * grid.cloud(15, 1) + 0.06 * grid.cloud(5, 2)
    kind, shade, wet = np.full(r.shape, SLIME), np.ones_like(r), np.ones_like(r)
    chips, coarse, fine, mid = np.maximum(grid.rough(7, 8), 0), grid.cloud(17, 5), grid.rough(0.8, 7), grid.rough(3.2, 6)
    split = grid.cracks(46, 9, 0.34) * step(grid.cloud(40, 10), -0.3, 0.3)
    rng = np.random.default_rng(5)
    spots = np.stack((x, y), -1)
    for outline, *_ in slabs():
        low, top = outline.min(0) - 4, outline.max(0) + 4
        those = np.ix_((y[:, 0] > low[1]) & (y[:, 0] < top[1]), (x[0] > low[0]) & (x[0] < top[0]))
        inside = within(outline, spots[those]) + 0.35 * mid[those]
        flat = 5.0 + rng.uniform(-0.2, 0.2) + 0.20 * coarse[those] + 0.11 * mid[those] + 0.04 * fine[those]
        flat -= 0.8 * step(-inside, -1.6 - 2.2 * chips[those], 0) + 1.5 * split[those]
        here = inside > 0
        high[those] = np.where(here, flat, high[those])
        kind[those] = np.where(here, STONE, kind[those])
        wet[those] = np.where(here, 0.0, wet[those])
        shade[those] = np.where(here, rng.uniform(0.72, 1.18), shade[those])
    # IT RAN OVER THEM too, in tongues from the inner edge, and dried to a dark skin further out.
    tongue = step(1.25 * grid.cloud(17, 71) + 0.45 * grid.cloud(5, 72) - (r - SLABS) / 11, -0.95, -0.55)
    over = (kind == STONE) & (tongue > 0.5)
    high = np.where(kind == STONE, high * (1 - tongue) + (5.55 + 0.10 * grid.cloud(9, 74)) * tongue, high)
    kind, wet = np.where(over, SLIME, kind), np.where(kind == STONE, tongue, wet)
    # THE SKIN between the eye's opening and the slime: a thick lip, then THREE DEEP FOLDS, none of which goes round without a break.
    edge = half_open(y)
    slope = np.abs(np.gradient(edge, grid.cm, axis=0))
    d = np.where(np.abs(y) < CORNER, (np.abs(x) - edge) / np.sqrt(1 + slope**2), np.hypot(x, np.abs(y) - CORNER))
    width = np.maximum(d + np.maximum(INNER - r, 0), 4)
    wander = d + 2.6 * grid.cloud(38, 11) + 0.8 * grid.cloud(11, 12)
    skin = 4.7 + 0.45 * grid.cloud(26, 13) + 0.12 * grid.cloud(6, 14)
    deepest = np.zeros_like(r)
    # Where a fold lies: so far from the opening, and by this share of what the skin is wider than 35 cm.
    for k, (at, more, deep, thin, needs) in enumerate(((17.0, 0.10, 2.6, 1.5, 24), (28.0, 0.42, 3.2, 2.1, 38), (31.0, 0.86, 2.3, 1.7, 55))):
        off = wander - at - more * np.maximum(width - 35, 0)
        here = (0.12 + 0.88 * step(grid.cloud(52, 15 + k), -0.75, 0.25)) * step(width, needs - 12, needs + 4)
        thick = thin * (1 + 0.35 * grid.cloud(24, 25 + k))
        cut = np.exp(-(np.abs(off / np.maximum(thick, 0.6)) ** 1.6))
        skin += here * (1.3 * np.exp(-(((np.abs(off) - 6.5) / 4.6) ** 2)) - deep * cut)
        deepest = np.maximum(deepest, here * np.exp(-((off / (1.5 * thin)) ** 2)))
    # A FEW LINES RUN OUT from both corners of the eye, like those beside an old eye, each of its own length.
    from_corner = np.hypot(x, np.abs(y) - CORNER + 6)
    fan = np.arctan2(np.abs(x), np.abs(y) - CORNER + 6 + 1e-3)
    skin -= 0.7 * np.maximum(np.sin(fan * 8 + 1.3 * grid.cloud(16, 16)), 0) ** 8 * np.exp(-((from_corner - 10) / (17 + 8 * grid.cloud(22, 19))) ** 2)
    skin += grain(grid, 17)
    skin *= np.sqrt(np.clip(1 - np.clip(1 - d / 2.6, 0, 1) ** 2 * 0.80, 0, 1))
    skin -= 1.0 * split * step(d, 3, 7)
    # IT ENDS UNEVENLY and rounds down into the slime.
    end = INNER + 2.8 * grid.cloud(21, 18) + 0.9 * grid.cloud(6, 29) - r
    skin *= np.sqrt(np.clip(1 - np.clip(1 - end / 6.0, 0, 1) ** 2 * 0.72, 0, 1))
    lies = end > 0
    high, kind = np.where(lies, np.maximum(skin, 0.5), high), np.where(lies, SKIN, kind)
    shade, wet = np.where(lies, 1.0 - 0.45 * deepest, shade), np.where(lies, np.maximum(deepest, 0.7 * step(-end, -5.0, -0.5)), wet)
    # THE THREE TEETH that count the waves stand in swollen holes.
    for one in WAVES:
        aside = ((np.degrees(angle) - one + 180) % 360 - 180) * np.pi / 180 * WAVE_AT
        hole = np.hypot(r - WAVE_AT, aside)
        high += 1.0 * np.exp(-(((hole - 9.2 - 0.5 * grid.cloud(6, 21)) / 1.6) ** 2)) - 1.0 * step(-hole, -8.3, -6.8)
    # THE TWELVE TEETH, each held at its root by a swollen collar of the skin it grew out of.
    chance = grid.cloud(6, 22), grid.cloud(1.3, 23), grid.cracks(9, 24, 0.12), grid.cloud(3, 25)
    for k in range(len(TEETH)):
        aside, along, those = tooth_field(grid, k)
        under = high[those]
        body = np.sqrt(np.clip(1 - np.minimum(aside, 1) ** 2, 0, 1))
        lift = (2.9 - 1.0 * along) * body ** 0.8
        bone = 4.4 - 0.2 * along + lift
        bone += 0.05 * chance[0][those] + 0.05 * np.sin(aside * 9 + 2 * chance[3][those]) * (1 - along) - 0.35 * chance[2][those] * step(chance[0][those], -0.2, 0.8)
        collar = np.exp(-(((aside - 1.18) / 0.26) ** 2)) * step(-along, -0.34, -0.10) + step(-along, -0.10 - 0.02 * chance[0][those], -0.02) * step(-aside, -1.25, -0.9)
        inside = (aside < 1) & (along > 0.045 + 0.018 * chance[0][those])
        # A NARROW GAP and its shadow part tooth and skin.
        under = under + 1.0 * collar - 0.9 * np.exp(-(((aside - 1.03) / 0.10) ** 2)) * step(along, 0.10, 0.3)
        high[those] = np.where(inside, np.maximum(bone, under), under)
        kind[those] = np.where(inside, BONE, kind[those])
        shade[those] = np.where(inside, 0.52 + 0.55 * step(along, 0.0, 0.42) + 0.10 * chance[1][those], shade[those])
        wet[those] = np.where(inside, 0.8 * step(-along, -0.30, -0.05), wet[those])
    return np.maximum(high, 0).astype(np.float32), kind, shade, wet


def grain(grid, seed):
    """Skin that turned to stone: pores, and a net of fine lines between small swellings."""
    net = np.minimum(np.abs(grid.cloud(2.2, seed)), np.abs(grid.cloud(2.6, seed + 40)))
    return 0.10 * step(net, 0.0, 0.45) + 0.035 * grid.cloud(0.8, seed + 80)


def lids(grid):
    """Both lids as they lie when the eye is shut."""
    x, y = grid.x, grid.y
    far, right = seam_field(grid)
    edge = np.maximum(half_open(y), 1.0)
    _, _, tips = seam()
    longest = 2.0 + 9.5 * (half_open(y) / OPEN) ** 0.7
    out = np.where(right, x, -x)
    # THE GUM: a swollen edge that each tooth comes out of, further back between two teeth.
    own = np.where(right, 1, -1)
    between = np.zeros_like(x)
    for side in (1, -1):
        those = tips[np.sign(tips[:, 0]) == -side]
        near = np.min([np.abs(y[:, 0] - one) for one in those[:, 1]], 0)
        between[own == side] = np.broadcast_to(near[:, None], x.shape)[own == side]
    gum = out - longest * 0.92 - 1.4 + 1.7 * step(-between, -6, 0) + 0.3 * grid.cloud(5, 31)
    skin = 3.35 + 0.18 * grid.cloud(22, 32) + 0.55 * np.exp(-(((gum - 2.2) / 2.2) ** 2))
    # THREE FOLDS that bend with the eye and fade out here and there. The further back, the wider apart they lie.
    share = np.clip(out / edge, 0, 1.4)
    wander = share + (3.4 * grid.cloud(42, 33) + 0.7 * grid.cloud(11, 34)) / np.maximum(edge, 25)
    deepest = np.zeros_like(x)
    for at, deep, thin in ((0.30, 1.9, 1.3), (0.55, 2.3, 2.0), (0.83, 1.6, 1.5)):
        off = (wander - at) * edge
        here = (0.10 + 0.90 * step(grid.cloud(50, 45 + round(at * 100)), -0.8, 0.3)) * step(edge, 16, 44)
        thick = np.maximum(thin * (1 + 0.35 * grid.cloud(24, 145 + round(at * 100))), 0.6)
        skin += here * (0.95 * np.exp(-(((np.abs(off) - 7.0) / 5.0) ** 2)) - deep * np.exp(-(np.abs(off / thick) ** 1.6)))
        deepest = np.maximum(deepest, here * np.exp(-((off / (1.5 * thin)) ** 2)))
    skin += grain(grid, 37)
    skin -= 1.3 * grid.cracks(70, 38, 0.32) * step(grid.cloud(38, 39), 0.0, 0.5) * step(gum, 2, 6)
    skin *= np.sqrt(np.clip(1 - 0.6 * np.clip(1 - gum / 1.6, 0, 1) ** 2, 0, 1))
    # THE TEETH of the lids: round over their backs, a ridge along each, a dark line where they leave the gum.
    ridge = np.clip(far / np.maximum(0.42 * longest, 1.2), 0, 1)
    bone = 1.3 + 2.35 * np.sqrt(np.clip(1 - (1 - ridge) ** 2, 0, 1)) + 0.04 * grid.cloud(3, 41) - 0.25 * grid.cracks(9, 42, 0.12) * step(grid.cloud(5, 43), -0.2, 0.8)
    bone -= 0.45 * step(gum, -1.6, 0.2)
    teeth = gum < 0
    high = np.where(teeth, bone, np.maximum(skin, 0.6))
    shade = np.where(teeth, 1.04 - 0.50 * step(gum, -4.5, 0.0) + 0.10 * grid.cloud(1.4, 44), 1.0)
    shade = shade * (1 - 0.45 * deepest)
    high = np.where((far < 0.35) & (np.abs(x) < 23), 0.4, high)
    # WHAT LIES ON THE LIDS OF THE LIGHT below the shut teeth: soft, uneven, most of it in the middle of the eye, and hardly any on the teeth's own backs.
    middle = np.clip(edge / OPEN, 0, 1) ** 1.6 * np.clip(0.72 + 0.30 * grid.cloud(19, 73) + 0.10 * grid.cloud(5, 74), 0.12, 1.2)
    lit = middle * np.where(teeth, 0.34 * np.exp(-far / 1.3), 0.30 * np.exp(-np.maximum(gum, 0) / 6.0) + 0.10 * np.exp(-np.maximum(gum, 0) / 22))
    return high.astype(np.float32), np.where(teeth, BONE, SKIN), shade, np.maximum(deepest, 0.6 * step(-np.abs(gum), -2.2, -0.3)), np.clip(lit, 0, 1), right


# the pictures ------------------------------------------------------------------------------------------------------------------


def shown(grid, high, kind, shade, wet=0.0, lit=0.0):
    """Colour, normal (Unreal's way round), and open, rough, light, for one layer of heights."""
    up, along = np.gradient(high, grid.cm)
    normal = np.stack((-along, -up, np.ones_like(high)), -1)
    normal /= np.linalg.norm(normal, axis=-1, keepdims=True)
    dip = sum((grid.soft(high, size) - high) * k for size, k in ((2.0, 0.55), (6.0, 0.35), (16.0, 0.18)))
    opened = 1 - np.clip(dip / 1.1, 0, 0.82)
    # RUBBED where it stands out: feet have gone over it.
    rubbed = step(-dip, 0.05, 0.42)
    tone, fine = grid.rough(30, 51, 3), 0.6 * grid.rough(2.4, 52)
    # THE FLOOR'S OWN STONE, grey as any floor, sooty where the slime dried on it.
    stone = mix((0.034, 0.033, 0.034), (0.088, 0.085, 0.083), step(tone + 0.6 * fine, -1.4, 1.4))
    stone = mix(stone, (0.150, 0.146, 0.140), 0.55 * rubbed * step(fine + tone, -1.6, 1.4))
    slime = mix((0.0032, 0.0030, 0.0040), (0.0100, 0.0088, 0.0115), step(tone + 0.4 * fine, -1.0, 1.6))
    skin = mix((0.030, 0.026, 0.028), (0.080, 0.070, 0.070), step(0.8 * tone + 0.6 * fine, -1.3, 1.4))
    skin = mix(skin, (0.150, 0.136, 0.126), 0.55 * rubbed * step(fine + tone, -1.6, 1.4))
    bone = mix((0.120, 0.090, 0.056), (0.300, 0.250, 0.178), step(0.5 * tone + 0.6 * fine + 0.9, -0.6, 1.8))
    bone = mix(bone, (0.050, 0.034, 0.022), 0.6 * step(grid.rough(10, 53, 3), 0.4, 1.9))
    colour = np.select([(kind == k)[..., None] for k in (STONE, SKIN, BONE)], (stone, skin, bone), slime)
    colour = colour * np.clip(shade, 0.2, 1.3)[..., None] * (0.35 + 0.65 * opened[..., None]) * (1 - 0.45 * np.asarray(wet)[..., None] * (kind != SLIME)[..., None])
    rough = np.select((kind == STONE, kind == SKIN, kind == BONE), (0.78 - 0.14 * rubbed, 0.66 - 0.14 * rubbed, 0.52 - 0.08 * rubbed), 0.57 + 0.13 * step(tone, -0.4, 1.0)) + 0.04 * fine
    rough = rough + (0.17 - rough) * np.asarray(wet) * (0.75 + 0.2 * step(fine, -0.6, 0.6)) * (kind != SLIME)
    return colour, normal, np.stack((opened, np.clip(rough, 0.05, 1), lit + 0 * rough), -1)


def pictures(size=SIZE):
    """The seal's three pictures, each `size` by `size` by 3 between 0 and 1, the first row at the bottom."""
    grid = Grid(size, seed=7)
    base, top = shown(grid, *fixed(grid)), lids(grid)
    lid = shown(grid, *top[:-1])
    inside = (np.abs(grid.y) < CORNER) & (np.abs(grid.x) < half_open(grid.y))
    colour, normal, orm = (np.where(inside[..., None], b, a) for a, b in zip(base, lid, strict=True))
    # THE FREE CORNERS: bone for the three teeth that fall over, its length along x, and the light.
    u, v = grid.x - BONE_PATCH[0], grid.y - BONE_PATCH[1]
    those = (u > 0) & (v > 0)
    along = np.clip((u - 2) / 55, 0, 1)
    high = 0.10 * grid.cloud(4, 61) + 0.10 * np.sin(v * 1.1 + 1.2 * grid.cloud(9, 62)) - 0.5 * grid.cracks(11, 63, 0.15) * step(grid.cloud(9, 64), -0.4, 0.4)
    patch = shown(grid, high.astype(np.float32), np.full(high.shape, BONE), 0.42 + 0.72 * step(along, 0.02, 0.45) + 0.08 * grid.cloud(1.3, 65))
    colour, normal, orm = (np.where(those[..., None], b, a) for a, b in zip((colour, normal, orm), patch, strict=True))
    # THE BROKEN SIDES of the slabs: rough stone without a smooth place, wet below.
    those = (grid.x > SIDE_PATCH[0]) & (grid.y < SIDE_PATCH[1])
    deep = np.clip((SIDE_PATCH[1] - grid.y) / 12.0, 0, 1)
    high = (0.55 * grid.rough(4.5, 81) + 0.12 * grid.rough(1.0, 82)).astype(np.float32)
    patch = shown(grid, high, np.full(high.shape, STONE), 1.05 - 0.55 * deep, step(deep + 0.12 * grid.cloud(5, 83), 0.45, 0.8))
    colour, normal, orm = (np.where(those[..., None], b, a) for a, b in zip((colour, normal, orm), patch, strict=True))
    lit = (grid.x < LIGHT_PATCH[0] + 9) & (grid.y > LIGHT_PATCH[1] - 9)
    colour[lit], normal[lit], orm[lit] = (0.55, 0.57, 0.60), (0, 0, 1), (1, 0.8, 1)
    return {"colour": stored(colour), "normal": normal * (0.5, -0.5, 0.5) + 0.5, "orm": orm}


#: The eye's own picture covers this much from the iris's middle to each side.
EYE_REACH = 80.0
#: How many times larger than drawn it lies on the eye: the iris is 1.30 m across. The picture is NOT repeated: beyond its edge the eye is black (in Unreal: Clamp).
LARGER = 1.62


def eye_pictures(size=1024):
    """The iris with its hole and a hand's breadth of the wet black round it. The material moves THIS picture over the eye, so that it looks at somebody."""
    grid = Grid(size, EYE_REACH, seed=8)
    r, angle = np.hypot(grid.x, grid.y), np.arctan2(grid.y, grid.x)
    # THE HOLE is no clean circle: it is torn at its rim and higher than wide.
    hole = 20.0 + 1.2 * np.sin(3 * angle + 0.7) + 0.9 * np.sin(5 * angle + 2) + 0.8 * grid.cloud(6, 1)
    r_hole = np.hypot(grid.x * 0.80, grid.y * 1.75)
    share = np.clip((r_hole - hole) / 30, 0, 1)
    fibres = np.sin(angle * 74 + 1.7 * grid.cloud(9, 2) + 0.05 * r) * 0.5 + np.sin(angle * 31 + 2.2 * grid.cloud(14, 3)) * 0.6 + 0.5 * grid.rough(3, 4)
    ring = np.exp(-(((r_hole - hole - 8 - 1.5 * np.sin(9 * angle)) / 3.2) ** 2))
    tone = mix((0.014, 0.008, 0.021), (0.083, 0.054, 0.110), step(fibres + 0.9 * ring - 0.5 * share, -1.1, 1.5))
    lies = step(r_hole - hole, 0.0, 1.6) * step(-r + 1.6 * grid.cloud(8, 5), -45.0, -35.0)
    black = np.array((0.0035, 0.0030, 0.0045))
    # ITS INNER RIM is the brightest of it, so that the hole is seen from the game's camera.
    colour = mix(black, tone * (1 + 1.1 * ring[..., None]), lies)
    # DARK VEINS come in from its rim, and one dull film lies over all of it, thicker here than there.
    veins = np.maximum(grid.cracks(30, 6, 0.55), 0.7 * grid.cracks(13, 9, 0.28)) * step(r, 24, 58) * step(-r, -79, -66) * step(grid.cloud(24, 7), -0.6, 0.4)
    colour = mix(colour, (0.0022, 0.0012, 0.0024), 0.85 * veins)
    film = step(grid.rough(20, 10, 4) + 0.35 * np.sin(angle * 2 + r / 15), 0.1, 1.5) * step(-r, -79, -58) * (0.15 + 0.85 * lies)
    colour = mix(colour, (0.030, 0.026, 0.032), 0.45 * film)
    # ONE SMALL REFLECTION, as in any wet eye: drawn, so that it is small under every lamp.
    glint = np.exp(-(np.abs(((grid.x + 14) * 0.8 + (grid.y - 15) * 0.6) / 4.6) ** 2.6) - np.abs(((grid.y - 15) * 0.8 - (grid.x + 14) * 0.6) / 2.3) ** 2.6)
    colour = mix(colour, (0.50, 0.50, 0.55), 0.9 * glint)
    high = lies * (0.12 * fibres - 0.9 * np.sin(np.pi * share) + 0.3 * ring)
    up, along = np.gradient(high, grid.cm)
    normal = np.stack((-along, -up, np.ones_like(high)), -1)
    normal /= np.linalg.norm(normal, axis=-1, keepdims=True)
    rough = 0.70 + (0.10 * film + 0.05 * grid.cloud(9, 8) - 0.10 * veins) * step(-r, -78, -66)
    return {"colour": stored(colour), "normal": normal * (0.5, -0.5, 0.5) + 0.5, "orm": np.stack((np.ones_like(r), np.clip(rough, 0.05, 1), 0 * r), -1)}


def stored(light):
    light = np.clip(light, 0, 1)
    return np.where(light <= 0.0031308, 12.92 * light, 1.055 * light ** (1 / 2.4) - 0.055)


# the light model ---------------------------------------------------------------------------------------------------------------


@functools.cache
def low_heights():
    """The heights on a coarser grid with the finest of them smoothed away: what the light model's corners take."""
    grid = Grid(1024, seed=7)
    smooth = [grid.soft(layer, 1.6) for layer in (fixed(grid)[0], lids(grid)[0])]
    return smooth


def heights_at(layer, spots):
    made = low_heights()[layer]
    at = (np.asarray(spots, float) + REACH) / (2 * REACH) * 1024 - 0.5
    k = np.clip(np.floor(at).astype(int), 0, 1022)
    f = np.clip(at - k, 0, 1)
    x, y, u, v = k[..., 0], k[..., 1], f[..., 0], f[..., 1]
    return (made[y, x] * (1 - u) + made[y, x + 1] * u) * (1 - v) + (made[y + 1, x] * (1 - u) + made[y + 1, x + 1] * u) * v


def ears(ring):
    """Any flat outline that does not cross itself, cut into triangles that look up."""
    ring = np.asarray(ring, float)
    x, y = ring.T
    left = list(range(len(ring)))
    if (x * np.roll(y, -1) - np.roll(x, -1) * y).sum() < 0:
        left.reverse()

    def area(a, b, c):
        return (b[..., 0] - a[..., 0]) * (c[..., 1] - a[..., 1]) - (b[..., 1] - a[..., 1]) * (c[..., 0] - a[..., 0])

    made = []
    while len(left) > 3:
        now = ring[left]
        before, after = np.roll(now, 1, 0), np.roll(now, -1, 0)
        big = area(before, now, after)
        longest = np.linalg.norm(after - before, axis=1)
        # THE FATTEST EAR FIRST: a corner that looks outward and has no other corner in its triangle.
        for k in np.argsort(-big / np.maximum(longest, 1e-9) ** 2):
            a, b, c = before[k], now[k], after[k]
            others = np.delete(now, [k - 1, k, (k + 1) % len(now)], 0)
            if big[k] <= 1e-9 or not ((area(a, b, others) >= 0) & (area(b, c, others) >= 0) & (area(c, a, others) >= 0)).any():
                break
        made.append((left[k - 1], left[k], left[(k + 1) % len(left)]))
        del left[k]
    return [*made, tuple(left)]


class Flat(Pile):
    """A pile whose skins lie flat: the picture is laid on from above and every corner looks up."""

    fine = True

    def __init__(self, seed=0):
        super().__init__(seed)
        self.looks = []

    def sheet(self, rows, closed=False, places=None, looks=None, alpha=1.0, cut=None, shade=0.5, held=None):
        """A skin over rows of corners (rows, corners in a row, 3), its upper side to the sky. After row `cut` it is no net but cut into triangles."""
        rows = np.asarray(rows, float)
        many, wide = rows.shape[:2]
        spots = rows.reshape(-1, 3)
        faces = [(i * wide + j, i * wide + (j + 1) % wide, (i + 1) * wide + (j + 1) % wide, (i + 1) * wide + j) for i in range(many - 1) if i != cut for j in range(wide if closed else wide - 1)]
        faces = [f for f in faces if len({tuple(np.round(spots[k], 3)) for k in f}) > 2]
        # WHICH WAY ROUND: most of it must look up.
        area = sum(np.cross(spots[f[1]] - spots[f[0]], spots[f[2]] - spots[f[0]])[2] for f in faces)
        if area < 0:
            faces = [f[::-1] for f in faces]
        if cut is not None:
            ring = np.concatenate((np.arange(wide) + cut * wide, (np.arange(wide) + (cut + 1) * wide)[::-1]))
            faces += [tuple(ring[list(f)]) for f in ears(spots[ring, :2])]
        laid = (spots[:, :2] + REACH) / (2 * REACH) if places is None else np.asarray(places, float).reshape(-1, 2)
        first = len(self.colours)
        self.add(spots, faces, [laid[list(f)] for f in faces], held, shade=np.full(len(spots), shade))
        alpha = np.broadcast_to(alpha, len(spots))
        for face, colour in zip(self.faces[first:], self.colours[first:], strict=True):
            colour[:, 3] = alpha[np.array(face) - self.count + len(spots)]
        self.looks.append(np.tile(UP, (len(spots), 1)) if looks is None else unit(np.asarray(looks, float).reshape(-1, 3)))


def slab(p, outline, up, lean, pushed, spun, seed):
    """One slab of the floor, broken off all round, its inner edge lifted."""
    rng = np.random.default_rng(seed)
    long = np.linalg.norm(np.roll(outline, -1, 0) - outline, axis=1)
    edge = []
    for a, b, far in zip(outline, np.roll(outline, -1, 0), long, strict=True):
        many = max(1, round(far / 13))
        along = unit(b - a)
        for s in np.arange(many) / many:
            # ITS EDGE IS BROKEN, not cut: a corner in every hand's breadth.
            edge.append(a + (b - a) * s - np.array((-along[1], along[0])) * (rng.uniform(-1.4, 0.7) if s else 0))
    edge = np.array(edge)
    middle = edge.mean(0)
    out = unit(middle)
    aside = np.array((-out[1], out[0]))
    far_in, far_out = ((edge - middle) @ out).min(), ((edge - middle) @ out).max()
    # A PLANE: high at its inner edge, on the floor at its outer one, leaning a little to one side.
    rise = -up / (far_out - far_in)
    tilt = lean / max(np.ptp((edge - middle) @ aside), 1)
    plane = lambda q: 5.2 + ((q - middle) @ out - far_out) * rise + ((q - middle) @ aside) * tilt  # noqa: E731
    looks = unit(np.array((*(-rise * out - tilt * aside), 1.0)))
    n, move = len(edge), out * pushed
    inner = middle + (edge - middle) * (1 - 1.3 / np.linalg.norm(edge - middle, axis=1))[:, None]
    top, low = np.maximum(plane(inner), 2.0), np.maximum(plane(edge) - rng.uniform(0.7, 1.7, n), 1.2)
    corners = np.vstack((np.column_stack((inner + move, top)), np.column_stack((edge + move, low)), np.column_stack((edge + move, low)), np.column_stack((edge + move + unit(edge - middle) * 0.8, np.full(n, -1.0)))))
    around = [(k, (k + 1) % n) for k in range(n)]
    faces = [tuple(range(n))] + [(n + a, n + b, b, a) for a, b in around] + [(3 * n + a, 3 * n + b, 2 * n + b, 2 * n + a) for a, b in around]
    laid = (np.vstack((inner, edge)) + REACH) / (2 * REACH)
    places = [laid[list(f)] for f in faces[: n + 1]]
    gone = np.concatenate(([0], np.cumsum(np.linalg.norm(np.roll(edge, -1, 0) - edge, axis=1)))) + rng.uniform(0, 9)
    for a, b in around:
        u = np.array((gone[a], gone[a + 1], gone[a + 1], gone[a])) % 1e9
        u = u - np.floor(u[0] / 40) * 40 + SIDE_PATCH[0] + 2
        v = SIDE_PATCH[1] - 1.5 - np.array((low[a] + 1, low[b] + 1, 0, 0))
        places.append((np.column_stack((u, v)) + REACH) / (2 * REACH))
    sides = np.column_stack((unit(edge - middle), np.full(n, 0.25)))
    # IT WAS TURNED a little as it was pushed: its picture stays where it is.
    about = (*(middle + move), 0)
    p.add(turn(corners, UP, spun, about), faces, places, shade=np.full(len(corners), 0.5))
    p.looks.append(turn(np.vstack((np.tile(looks, (n, 1)), unit(looks + 0.5 * sides), unit(sides), unit(sides))), UP, spun))


def rim():
    """The skin round the eye's opening in its black slime, the twelve teeth on it, and the slabs it broke and pushed aside."""
    p = Flat(1)
    many = 4 * round(max(p.sides(INNER), 132) / 4)
    a = np.arange(many) / many * 2 * np.pi
    way = np.column_stack((np.cos(a), np.sin(a)))
    # WHERE A LINE from the middle meets the opening's edge.
    r = np.linspace(20, INNER, 1500)
    inside = np.abs(way[:, None, 0] * r) < half_open(way[:, None, 1] * r)
    edge = r[np.maximum(inside.sum(1) - 1, 0)]
    rows = []
    for share, more, drop in ((0, 0.0, 0.6), (0, 0.2, None), (0, 1.6, None), (0, 4.0, None), (0.20, 1, None), (0.36, 1, None), (0.52, 1, None), (0.68, 1, None), (0.86, 0, None), (1, 0, None)):
        far = np.minimum(edge + (INNER - edge) * share + more, INNER)
        spots = way * far[:, None]
        rows.append(np.column_stack((spots, np.maximum(heights_at(0, spots), 1.2) if drop is None else np.full(many, drop))))
    # THE SLIME ENDS UNDER THE SLABS, here a hand further out and there less: seen from above it has no round edge.
    rng = np.random.default_rng(43)
    wave = sum(rng.uniform(0.5, 1) * np.sin(k * a + rng.uniform(0, 7)) for k in (3, 5, 8, 13)) * 2.6
    for far, high in ((INNER + 5, None), (SLABS + 1, None), (SLABS + 13 + wave, 1.1), (SLABS + 16.5 + 1.2 * wave, 0.0)):
        spots = way * np.broadcast_to(far, many)[:, None]
        rows.append(np.column_stack((spots, np.minimum(heights_at(0, spots), 2.4) if high is None else np.full(many, high))))
    # What lies under a slab wears the picture of the slime beside it.
    laid = np.array(rows)[..., :2].copy()
    far = np.linalg.norm(laid, axis=-1, keepdims=True)
    laid *= np.minimum(1, (INNER + 10) / far)
    p.sheet(rows, closed=True, places=(laid.reshape(-1, 2) + REACH) / (2 * REACH))
    for k, one in enumerate(slabs()):
        slab(p, *one, 60 + k)
    for k in range(len(TEETH)):
        middle, wide = tooth_way(k, 11)
        along = unit(np.gradient(middle, axis=0))
        aside = np.column_stack((-along[:, 1], along[:, 0]))
        rows = []
        for i in range(len(middle)):
            across = np.array((-1.0, -0.93, -0.55, 0, 0.55, 0.93, 1.0))
            spots = middle[i] + aside[i] * (across * wide[i])[:, None]
            t = i / (len(middle) - 1)
            top = 4.35 - 0.3 * t + (2.9 - 1.0 * t) * np.sqrt(np.clip(1 - across**2, 0, 1)) ** 0.8
            top[[0, -1]] = 2.4
            rows.append(np.column_stack((spots, top)))
        p.sheet(rows)
    return p


def lid(right, shut=1.0):
    """One of the two lids, its zero the seal's middle. The game gets it as it lies when the eye is shut (`shut` 1) and moves each corner by `slide`, whose
    width of the eye stands in the corner's red. For our pictures it is moved here, and what lies under the skin is left out."""
    p = Flat(2 + right)
    sign = 1 if right else -1
    line, *_ = seam(4)
    ahead = unit(np.gradient(line, axis=0))
    aside = np.column_stack((ahead[:, 1], -ahead[:, 0])) * sign
    longest = 2.0 + 9.5 * (half_open(line[:, 1]) / OPEN) ** 0.7
    gap = 0.45 + 0.33 * np.sin(line[:, 1] * 0.31 + 2 * right) * np.sin(line[:, 1] * 0.083 + 1) + 0.12 * np.sin(line[:, 1] * 1.7 + right)
    rows = []
    for inset, high in ((0.0, 0.9), (0.17, None), (1.1, None)):
        # THE GAP between the two rows of teeth is nowhere the same: here they touch, there a finger fits between them.
        spots = line + aside * np.minimum(inset + gap, 0.25 * longest)[:, None]
        # NO CORNER PASSES ITS NEIGHBOUR in the narrow valley between two teeth: there the skin would fold over and show its back.
        spots[:, 1] = (np.maximum.accumulate(spots[:, 1]) + np.minimum.accumulate(spots[::-1, 1])[::-1]) / 2
        rows.append(np.column_stack((spots, heights_at(1, spots) if high is None else np.full(len(spots), high))))
    level = np.linspace(-CORNER, CORNER, len(line))
    reach = half_open(level) + 6.0
    if shut < 1:
        reach = np.maximum(half_open(level) * shut + TUCKED - BACK * (1 - shut), 0)
    for share in (0.0, 0.10, 0.22, 0.36, 0.52, 0.72, 1.0):
        x = np.minimum(1.2 * longest + 3.4, np.maximum(reach, 1.25 * longest + 1.5) * 0.92) * (1 - share) + np.maximum(reach, 1.25 * longest + 1.5) * share
        blend = min(1.0, 0.45 + share * 3)
        spots = np.column_stack((x * sign, line[:, 1] * (1 - blend) + level * blend))
        rows.append(np.column_stack((spots, np.maximum(heights_at(1, spots), 2.0) if share < 1 else np.full(len(spots), 2.4))))
    rows = np.array(rows)
    laid = (rows.reshape(-1, 3)[:, :2] + REACH) / (2 * REACH)
    held = half_open(rows[..., 1]) / OPEN
    # TOWARD THE EYE'S CORNERS it grows as thin as the skin does there, so that it goes under it.
    rows[..., 2] = np.minimum(rows[..., 2], 1.6 + 0.35 * (CORNER - np.abs(rows[..., 1])))
    rows[..., 0] += sign * slide(rows[..., 1], shut)
    # ALL OF A LID MAY SHINE (alpha 0): how much light lies where, the picture says, and `Life` whether there is any.
    p.sheet(rows, cut=2, places=laid, alpha=0.0, held=held.ravel())
    return p


def eye(looks_at=(0.0, 0.0), awake=True):
    """The wet ball under the lids, seen as a low dome. `looks_at` is where its iris lies, in cm: in the game the material moves it. Not yet `awake` it is dull."""
    p = Flat(5)
    many = p.sides(CORNER, 72)
    a = np.arange(many) / many * 2 * np.pi
    rows = [np.column_stack((np.cos(a) * (OPEN + 7) * s, np.sin(a) * (CORNER + 3) * s, 0.7 + 0.9 * (1 - s**2) * np.ones(many))) for s in (0.002, 0.25, 0.5, 0.75, 1.0)]
    spots = np.array(rows).reshape(-1, 3)
    # ITS CORNERS LOOK OUTWARD more than so low a dome would: light runs over it as over a ball.
    p.sheet(rows, closed=True, places=(spots[:, :2] - looks_at) / LARGER / (2 * EYE_REACH) + 0.5, looks=np.column_stack((spots[:, 0] / 300, spots[:, 1] / 330, np.ones(len(spots)))), shade=0.55 if awake else 0.06)
    return p


def light():
    """What shines up between the shut teeth: a strip under both rows of them, bright in the middle of the eye, uneven, and dead at its corners."""
    p = Flat(6)
    line, *_ = seam(4)
    ahead = unit(np.gradient(line, axis=0))
    aside = np.column_stack((ahead[:, 1], -ahead[:, 0]))
    rng = np.random.default_rng(47)
    uneven = np.interp(np.arange(len(line)), np.arange(0, len(line) + 9, 9), rng.uniform(0.35, 1.0, len(line) // 9 + 2)[: len(np.arange(0, len(line) + 9, 9))])
    strong = np.clip(half_open(line[:, 1]) / OPEN, 0, 1) ** 1.2 * uneven
    rows = [np.column_stack((line + aside * off, np.full(len(line), 1.2))) for off in (-1.0, 0.0, 1.0)]
    p.sheet(rows, places=np.tile((np.array(LIGHT_PATCH) + (-4, 4) + REACH) / (2 * REACH), (3 * len(line), 1)), alpha=1 - np.concatenate((0.25 * strong, strong, 0.25 * strong)))
    return p


def wave_tooth():
    """One of the three that count the waves: a flat fang, bent as the ring is, so that it lies along it when it has fallen. It stands on its zero, and it falls about x."""
    p = Flat(7)
    around = p.sides(7.0, 16)
    a = np.arange(around + 1) / around * 2 * np.pi
    t = np.array((0.0, 0.05, 0.16, 0.32, 0.5, 0.68, 0.84, 0.95, 1.0))
    wide = 6.6 * (1 - t**1.9) ** 0.75 * (0.90 + 0.18 * np.sin(np.pi * np.clip(t * 2.4, 0, 1))) + 0.12
    wide[0] *= 0.7
    rows, looks, places = [], [], []
    for one, w in zip(t, wide, strict=True):
        high = WAVE_LONG * one
        # Round at its back, narrower at the inner side; it leans over the eye.
        out = np.column_stack((np.cos(a), np.sin(a) * (0.50 + 0.06 * np.cos(a)), 0 * a))
        rows.append(out * w + (-(high**2) / 2 / WAVE_AT, 0, high - 1.5))
        looks.append(np.column_stack((np.cos(a) * 0.55, np.sin(a), 0 * a + 0.12 + 0.3 * one)))
        places.append((np.column_stack((np.full(len(a), BONE_PATCH[0] + 1 + 55 * one), BONE_PATCH[1] + 8 + 42 * np.abs(a / np.pi - 1))) + REACH) / (2 * REACH))
    p.sheet(rows, places=places, looks=looks)
    return p


def waves(stand=(1, 1, 1)):
    """The three teeth: 1 stands, 0 has fallen, anything between is on its way."""
    parts = {}
    for k, (degrees, up) in enumerate(zip(WAVES, stand, strict=True)):
        out = np.radians(degrees)
        parts[f"wave{k + 1}"] = (wave_tooth(), (WAVE_AT * np.cos(out), WAVE_AT * np.sin(out), WAVE_HIGH), (-90.0 * (1 - up), 0.0, degrees))
    return parts


def seal(shut, stand=(1, 1, 1), looks_at=(0.0, 0.0), lit=False, awake=True):
    """`shut` from 0 to 1 moves both lids, as the game does."""

    def made():
        parts = {"rim": (rim(), (0, 0, 0), (0, 0, 0)), "eye": (eye(looks_at, awake), (0, 0, 0), (0, 0, 0))}
        for name, right in (("lid_right", True), ("lid_left", False)):
            parts[name] = (lid(right, shut), (0, 0, 0), (0, 0, 0))
        if lit:
            parts["light"] = (light(), (0, 0, 0), (0, 0, 0))
        return {**parts, **waves(stand)}

    return made


#: Before the first step it is wide open, dull, and looks nowhere. From the first step on it looks at the player; then half shut with two waves behind
#: them, and shut.
STATES = {
    "untouched": (seal(0.0, awake=False), 0.0),
    "open": (seal(0.0, looks_at=(24.0, -20.0)), 0.0),
    "half": (seal(0.55, (0, 0, 1), (16.0, -13.0)), 0.0),
    "shut": (seal(1.0, (0, 0, 0), lit=True), 1.0),
}


def alone(make, tilt=(0, 0, 0)):
    return lambda: {"piece": (make(), (0, 0, 0), tilt)}


#: What is looked at by itself from 1.5 m: what makes it, the place looked at, and from which side.
PIECES = {
    "rim": (alone(rim), (165, 75, 5), (0.75, -0.75, 0.9)),
    "corner": (seal(0.62, (0, 0, 1)), (10, 128, 4), (0.5, -0.8, 1.2)),
    "lid": (alone(lambda: lid(True)), (28, -20, 3), (-0.5, -0.8, 1.1)),
    "teeth": (seal(1.0, (0, 0, 0), lit=True), (0, 10, 3), (0.35, -0.9, 1.2)),
    "tooth": (alone(wave_tooth), (-4, 0, 30), (0.3, -1, 0.5)),
}
MOST = 15000


def write(folder):
    from PIL import Image  # Blender reads this file for its shapes and has no Pillow.

    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    for first, made in (("void_seal", pictures()), ("void_eye", eye_pictures())):
        for name, one in made.items():
            Image.fromarray((np.clip(one[::-1], 0, 1) * 255 + 0.5).astype(np.uint8)).save(folder / f"{first}_{name}.png")
            print("wrote", folder / f"{first}_{name}.png")


__all__ = ["PIECES", "STATES", "turn"]

if __name__ == "__main__":
    write(sys.argv[1])
