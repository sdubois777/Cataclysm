"""The ground of the Void's town as the game is to draw it: numbers only, no Blender.

WHAT IS HERE, and what each part becomes in the game:
- `setts`, `earth`, `rock`: three pictures that come again. Imported once.
- `Floor`: the plan's cells made into fields every 12.5 cm (how far to the torn line, where paving is gone). Made in C++ while a floor is raised.
- `shade`: what the ground's material does for one point of the screen, word for word; the comments count what it reads.
- `outline`, `curtain`: the torn edge as a mesh that follows the field and not the cells' sides. Made in C++ while a floor is raised.

THE ONE IDEA. Paving is a picture of rows. Every row of the floor is pushed along by a chance of its own, and every stone knows where its middle
lies. So a stone is there or not as a WHOLE, has its own tone, has sunk or tipped on its own, and no square of the picture is ever seen again.

Lengths are centimetres. In the floor's arrays the first index is y and the second x.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from field import noise, shards  # noqa: E402
from village_surfaces import clouds  # noqa: E402

CELL = 400.0
#: The paving's picture: its side, its points and its rows.
TILE, POINTS, ROWS = 512.0, 2048, 42
EARTH = 640.0
#: Where the earth between the stones lies, under the stones' tops.
JOINT = -6.3
STEP = 12.5
#: From the ground to the sun, as the approved pictures have it.
SUN = -np.array((0.62, 0.24, -0.75)) / np.linalg.norm((0.62, 0.24, -0.75))


def fit(x, a, b, low=0.0, high=1.0):
    t = np.clip((x - a) / (b - a), 0, 1)
    return low + (high - low) * t * t * (3 - 2 * t)


def mix(a, b, t):
    return a + (b - a) * t


def luck(a, b, c=0):
    """A number between 0 and 1 from whole numbers, the same in the game."""
    h = (np.asarray(a, np.int64) * 374761393 + np.asarray(b, np.int64) * 668265263 + c * 1274126177) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


def blurred(a, cm, step):
    """Softened over about `cm`, and it still comes again."""
    k = np.fft.fftfreq(a.shape[0]), np.fft.rfftfreq(a.shape[1])
    w = np.exp(-2 * (np.pi * cm / step) ** 2 * (k[0][:, None] ** 2 + k[1][None] ** 2))
    return np.fft.irfft2(np.fft.rfft2(a) * w, a.shape)


def slopes(h, step):
    return (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / (2 * step), (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / (2 * step)


# the pictures ---------------------------------------------------------------------------------------------------------------


#: The paving's picture is twice as high as wide. Lower half: rows of setts. Upper half: rows of slabs, then rows of long kerb stones, which the pale
#: rings of the square are made of too. One picture, so that the material reads the same number of pictures wherever it is.
SETTS, SLABS, KERBS = 42, 6, 6
SLAB, KERB = 62.0, 70 / 3
#: For each kind of row: where it begins in the picture, how far until it comes again, its first row and how many.
KINDS = {"setts": (0.0, TILE, 0, SETTS), "slabs": (TILE, SLABS * SLAB, SETTS, SLABS), "kerbs": (TILE + SLABS * SLAB, KERBS * KERB, SETTS + SLABS, KERBS)}


def _cells(rng):
    """Every stone of the picture as (kind, row, left, right, lower, upper side), and the rows' sides."""
    # ROWS OF UNLIKE HEIGHT lie beside each other, as the setters had the stones.
    high = rng.uniform(10.0, 14.8, SETTS)
    edge = np.r_[0, np.cumsum(high / high.sum() * TILE)]
    edge = np.r_[edge, TILE + SLAB * np.arange(1, SLABS + 1), TILE + SLABS * SLAB + KERB * np.arange(1, KERBS + 1)]
    edge[-1] = 2 * TILE
    out = []
    for r in range(SETTS):
        # SHORT AND LONG SIDE BY SIDE: most are nearly square, one in six is twice as long as its neighbour.
        luck_ = rng.random(70)
        wide = np.where(luck_ < 0.55, rng.uniform(10.5, 16, 70), np.where(luck_ < 0.86, rng.uniform(16, 22, 70), rng.uniform(23, 32, 70)))
        wide = wide[: np.searchsorted(np.cumsum(wide), TILE)]
        cut = np.r_[0, np.cumsum(wide / wide.sum() * TILE)]
        out += [("setts", r, cut[k], cut[k + 1], edge[r], edge[r + 1]) for k in range(len(wide))]
    for r in range(SETTS, SETTS + SLABS):
        c, d = edge[r], edge[r + 1]
        for k in range(8):
            # EIGHT SLABS A ROW, so that they stand in line across the rows; nearly half have broken into two or four.
            a, b = 64.0 * k, 64.0 * (k + 1)
            m, n, how = a + 64 * rng.uniform(0.36, 0.64), c + SLAB * rng.uniform(0.38, 0.62), rng.random()
            parts = [(a, b, c, d)] if how < 0.50 else [(a, m, c, d), (m, b, c, d)] if how < 0.74 else [(a, b, c, n), (a, b, n, d)] if how < 0.90 else [(a, m, c, n), (m, b, c, n), (a, m, n, d), (m, b, n, d)]
            out += [("slabs", r, *q) for q in parts]
    for r in range(SETTS + SLABS, len(edge) - 1):
        wide = rng.uniform(25, 50, 30)
        wide = wide[: np.searchsorted(np.cumsum(wide), TILE)]
        cut = np.r_[0, np.cumsum(wide / wide.sum() * TILE)]
        out += [("kerbs", r, cut[k], cut[k + 1], edge[r], edge[r + 1]) for k in range(len(wide))]
    return out, edge


#: How a stone of each kind is worn: gap to its neighbours (from, to), how round its corners are, how high its back is, how unquiet its top.
WEAR = {"setts": ((0.6, 1.75), (0.34, 0.74), 2.7, 1.0), "slabs": ((0.5, 1.9), (0.05, 0.16), 1.6, 1.2), "kerbs": ((0.6, 1.5), (0.30, 0.62), 3.4, 1.0)}
#: The height of a stone's back from its rim (0) to its middle (1).
BACKS = {"setts": (-5.5, -1.3, 0.05, 0.42, 0.84, 1.0), "slabs": (-4.5, -0.9, 0.40, 0.80, 0.97, 1.0), "kerbs": (-5.0, -1.2, 0.15, 0.52, 0.90, 1.0)}


def setts(seed=7):
    """The picture of rows of worn stones. Each stays inside its own row, so a row may be moved along without cutting a stone."""
    rng = np.random.default_rng(seed)
    step, shape = TILE / POINTS, (2 * POINTS, POINTS)
    cells, edge = _cells(rng)
    z = np.full(shape, -9.0, np.float32)
    to_u, to_v, half, pale = (np.zeros(shape, np.float32) for _ in range(4))
    number = np.zeros(shape, np.int32)
    row = np.clip(np.searchsorted(edge, (np.arange(2 * POINTS) + 0.5) * step, "right") - 1, 0, len(edge) - 2)

    def two(n, s, octaves, rough=0.6):
        """Clouds for both halves of the picture, each half its own."""
        return np.vstack([clouds(POINTS, n, s, octaves, rough), clouds(POINTS, n, s + 500, octaves, rough)])

    fine, lump = two(110, 3, 3), two(40, 4, 2)
    count, last = 0, None
    for kind, r, a, b, c, d in cells:
        gap, round_by, back, unquiet = WEAR[kind]
        count = count + 1 if last == r else 1
        last = r
        slab = kind == "slabs"
        p = np.array(((a, c), (b, c), (b, d), (a, d))) + rng.uniform(-1, 1, (4, 2)) * ((0.8, 0.8) if slab else (2.1, 1.3))
        middle = p.mean(0)
        i = np.arange(int(a / step) - 10, int(b / step) + 11)
        j = np.arange(int(round(c / step)), int(round(d / step)))
        x, y = np.meshgrid((i + 0.5) * step, (j + 0.5) * step)
        at = np.ix_(j, i % POINTS)
        own_fine, own_lump = fine[at], lump[at]
        big = min(b - a, d - c) / 2
        round_ = big * rng.uniform(*round_by)
        over = 0.0
        for s in range(4):
            along = p[(s + 1) % 4] - p[s]
            along /= np.linalg.norm(along)
            out = (x - p[s, 0]) * along[1] - (y - p[s, 1]) * along[0] + rng.uniform(*gap)
            over = over + np.maximum(out + round_, 0) ** 2
        # EDGES ARE CHIPPED, each where chance has it.
        far = np.sqrt(over) - round_ + 0.6 * own_lump + (3.0 if slab else 2.2) * np.clip(own_lump - 0.26, 0, 1) + 0.25 * own_fine
        # A SLAB IS FLAT to a hand's breadth from its rim, a sett is round all over.
        deep = -far / (7.0 if slab else big)
        dome = back * rng.uniform(0.65, 1.3)
        tall = dome * np.interp(deep, (-0.5, 0, 0.07, 0.20, 0.55, 1.0), BACKS[kind])
        tall += unquiet * (0.8 * own_lump + 0.35 * own_fine) * fit(deep, 0, 0.3) + rng.normal(0, 0.75)
        lean = rng.normal(0, 0.012 if slab else 0.035, 2)
        tall += lean[0] * (x - middle[0]) + lean[1] * (y - middle[1])
        # SOME HAVE SPLIT, and frost has taken a little beside the split.
        if rng.random() < (0.45 if slab else 0.07):
            angle, bend = rng.uniform(0, np.pi), rng.uniform(4, 9)
            s, t = (x - middle[0]) * np.cos(angle) + (y - middle[1]) * np.sin(angle), (y - middle[1]) * np.cos(angle) - (x - middle[0]) * np.sin(angle)
            tall -= 1.3 * fit(np.abs(t + 0.12 * big * np.sin(s / bend) + 1.1 * own_lump + rng.uniform(-0.3, 0.3) * big), 0.75, 0.15)
        # NEIGHBOURS MEET where the higher of the two lies.
        better = (tall > z[at]) & (far < 1.2)
        z[at] = np.where(better, tall, z[at])
        to_u[at] = np.where(better, middle[0] - x, to_u[at])
        to_v[at] = np.where(better, middle[1] - y, to_v[at])
        half[at] = np.where(better, 0.5 * np.hypot(b - a, d - c), half[at])
        number[at] = np.where(better, count, number[at])
        pale[at] = np.where(better, {"setts": 0.0, "slabs": 1.0, "kerbs": 0.55}[kind], pale[at])
    z = np.maximum(z, -8.0).astype(np.float32)
    middle, small, wide = (0.5 + 0.9 * two(n, s, l, 0.65) for n, s, l in ((39, 11, 5), (220, 12, 3), (6, 13, 4)))
    low = mix(np.array((0.235, 0.220, 0.201)), np.array((0.125, 0.117, 0.107)), pale[..., None])
    high_ = mix(np.array((0.450, 0.424, 0.382)), np.array((0.285, 0.268, 0.240)), pale[..., None])
    colour = mix(low, high_, (0.40 + fit(middle, 0.3, 0.7, -0.12, 0.34))[..., None])
    colour = mix(colour, low * 0.45, (0.24 * fit(wide + fit(small, 0.3, 0.7, -0.1, 0.1), 0.48, 0.74))[..., None])
    colour = mix(colour, low * 0.60, fit(small, 0.58, 0.84, 0, 0.42)[..., None])
    spot = fit(0.5 + 0.9 * two(100, 14, 2, 0.7), 0.64, 0.76) * fit(0.5 + 0.9 * two(11, 15, 2), 0.52, 0.64)
    colour = mix(colour, np.array((0.05, 0.05, 0.04)), (0.45 * spot)[..., None])
    # THE BACK IS RUBBED PALE, not the rim: a pale line round every stone is what a drawing has.
    worn = z - blurred(z, 2.6, step)
    colour = mix(colour, np.minimum(1, high_ * 1.35), (0.34 * fit(worn, 0.3, 2.4) * fit(middle, 0.36, 0.66, 0.1, 0.9))[..., None])
    # DIRT LIES WHERE LITTLE LIGHT COMES: how much higher the ground round a point is than the point.
    hollow = np.clip(blurred(np.maximum(z, JOINT), 3.0, step) - z, 0, 6)
    colour = mix(colour, np.array((0.040, 0.033, 0.027)), (0.9 * fit(hollow, 0.9, 3.8))[..., None])
    gx, gy = slopes(z + 0.15 * two(150, 21, 3, 0.7), step)
    return {"colour": colour.astype(np.float32), "z": z, "gx": gx.astype(np.float32), "gy": gy.astype(np.float32), "to_u": to_u, "to_v": to_v, "half": half,
            "number": number, "row": row, "edge": edge, "open": (1 - 0.75 * fit(hollow, 0.5, 4.5)).astype(np.float32)}


def earth(seed=5):
    """Trodden earth with small stones in it: a picture that comes again."""
    rng, step = np.random.default_rng(seed), EARTH / POINTS
    wide, middle, fine = (0.5 + 0.95 * clouds(POINTS, n, s, l, 0.66) for n, s, l in ((5, 31, 4), (38, 32, 5), (246, 33, 3)))
    z = 4.2 * (middle - 0.5) + 2.4 * (wide - 0.5) + 1.0 * (fine - 0.5)
    colour = mix(np.array((0.066, 0.049, 0.034)), np.array((0.182, 0.149, 0.112)), (fit(wide, 0.34, 0.66, 0, 0.6) + fit(middle, 0.32, 0.7, -0.1, 0.5))[..., None])
    colour = mix(colour, np.array((0.034, 0.028, 0.023)), fit(fine, 0.55, 0.80, 0, 0.75)[..., None])
    thick = 0.5 + 0.9 * clouds(POINTS, 9, 36, 3)
    for _ in range(17000):
        x, y = rng.integers(0, POINTS, 2)
        if rng.random() > fit(thick[y, x], 0.35, 0.75, 0.16, 1):
            continue
        r = min(4.2, 0.55 * (rng.random() + 2e-3) ** (-1 / 2.6))
        n = int(r * 1.5 / step) + 2
        i = np.arange(-n, n + 1)
        u, v = np.meshgrid(i * step, i * step)
        a, e = rng.uniform(0, 3.14), rng.uniform(0.65, 1.0)
        u, v = (u * np.cos(a) + v * np.sin(a)) / r, (v * np.cos(a) - u * np.sin(a)) / (r * e)
        # A BROKEN STONE has flat sides and no round ones.
        side = np.max([np.cos(t) * u + np.sin(t) * v for t in np.cumsum(rng.uniform(0.7, 1.6, 7))], 0)
        top = r * (0.75 * np.clip(1.7 * (1 - side), 0, 0.8) + rng.uniform(-0.25, 0.25) * u)
        on, at = side < 1, np.ix_((y + i) % POINTS, (x + i) % POINTS)
        z[at] = np.where(on, z[at] + top, z[at])
        shade_ = rng.uniform(0.15, 0.40)
        colour[at] = np.where(on[..., None], np.array((1.0, 0.95, 0.87)) * shade_ * fit(side, 1.0, 0.6, 0.35, 1)[..., None], colour[at])
    hollow = np.clip(blurred(z, 2.5, step) - z, 0, 4)
    colour = colour * (1 - 0.7 * fit(hollow, 0.2, 2.2))[..., None]
    gx, gy = slopes(z, step)
    return {"colour": colour.astype(np.float32), "z": z.astype(np.float32), "gx": gx.astype(np.float32), "gy": gy.astype(np.float32)}


def _broken(points, across, down, seed):
    """Broken stone that comes again both ways: how far each piece's own face stands out (about -1 to 1), its luck, and how far its border is, in centimetres."""
    rng = np.random.default_rng(seed)
    middle, face = rng.random((down, across, 2)) * 0.8 + 0.1, rng.random((down, across, 4))
    wide, high = TILE / across, TILE / down
    x, y = np.meshgrid((np.arange(points) + 0.5) / points * across, (np.arange(points) + 0.5) / points * down)
    near, second = np.full(x.shape, 9e9), np.full(x.shape, 9e9)
    out, luck = np.zeros(x.shape), np.zeros(x.shape)
    for k in range(9):
        i, j = np.floor(x).astype(int) + k % 3 - 1, np.floor(y).astype(int) + k // 3 - 1
        m, f = middle[j % down, i % across], face[j % down, i % across]
        gx, gy = x - i - m[..., 0], y - j - m[..., 1]
        far = np.hypot(gx * wide, gy * high)
        first = far < near
        second = np.where(first, near, np.minimum(second, far))
        near = np.where(first, far, near)
        out = np.where(first, (f[..., 0] - 0.5) * 1.1 + 2.0 * (gx * (f[..., 1] - 0.5) + gy * (f[..., 2] - 0.5)), out)
        luck = np.where(first, f[..., 3], luck)
    return out, luck, (second - near) / 2


def rock(seed=9, points=1024, band=True):
    """The torn side: broken stone in beds, each piece with a flat face and a tone of its own, earth in the joints. Comes again both ways after 512 cm.

    `band`: the dark earth under the paving, for the drawing, whose v is the depth. The game's picture has none: there the material adds it by the real depth,
    because a face that looks along the line is seen from its own side and has another place in the picture.
    """
    step = TILE / points
    bend = [9 * clouds(points, n, seed + k, 5, 0.66) for n, k in ((11, 1), (12, 2))]
    large, small, least = _broken(points, 5, 13, seed), _broken(points, 14, 31, seed + 1), _broken(points, 46, 80, seed + 2)
    u, v = np.meshgrid(np.arange(points) + 0.5, np.arange(points) + 0.5)

    def bent(picture):
        return _read({"a": picture}, "a", (u + bend[0] / step) * step, (v + bend[1] / step) * step, TILE)

    (out, tone, gap), (out2, tone2, gap2), (out3, tone3, _) = ([bent(one) for one in each] for each in (large, small, least))
    grain, wide = clouds(points, 150, seed + 5, 4, 0.72), clouds(points, 5, seed + 6, 5, 0.6)
    # A CRACK OPENS HERE AND THERE and is closed elsewhere: round every piece it would be the skin of a lizard. Most pieces part only by how far they stand out.
    gaping = fit(clouds(points, 8, seed + 7, 3, 0.6), 0.02, 0.45)
    joint, joint2 = (1 - fit(gap + 1.5 * grain, 0.2, 3.4)) * gaping, (1 - fit(gap2 + 0.8 * grain, 0.1, 1.2)) * 0.5 * gaping
    # MORE OF THE SMALLEST PIECES where the stone is rotten.
    rotten = fit(clouds(points, 7, seed + 8, 4, 0.6), -0.05, 0.45, 0.15, 1)
    z = 19 * out + 6.5 * out2 + 2.1 * rotten * out3 + 0.9 * grain - 5.0 * joint - 1.5 * joint2
    light = np.clip(0.50 + 0.22 * (tone - 0.5) + 0.22 * (tone2 - 0.5) + 0.20 * rotten * (tone3 - 0.5) + 0.22 * wide + 0.14 * grain, 0, 1)
    colour = mix(np.array((0.060, 0.053, 0.048)), np.array((0.215, 0.196, 0.176)), light[..., None])
    # EARTH LIES IN THE JOINTS and on what leans back.
    earthy = np.clip(np.maximum(0.85 * joint, 0.55 * joint2) + 0.55 * fit(wide + 0.5 * grain, 0.25, 0.9), 0, 1)
    colour = mix(colour, np.array((0.056, 0.043, 0.033)) * (1 + 0.5 * grain[..., None]), earthy[..., None])
    hollow = np.clip(blurred(z, 5, step) - z, 0, 9)
    colour = np.clip(colour * (1 - 0.6 * fit(hollow, 0.3, 4.0))[..., None], 0.004, 1)
    depth = v * step + 26 * np.clip(wide + 0.4 * grain, -1, 1)
    if band:
        colour = mix(np.array((0.050, 0.040, 0.032)) * (1 + 0.4 * grain[..., None]), colour, fit(depth, 45, 85)[..., None])
    gx, gy = slopes(z, step)
    return {"colour": colour.astype(np.float32), "gx": np.clip(gx, -2.5, 2.5).astype(np.float32), "gy": np.clip(gy, -2.5, 2.5).astype(np.float32),
            "rough": (0.5 + 0.5 * np.clip(wide + 0.4 * grain, -1, 1)).astype(np.float32)}


# the floor ------------------------------------------------------------------------------------------------------------------


class Floor:
    """What the game works out from the plan's cells. `cells[y, x]` says what is ground. Fields every 12.5 cm with room round them."""

    def __init__(self, cells, seed, layings):
        self.cells, self.seed, self.layings = np.asarray(cells, bool), seed, layings
        high, wide = self.cells.shape
        self.low = np.array((-CELL, -CELL))
        self.size = (int((high + 2) * CELL / STEP) + 1, int((wide + 2) * CELL / STEP) + 1)
        y, x = np.meshgrid(*(self.low[1 - k] + STEP * np.arange(self.size[k]) for k in (0, 1)), indexing="ij")
        flat = np.stack((x.ravel(), y.ravel(), np.zeros(x.size)), 1)
        j, i = np.nonzero(self.cells)
        out = np.full(x.shape, 9e9)
        for a, b in zip(i * CELL, j * CELL, strict=True):
            gap = np.hypot(np.maximum(np.maximum(a - x, x - a - CELL), 0), np.maximum(np.maximum(b - y, y - b - CELL), 0))
            out = np.minimum(out, gap)
        room = np.pad(self.cells, 1)
        within = np.full(x.shape, 9e9)
        for b, a in zip(*np.nonzero(~np.pad(room, 1)), strict=True):
            a, b = (a - 2) * CELL, (b - 2) * CELL
            within = np.minimum(within, np.hypot(np.maximum(np.maximum(a - x, x - a - CELL), 0), np.maximum(np.maximum(b - y, y - b - CELL), 0)))
        #: How far past the line where a body is stopped; below 0 on walked ground.
        self.past = np.where(out > 0, out, -within)

        def rough(size, k):
            return noise(flat, size, seed + k).reshape(x.shape)

        # THE SQUARES GO: the cells are softened over two metres, which fills the notches of a stair of cells and rounds every corner; then the line
        # is broken in three sizes, as the pictures' own ground is. It never comes nearer than 18 cm to where a body is stopped.
        soft = blurred((out <= 0).astype(float), 150, STEP)
        a, b, c = (shards(flat * (1, 1, 0) + 7 * k, s, seed + k)[0].reshape(x.shape) for s, k in ((310, 21), (105, 22), (36, 23)))
        line = (soft - 0.34) * 560 + 80 * a + 66 * b + 24 * c + 25 * rough(300, 24)
        # BOTH LIMITS HOLD AFTER THE BREAKING: never more than `MOST_PAST` past the line where a body is stopped, never less than `LEAST_PAST`.
        most = MOST_PAST - np.maximum(0, 30 - 50 * b - 20 * c)
        least = np.maximum(LEAST_PAST, 24 + 20 * b + 12 * c + 6 * rough(60, 25))
        self.line = np.clip(line, least - self.past, np.maximum(most, least) - self.past)
        self.crack = self.cracks(x, y)
        self.line = np.minimum(self.line, self.crack + np.clip(11 * b + 13 * c, -4, 7))
        # PAVING IS GONE in whole patches, more of them at the torn edge.
        self.gone = rough(290, 41) + 0.45 * rough(85, 42) + 0.40 * np.clip(1 - self.line / 170, 0, 1)
        # PAST THE LINE WHERE ONE IS STOPPED the ground has sunk in plates and carries no paving; under a body's feet it never has.
        sunk = fit(self.past + np.clip(26 * b + 10 * c, -20, 20), 22, 33)
        self.height = -sunk * np.maximum(17, 20 + 0.20 * np.clip(self.past, 0, 200) + 26 * (b + 0.45) + 9 * c) + sunk * 3 * rough(30, 26)
        # HOW FAR THE PAVING REACHES is as torn as the line itself: here a step past it, there half a metre short of it.
        self.reach = np.minimum(20 + 40 * np.minimum(rough(110, 27), 0.6) + 26 * b, MOST_PAVED - 9)
        self.height = np.minimum(self.height, 0)
        self.sunk = sunk

    def cracks(self, x, y):
        """How far each place is from a crack's side. Cracks begin at the torn line and run in, fork and grow thin; none is wider than `WIDEST_CRACK`."""
        rng, far = np.random.default_rng(self.seed + 77), np.full(x.shape, 200.0)
        at = np.argwhere(np.abs(self.past - 15) < 9)
        starts = []
        for k in rng.permutation(len(at)):
            p = self.low + at[k][::-1] * STEP
            if all(np.hypot(*(p - q)) > 330 for q in starts):
                starts.append(p)
        for p in starts:
            j, i = ((p - self.low)[::-1] / STEP).astype(int)
            slope = -np.array((self.past[j, min(i + 3, x.shape[1] - 1)] - self.past[j, i - 3], self.past[min(j + 3, x.shape[0] - 1), i] - self.past[j - 3, i]))
            walkers = [(p, np.arctan2(slope[1], slope[0]) + rng.normal(0, 0.5), rng.uniform(0.5, 1) * (WIDEST_CRACK / 2 - 4), rng.uniform(90, 330))]
            while walkers:
                p, angle, wide, long = walkers.pop()
                gone = 0.0
                while gone < long:
                    angle += rng.normal(0, 0.42)
                    leg = rng.uniform(12, 34)
                    q = p + leg * np.array((np.cos(angle), np.sin(angle)))
                    low, high = np.minimum(p, q) - 60, np.maximum(p, q) + 60
                    a, b = ((low - self.low) / STEP).astype(int).clip(0), ((high - self.low) / STEP).astype(int).clip(0)
                    cut = np.s_[a[1] : b[1], a[0] : b[0]]
                    t = np.clip(((x[cut] - p[0]) * (q - p)[0] + (y[cut] - p[1]) * (q - p)[1]) / leg**2, 0, 1)
                    gap = np.hypot(x[cut] - p[0] - t * (q - p)[0], y[cut] - p[1] - t * (q - p)[1]) - wide * (1 - (gone + t * leg) / (long + 34))
                    far[cut] = np.minimum(far[cut], gap)
                    p, gone = q, gone + leg
                    if rng.random() < 0.13 and long - gone > 60:
                        walkers.append((p, angle + rng.choice((-1, 1)) * rng.uniform(0.5, 1.1), wide * (1 - gone / long) * 0.75, (long - gone) * 0.6))
        return far

    def at(self, field, x, y):
        u, v = (np.asarray(x) - self.low[0]) / STEP, (np.asarray(y) - self.low[1]) / STEP
        u, v = np.clip(u, 0, self.size[1] - 1.001), np.clip(v, 0, self.size[0] - 1.001)
        i, j = u.astype(np.int32), v.astype(np.int32)
        f, g = u - i, v - j
        return (field[j, i] * (1 - f) + field[j, i + 1] * f) * (1 - g) + (field[j + 1, i] * (1 - f) + field[j + 1, i + 1] * f) * g


#: How far drawn ground may reach past the line where a body is stopped, how far it always does, how far paving may; and how wide a crack gets.
MOST_PAST, LEAST_PAST, MOST_PAVED, WIDEST_CRACK = 150.0, 12.0, 60.0, 30.0


# the material ---------------------------------------------------------------------------------------------------------------


def _read(tile, name, u, v, side):
    """A picture read between four of its points."""
    a = tile[name]
    # As many points a centimetre along v as along u, however high the picture is.
    u, v = u / side * a.shape[1] - 0.5, v / side * a.shape[1] - 0.5
    i, j = np.floor(u).astype(np.int64), np.floor(v).astype(np.int64)
    f, g = (u - i).astype(np.float32), (v - j).astype(np.float32)
    if a.ndim == 3:
        f, g = f[..., None], g[..., None]
    i, j, k, m = i % a.shape[1], j % a.shape[0], (i + 1) % a.shape[1], (j + 1) % a.shape[0]
    return (a[j, i] * (1 - f) + a[j, k] * f) * (1 - g) + (a[m, i] * (1 - f) + a[m, k] * f) * g


def _near(tile, name, u, v):
    a = tile[name]
    return a[np.floor(v / TILE * POINTS).astype(np.int64) % (2 * POINTS), np.floor(u / TILE * POINTS).astype(np.int64) % POINTS]


class Laying:
    """One way the stones lie. `kind`: "rows", "ring", "slabs" or "kerbs". `at` is a place on its first row (a ring's middle), `turn` its rows' way.

    A laying ends where `inside` falls to 0. Every stone asks that at its own middle, so each of two layings that meet ends with whole stones.
    """

    def __init__(self, kind, at, turn=0.0, inside=None, pale=(), number=1):
        self.kind, self.at, self.turn, self.inside, self.pale, self.number = kind, at, np.radians(turn), inside, pale, number
        self.cos, self.sin = np.cos(self.turn), np.sin(self.turn)


def _laid(floor, tile, x, y, lay):
    """Where a point lies in the paving's picture, the number of its row, how often a ring's picture comes again, and the way u and v run there."""
    dx, dy = x - lay.at[0], y - lay.at[1]
    picture = "slabs" if lay.kind == "slabs" else "kerbs" if lay.kind == "kerbs" else "setts"
    start, period, first, many = KINDS[picture]
    if lay.kind == "ring":
        r, angle = np.hypot(dx, dy), np.arctan2(dy, dx)
        # PALE RINGS lie between two rows of setts: outside each of them the setts' rows begin a kerb's width farther out.
        v, in_pale = r, np.zeros(r.shape, bool)
        for k, far in enumerate(lay.pale):
            v = np.where(r > far + KERB, r - (k + 1) * KERB, v)
            here = (r >= far) & (r <= far + KERB)
            in_pale |= here
            v = np.where(here, 1e5 + k * KERB + np.clip(r - far, 0, KERB - 1e-3), v)
        pale_v = v - 1e5
        v_in = np.where(in_pale, KINDS["kerbs"][0] + pale_v, v % TILE)
        row = tile["row"][np.minimum(np.floor(v_in / TILE * POINTS), 2 * POINTS - 1).astype(np.int64)]
        whole = np.where(in_pale, 50_000 + row, np.floor(v / TILE).astype(np.int64) * SETTS + row)
        # A RING ENDS WHERE IT BEGAN: the picture comes again a whole number of times, and the stone on the seam is one stone.
        middle = r + (tile["edge"][row] + tile["edge"][row + 1]) / 2 - v_in
        times = np.maximum(1, np.round(2 * np.pi * middle / TILE))
        u, turns = (angle / (2 * np.pi) + 0.5) * times * TILE, times.astype(np.int64)
        # IN A RING u RUNS ROUND and v outward.
        ax, ay, bx, by = -np.sin(angle), np.cos(angle), np.cos(angle), np.sin(angle)
    else:
        ax, ay, bx, by = lay.cos, lay.sin, -lay.sin, lay.cos
        u, v = ax * dx + ay * dy, bx * dx + by * dy
        if lay.kind == "rows":
            # ROWS BEND, slowly and once in thirteen metres.
            v = v + 30 * np.sin(u / 207 + 0.7 * np.sin(v / 620))
        v_in, count = start + v % period, np.floor(v / period).astype(np.int64)
        row = tile["row"][np.minimum(np.floor(v_in / TILE * POINTS), 2 * POINTS - 1).astype(np.int64)]
        whole, turns = count * many + row, np.full(np.shape(u), 1 << 40)
    # NO TWO LAYINGS OF A FLOOR have the same rows.
    whole = whole + 100_000 * lay.number
    push = np.floor(luck(whole, 3, floor.seed) * POINTS) * TILE / POINTS
    if lay.kind == "slabs":
        # SLABS STAND IN LINE across the rows: a row is moved by whole slabs only.
        push = np.floor(luck(whole, 3, floor.seed) * 7.99) * 64.0
    return u + push, v_in, whole, turns, (ax, ay, bx, by), (r, angle, 2 * np.pi / (times * TILE)) if lay.kind == "ring" else None


def _stones(floor, tile, x, y, lay):
    """The stone over a point: its height there, its slope, colour and how open it lies; -99 high where none is. Reads: the stones' middles (1), the floor's fields
    at that middle (1), height and slopes (1), colour (1)."""
    u, v, row, turns, (ax, ay, bx, by), ring = _laid(floor, tile, x, y, lay)
    to_u, to_v, half, number = (_near(tile, n, u, v) for n in ("to_u", "to_v", "half", "number"))
    if ring:
        # EXACTLY ROUND THE RING, or the points of a long stone near the middle would each find another place for it.
        far, angle = ring[0] + to_v, ring[1] + to_u * ring[2]
        cx, cy = lay.at[0] + far * np.cos(angle), lay.at[1] + far * np.sin(angle)
    else:
        cx, cy = x + to_u * ax + to_v * bx, y + to_u * ay + to_v * by
    # THREE CENTIMETRES BESIDE THE SEAM: the middle of a slab lies exactly on it, and its points would not agree which picture they are in.
    own = number + 64 * (np.floor((u + to_u + 3) / TILE).astype(np.int64) % turns)
    chance = [luck(row, own, k) for k in range(6)]
    line, gone, past = floor.at(floor.line, cx, cy), floor.at(floor.gone, cx, cy), floor.at(floor.past - floor.reach, cx, cy)
    here = number > 0
    # HOW SURELY A STONE LIES THERE. One that hardly does has sunk until the earth covers it: a plain yes or no would break up into points of the
    # screen where a stone's own points disagree, because each of them finds the middle a hair's breadth elsewhere.
    # ONE IN TWELVE STAYS where all others are gone, alone on the bare earth.
    holds = 0.62 - 0.27 * chance[2] + np.where(chance[5] < 0.085, 0.55, 0)
    if lay.kind in ("slabs", "kerbs"):
        holds = holds + 0.12
    # A LONG STONE at the torn line lies only where the ground carries its middle; a short one may hang half over.
    sure = np.minimum(np.minimum((line - np.where(chance[0] < 0.5, 1, half * 0.8)) / 5, (18 * chance[1] - 18 - past) / 5), (holds - gone) / 0.035)
    # AND ONE IN SIXTEEN IS SIMPLY GONE, more of them where the ground is soft.
    # (Every limit that depends on the floor is a short ramp, for the same reason: at the limit itself a stone's points would answer differently.)
    sure = np.minimum(sure, ((0.99 if lay.kind == "slabs" else 0.955 - 0.10 * fit(gone, 0.0, 0.5)) - chance[2]) / 0.012)
    sure = np.minimum(sure, (lay.inside(cx, cy) - half * 0.55 - 1) / 4) if lay.inside is not None else sure
    z, gx, gy, open_ = (_read(tile, n, u, v, TILE) for n in ("z", "gx", "gy", "open"))
    # SOME HAVE SUNK, some have tipped, and at the torn edge they lean out.
    near = np.clip(1 - line / 55, 0, 1) ** 1.5 * chance[3]
    soft = fit(gone, 0.05, 0.6)
    sink = np.clip((0.12 + 0.36 * soft - chance[3]) / 0.02, 0, 1) * (1.0 + 3.2 * chance[4]) + 4.0 * near + 9 * (1 - np.clip(sure, 0, 1))
    tipped = np.clip((0.09 + 0.25 * soft - chance[4]) / 0.02, 0, 1)
    tip = (0.05 + 0.19 * tipped) * (0.25 if lay.kind == "slabs" else 1.0)
    e = 14.0
    outx, outy = (floor.at(floor.line, cx - e, cy) - floor.at(floor.line, cx + e, cy)) / (2 * e), (floor.at(floor.line, cx, cy - e) - floor.at(floor.line, cx, cy + e)) / (2 * e)
    tx, ty = tip * (2 * chance[1] - 1) - 0.34 * near * outx, tip * (2 * chance[2] - 1) - 0.34 * near * outy
    z = np.where(here, z - sink + tx * (x - cx) + ty * (y - cy), -99)
    # A TIPPED STONE shows a clean side: it is the pale one among its neighbours.
    tone = (0.62 + 0.52 * chance[0]) * (1 + 0.22 * tipped)
    warm = chance[1][..., None]
    tint = mix(np.array((1.11, 0.99, 0.84), np.float32), np.array((0.95, 0.98, 1.05), np.float32), warm)
    colour = _read(tile, "colour", u, v, TILE) * tone[..., None] * tint
    return z, gx * ax + gy * bx + tx, gx * ay + gy * by + ty, colour, open_, sure


def _soil(floor, soil, x, y):
    """Earth: its picture in two lays of other size and turn (2 reads each: colour, height with slopes)."""
    a = (x, y, EARTH)
    b = (0.83 * x - 0.56 * y + 211, 0.56 * x + 0.83 * y + 97, EARTH * 1.37)
    share = fit(0.5 + 0.5 * np.sin(x / 151 + 1.7 * np.sin(y / 203)) * np.sin(y / 167 + x / 390), 0.35, 0.65)
    za, zb = (_read(soil, "z", *q) for q in (a, b))
    share = fit(share + 0.12 * (zb - za), 0.35, 0.65)
    out = [mix(_read(soil, n, *a), _read(soil, n, *b), share[..., None] if n == "colour" else share) for n in ("colour", "gx", "gy")]
    return mix(za, zb, share), *out


def _near_stones(floor, tile, x, y, lay):
    """`_stones`, worked out only where a stone of this laying can reach. The game does the same: it knows each place's laying and the next one."""
    where = lay.inside(x, y) > -48 if lay.inside is not None else np.ones(np.shape(x), bool)
    out = [np.full(np.shape(x), fill, np.float32) for fill in (-99, 0, 0)] + [np.zeros((*np.shape(x), 3), np.float32)] + [np.zeros(np.shape(x), np.float32) for _ in range(2)]
    if where.any():
        for whole, part in zip(out, _stones(floor, tile, x[where], y[where], lay), strict=True):
            whole[where] = part
    return out


def heights(floor, tile, x, y):
    """Only how high the paving lies, for the small shadows: 3 reads."""
    best = np.full(np.shape(x), JOINT, np.float32)
    for lay in floor.layings:
        best = np.maximum(best, _near_stones(floor, tile, x, y, lay)[0])
    return best


def shade(floor, tile, soil, x, y, shadows=3, side=None):
    """Colour (as light), normal and roughness of the ground at places of the world."""
    dirt, colour, gx, gy = _soil(floor, soil, x, y)
    # EARTH LIES LEVEL WITH THE STONES' FEET, and higher where the paving is long gone.
    gone, past = floor.at(floor.gone, x, y), floor.at(floor.past - floor.reach, x, y)
    bed = JOINT + 3.2 * fit(gone, 0.3, 0.75) + 2.5 * fit(past, -5, 25)
    z = bed + 0.9 * dirt
    rough, open_ = np.full(z.shape, 0.95, np.float32), np.ones(z.shape, np.float32)
    for lay in floor.layings:
        high, sx, sy, stone, free, sure = _near_stones(floor, tile, x, y, lay)
        # A STONE THAT IS NEARLY GONE wears the earth that covers it.
        stone = mix(colour, stone, fit(sure, 0.35, 0.95, 0.1, 1)[..., None])
        on = fit(high - z, -0.35, 0.55)
        # WHERE EARTH MEETS A STONE it lies in the stone's shade and runs up its side.
        beside = np.where(high > -50, fit(high - z, -4.5, 0.3), 0) * (1 - on)
        colour = mix(colour * (1 - 0.62 * beside[..., None]), stone, on[..., None])
        gx, gy, open_ = mix(gx, sx, on), mix(gy, sy, on), mix(open_, free, on)
        rough, z = mix(rough, 0.84, on), np.maximum(z, high)
    lit = np.ones(z.shape, np.float32)
    flat = np.hypot(SUN[0], SUN[1])
    for k in range(shadows):
        # THE SUN'S SMALL SHADOWS: is a neighbour higher than the line to the sun?
        go = (1.6, 3.6, 7.0)[k]
        over = heights(floor, tile, x + SUN[0] / flat * go, y + SUN[1] / flat * go) - (z + go * SUN[2] / flat)
        lit = np.minimum(lit, 1 - 0.72 * fit(over, 0.0, 0.9))
    colour = colour * (lit * (0.35 + 0.65 * open_))[..., None]
    if side is not None:
        # A STEEP PLACE IS ROCK and not ground seen from above: the torn side's picture, laid on from the side. Its depth is the real depth.
        e = 6.0
        hx, hy = ((floor.at(floor.height, x + e * a, y + e * b) - floor.at(floor.height, x - e * a, y - e * b)) / (2 * e) for a, b in ((1, 0), (0, 1)))
        steep = fit(np.hypot(hx, hy), 0.55, 1.05)
        for turned, share in ((False, fit(np.abs(hx) - np.abs(hy), -0.2, 0.2)), (True, fit(np.abs(hy) - np.abs(hx), -0.2, 0.2))):
            u, v = x if turned else y, 95 - floor.at(floor.height, x, y)
            w = steep * share
            # ITS BROKEN EDGE IS SMEARED WITH THE EARTH that came down over it.
            colour = mix(colour, _read(side, "colour", u, v, TILE) * np.array((0.80, 0.69, 0.58)), 0.85 * w[..., None])
            if turned:
                gx = mix(gx, _read(side, "gx", u, v, TILE), w)
            else:
                gy = mix(gy, _read(side, "gx", u, v, TILE), w)
        rough = mix(rough, 0.95, steep)
    n = np.stack((-gx, -gy, np.ones_like(gx)), -1)
    return colour, n / np.linalg.norm(n, axis=-1, keepdims=True), rough


# the edge -------------------------------------------------------------------------------------------------------------------


def outline(floor):
    """The torn line as loops of places, and the level ground cut along it: corners, triangles, loops (numbers of corners, ground on the left)."""
    f = np.where(np.abs(floor.line) < 0.4, 0.4, floor.line)
    high, wide = f.shape
    corners, known, faces, after = [], {}, [], {}

    def point(j, i, which):
        key = (j, i, which)
        if key not in known:
            if which == 0:
                p = (i, j)
            else:
                a, b = f[j, i], f[j, i + 1] if which == 1 else f[j + 1, i]
                t = a / (a - b)
                p = (i + t, j) if which == 1 else (i, j + t)
            known[key] = len(corners)
            corners.append(p)
        return known[key]

    inside = f > 0
    full = inside[:-1, :-1] & inside[1:, :-1] & inside[:-1, 1:] & inside[1:, 1:]
    some = (inside[:-1, :-1] | inside[1:, :-1] | inside[:-1, 1:] | inside[1:, 1:]) & ~full
    # FOUR BY FOUR SQUARES OF LEVEL GROUND ARE ONE: nothing but the edge needs the fine ones.
    taken = np.zeros(full.shape, bool)
    level = (floor.sunk[:-1, :-1] + floor.sunk[1:, 1:] + floor.sunk[1:, :-1] + floor.sunk[:-1, 1:]) == 0
    for j in range(0, full.shape[0] - 3, 4):
        for i in range(0, full.shape[1] - 3, 4):
            cut = np.s_[j : j + 4, i : i + 4]
            if full[cut].all() and level[cut].all():
                taken[cut] = True
                faces.append([point(j, i, 0), point(j, i + 4, 0), point(j + 4, i + 4, 0), point(j + 4, i, 0)])
    for j, i in np.argwhere(full & ~taken):
        faces.append([point(j, i, 0), point(j, i + 1, 0), point(j + 1, i + 1, 0), point(j + 1, i, 0)])
    for j, i in np.argwhere(some):
        ring = [((j, i), (j, i, 1)), ((j, i + 1), (j, i + 1, 2)), ((j + 1, i + 1), (j + 1, i, 1)), ((j + 1, i), (j, i, 2))]
        pieces, now = [], []
        signs = [inside[a] for a, _ in ring]
        if signs in ([True, False, True, False], [False, True, False, True]):
            # TWO CORNERS ACROSS FROM EACH OTHER: two pieces, never a bridge.
            for k in range(4):
                if signs[k]:
                    pieces.append([point(*ring[k - 1][1]), point(*ring[k][0], 0), point(*ring[k][1])])
                    after[pieces[-1][2]] = pieces[-1][0]
        else:
            for k in range(4):
                if signs[k]:
                    now.append(point(*ring[k][0], 0))
                if signs[k] != signs[(k + 1) % 4]:
                    now.append(point(*ring[k][1]))
                    if signs[k]:
                        leave = now[-1]
                    else:
                        enter = now[-1]
            after[leave] = enter
            pieces.append(now)
        faces += pieces
    loops, left = [], set(after)
    while left:
        at = left.pop()
        loop = [at]
        while after.get(loop[-1]) in left:
            loop.append(after[loop[-1]])
            left.discard(loop[-1])
        if len(loop) > 8:
            loops.append(np.array(loop))
    p = np.array(corners, float) * STEP + floor.low
    z = floor.at(floor.height, p[:, 0], p[:, 1])
    return np.c_[p, z], faces, loops


#: How deep each ring of the edge's corners lies, and how far back under the ground it goes.
DEEP = np.array((0, 7, 22, 42, 70, 98, 135, 180, 235, 300, 390, 520, 700.0))
BACK = np.array((0, -2, 5, 13, 15, 3, 9, 24, 40, 66, 110, 190, 320.0))


def curtain(floor, corners, loops):
    """The ground's torn side, hung from the line: corners, four-sided faces, and each corner's place in the rock's picture."""
    out, faces, place, count = [], [], [], 0
    for loop in loops:
        p = corners[loop]
        n = len(p)
        way = np.roll(p, -1, 0)[:, :2] - np.roll(p, 1, 0)[:, :2]
        far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p[:, :2], axis=0, append=p[:1, :2]), axis=1))]
        whole = far[-1]
        # THE PICTURE COMES AGAIN A WHOLE NUMBER OF TIMES round each loop.
        u = far[:n] * max(1, round(whole / TILE)) * TILE / whole
        # A CRACK'S SIDES GO DOWN A METRE and no farther: deeper ones would hang under the ground as thin sheets and show from beside it. A place is in a
        # crack when there is ground again within half a metre of it.
        along = np.mean([np.roll(way, k, 0) for k in range(-2, 3)], 0)
        beyond = np.stack((along[:, 1], -along[:, 0]), 1) / np.maximum(np.linalg.norm(along, axis=1, keepdims=True), 1e-6)
        narrow = np.any([floor.at(floor.line, *(p[:, :2] + beyond * out_).T) > 0 for out_ in (20, 35, 50)], 0).astype(float)
        share = 1 - 0.8 * fit(np.mean([np.roll(narrow, k) for k in range(-6, 7)], 0), 0, 0.6)
        for deep, back in zip(DEEP, BACK, strict=True):
            # THE DEEPER, THE LESS IT KNOWS OF THE LINE'S SMALL TEETH.
            wide = int(1 + deep / 25)
            smooth = np.mean([np.roll(way, k, 0) for k in range(-wide, wide + 1)], 0)
            line = np.mean([np.roll(p[:, :2], k, 0) for k in range(-wide // 2, wide // 2 + 1)], 0) if deep > 30 else p[:, :2]
            inward = np.stack((-smooth[:, 1], smooth[:, 0]), 1)
            inward /= np.maximum(np.linalg.norm(inward, axis=1, keepdims=True), 1e-6)
            # ROUND A TIP OF GROUND the way back is shorter than the tip is round, or the side would fold through itself and stick out as fins.
            a, b = np.roll(inward, wide, 0), np.roll(inward, -wide, 0)
            turn = np.arctan2(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0], (a * b).sum(1))
            arc = (np.roll(far[:n], -wide) - np.roll(far[:n], wide)) % whole
            room = np.where(turn > 0.05, 0.6 * arc / np.maximum(turn, 0.05), 9e9)
            q = np.c_[line, p[:, 2] - deep * share]
            rough = 0.0
            if deep:
                layer = np.floor(deep / 52)
                rough = min(1, deep / 60) * (17 * shards(q * (1, 1, 0.8), 88, 11)[0] + 6 * shards(q, 30, 12)[0] + (18 * noise(np.c_[line, np.full(n, layer * 911)], 210, 9) if deep > 95 else 0))
            out.append(np.c_[q[:, :2] + inward * np.minimum(share * (back * min(1.0, whole / 1500) + rough), room)[:, None] if np.ndim(rough) else q[:, :2], q[:, 2]])
            place.append(np.c_[u, np.full(n, deep)])
        k = np.arange(n)
        for r in range(len(DEEP) - 1):
            a, b = count + r * n, count + (r + 1) * n
            faces.append(np.stack((a + k, b + k, b + (k + 1) % n, a + (k + 1) % n), 1))
        count += n * len(DEEP)
    return np.vstack(out), np.vstack(faces), np.vstack(place)


#: The depth's picture comes again after so many centimetres.
DEPTH = 9000.0


def depth(seed=31):
    """What the bottom of the depth is drawn from: thin veins, the glow round them, where they are bright, and wide clouds that bend the rest as time goes."""
    n = POINTS
    bend = [clouds(n, 6, seed + k, 5, 0.56) for k in (0, 50)]
    u, v = np.meshgrid(np.arange(n) + 0.5, np.arange(n) + 0.5)
    wide = {"a": clouds(n, 6, seed + 100, 6, 0.56)}
    # THE CLOUD IS BENT BY TWO OTHERS, which pulls its level lines out into long torn strands.
    wide = _read(wide, "a", u + bend[0] * 0.11 * n, v + bend[1] * 0.11 * n, n)
    wide = wide / wide.std()
    steep = np.hypot(*slopes(wide, DEPTH / n))
    far = np.abs(wide) / np.maximum(steep, 2e-4)
    open_ = clouds(n, 3, seed + 150, 4, 0.56)
    # A VEIN IS AS WIDE AS THE CLOUD IS LEVEL THERE, between a hand and an arm's length.
    thin = np.clip(1 - np.abs(wide) / 0.10, 0, 1) ** 1.5 * np.clip(1.4 - far / 90, 0, 1)
    return thin, np.clip(1 - np.abs(wide) / 0.60, 0, 1) ** 2, fit(open_ / open_.std(), -0.95, 0.75), 0.5 + 0.2 * clouds(n, 5, seed + 170, 5, 0.6) / clouds(n, 5, seed + 170, 5, 0.6).std()


# what the engine reads ------------------------------------------------------------------------------------------------------

#: How the pictures hold numbers in 0 to 1, for the files, the material and nobody else: (lowest, highest).
HELD = {"slope": (-2.5, 2.5), "height": (-8.5, 7.5), "way": (-36.0, 36.0), "half": (0.0, 51.0), "earth height": (-8.0, 8.0)}


def held(a, kind):
    low, high = HELD[kind]
    return np.clip((a - low) / (high - low), 0, 1)


def pictures(folder):
    """The eight pictures the town's ground is made of, as files for `tools/generate_void_town.py`, and the numbers its words need."""
    import json

    from PIL import Image

    def screen(c):
        return np.where(c <= 0.0031308, 12.92 * c, 1.055 * np.clip(c, 0, 1) ** (1 / 2.4) - 0.055)

    def write(name, *layers):
        a = np.stack([np.broadcast_to(x, layers[0].shape) for x in layers], -1)
        Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)).save(folder / f"void_{name}.png")

    folder.mkdir(parents=True, exist_ok=True)
    made, soil, side = setts(), earth(), rock(band=False)
    c = screen(made["colour"])
    write("paving_colour", c[..., 0], c[..., 1], c[..., 2], made["open"])
    write("paving_shape", held(made["gx"], "slope"), held(made["gy"], "slope"), held(made["z"], "height"))
    # NUMBERS AND NOT A PICTURE: no point of it may be mixed with the next one.
    write("paving_middles", held(made["to_u"], "way"), held(made["to_v"], "way"), made["number"] / 255.0, held(made["half"], "half"))
    c = screen(soil["colour"])
    write("earth_colour", c[..., 0], c[..., 1], c[..., 2])
    write("earth_shape", held(soil["gx"], "slope"), held(soil["gy"], "slope"), held(soil["z"], "earth height"))
    c = screen(side["colour"])
    write("rock_colour", c[..., 0], c[..., 1], c[..., 2])
    write("rock_shape", held(side["gx"], "slope"), held(side["gy"], "slope"), side["rough"])
    write("depth", *depth())
    lowest = {"slope": [round(float(min(made[k].min(), soil[k].min())), 2) for k in ("gx", "gy")], "way": round(float(np.abs(made["to_u"]).max()), 1),
              "half": round(float(made["half"].max()), 1), "height": [round(float(made["z"].min()), 2), round(float(made["z"].max()), 2)], "stones": int(made["number"].max())}
    told = {"tile": TILE, "earth": EARTH, "joint": JOINT, "sides": [round(float(e), 4) for e in made["edge"]], "kinds": KINDS, "kerb": KERB, "depth": DEPTH, "slab": SLAB, "sun": [float(s) for s in SUN],
            "held": HELD, "found": lowest}
    (folder / "void_ground.json").write_text(json.dumps(told, indent=1))
    print("VOID GROUND PICTURES", lowest)


if __name__ == "__main__":
    if len(sys.argv) != 3 or sys.argv[1] != "pictures":
        sys.exit("python void_ground.py pictures <folder>")
    pictures(pathlib.Path(sys.argv[2]))
