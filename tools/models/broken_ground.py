"""Ground that a hammer broke: how deep, how steep, how open to the light, how hot, worked out in centimetres.

    python tools/models/broken_ground.py <folder outside the repository> crater bowl crack_1 crack_2 crack_3

THE STONE BREAKS IN THE ORDER REAL STONE DOES. First the main breaks run outward from the blow. Then what lies between them breaks across,
again and again, and each later break ends at an earlier one; so no two pieces are the same size and nothing looks like a net of cells. Each
piece then sinks and leans by itself, chips fall off its edges, and rubble gathers where it is low.

Nothing here needs Blender or anything downloaded: only numpy, and Pillow to write the pictures. The same name gives the same ground.
What the pictures hold is said at `pictures`.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

#: The picture reaches this much further than the break's own edge, as the game's material expects.
REACH = 1.25

LOOKS = {
    "crater": {"seed": 4, "radius": 500.0, "deep": 85.0, "size": 2048, "main": 8, "wide": 14.0, "crushed": 85.0, "small": 42.0, "large": 230.0,
               "hairs": 55, "rubble": 6500},
}


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise(x, y, size, seed):
    """Smooth noise between -1 and 1 with lumps of about `size` centimetres."""
    rng = np.random.default_rng(seed)
    table = rng.uniform(-1, 1, (256, 256)).astype(np.float32)
    u, v = x / size, y / size
    i, j = np.floor(u).astype(np.int32), np.floor(v).astype(np.int32)
    a, b = u - i, v - j
    a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
    i, j, k, m = i & 255, j & 255, (i + 1) & 255, (j + 1) & 255
    return (table[j, i] * (1 - a) + table[j, k] * a) * (1 - b) + (table[m, i] * (1 - a) + table[m, k] * a) * b


def rough(x, y, size, seed, layers=4):
    """Noise on noise: between about -1 and 1."""
    total, whole, share = 0.0, 0.0, 1.0
    for k in range(layers):
        total, whole = total + share * noise(x + 37.0 * k, y - 91.0 * k, size / 2.1**k, seed + k), whole + share
        share *= 0.55
    return total / whole * 1.6


def facets(x, y, size, seed):
    """Flat broken faces about `size` wide that lean any way: how high, between about -1 and 1, and how far to the next face."""
    rng = np.random.default_rng(seed)
    table = rng.random((128, 128, 2)).astype(np.float32)
    lean = rng.uniform(-1, 1, (128, 128, 3)).astype(np.float32)
    u, v = x / size, y / size
    i, j = np.floor(u).astype(np.int32), np.floor(v).astype(np.int32)
    first, second = np.full(x.shape, 9.0, np.float32), np.full(x.shape, 9.0, np.float32)
    face = np.zeros(x.shape, np.float32)
    for a in (-1, 0, 1):
        for b in (-1, 0, 1):
            p, q = (i + a) & 127, (j + b) & 127
            dx, dy = u - (i + a) - table[q, p, 0], v - (j + b) - table[q, p, 1]
            far = np.hypot(dx, dy)
            near = far < first
            second = np.where(near, first, np.minimum(second, far))
            face = np.where(near, 0.5 * lean[q, p, 0] + 0.9 * (lean[q, p, 1] * dx + lean[q, p, 2] * dy), face)
            first = np.where(near, far, first)
    return face, (second - first) * size * 0.5


def jag(rng, long, piece, throw):
    """A line that goes straight and turns sharply: answers how far it lies aside at a distance along it, and how steep it is there."""
    at, aside = [-long], [0.0]
    while at[-1] < long:
        at.append(at[-1] + piece * rng.uniform(0.35, 1.7))
        aside.append(throw * rng.uniform(-1, 1))
    fine_at = np.arange(-long, long, piece * 0.13)
    fine = rng.uniform(-1, 1, len(fine_at)) * throw * 0.10
    at, aside = np.array(at), np.array(aside)

    def line(s):
        there = np.interp(s, at, aside) + np.interp(s, fine_at, fine)
        k = np.clip(np.searchsorted(at, s) - 1, 0, len(at) - 2)
        return there, 1 / np.sqrt(1 + ((aside[k + 1] - aside[k]) / (at[k + 1] - at[k])) ** 2)

    return line


class Ground:
    """One break. `down` is how many centimetres each point lies below the floor."""

    def __init__(self, seed, radius, deep, size, main, wide, crushed, small, large, hairs, rubble):
        self.rng = np.random.default_rng(seed)
        self.seed, self.radius, self.deep, self.size = seed, radius, deep, size
        line = ((np.arange(size) + 0.5) / size * 2 - 1).astype(np.float32) * REACH * radius
        self.step = 2 * REACH * radius / size
        self.x, self.y = np.meshgrid(line, line)
        self.out = np.hypot(self.x, self.y)
        #: How far a point lies inside a gap, in cm: nought at the gap's edge, below it on the stone.
        self.into = np.full(self.x.shape, -1e3, np.float32)
        self.half = np.ones(self.x.shape, np.float32)
        self.piece = np.zeros(self.x.shape, np.int32)
        self.main_breaks(main, wide)
        self.rim()
        self.cross_breaks(crushed, small, large, wide)
        self.sink(crushed)
        self.wear(hairs)
        self.scatter(rubble)

    def gap(self, where, far, half):
        """A break runs through these points: `far` from its line, `half` its half width there."""
        into, wide = self.into.ravel(), self.half.ravel()
        half = np.broadcast_to(np.asarray(half, np.float32), far.shape)
        more = half - far > into[where]
        into[where] = np.where(more, half - far, into[where])
        wide[where] = np.where(more, half, wide[where])

    def main_breaks(self, count, wide):
        """From the blow outward, wide in the middle and as thin as a hair at the end, each of its own length."""
        turn = np.arctan2(self.y, self.x)
        starts = np.sort((np.arange(count) + self.rng.uniform(-0.3, 0.3, count)) / count * 2 * np.pi - np.pi)
        everywhere = np.arange(self.x.size)
        sector = np.zeros(self.x.shape, np.int32)
        for start in starts:
            line = jag(self.rng, self.radius * 1.6, self.radius * 0.13, self.radius * 0.05)
            aside, flat = line(self.out)
            beside = ((turn - start + np.pi) % (2 * np.pi) - np.pi) * self.out - aside * smooth(0, 0.25 * self.radius, self.out)
            long = self.radius * self.rng.uniform(0.92, 1.2)
            half = wide * self.rng.uniform(0.6, 1.15) * np.clip(1 - self.out / long, 0, 1) ** 0.8 + 0.35 * (self.out < long) - 0.4 * (self.out >= long)
            half = half * (0.75 + 0.4 * noise(self.out, self.out * 0, 40, int(1e3 * (start + 4))))
            near = np.abs(beside) * flat < 60
            self.gap(everywhere[near.ravel()], (np.abs(beside) * flat)[near], half[near])
            sector += beside > 0
            sector -= (turn - start + np.pi) % (2 * np.pi) - np.pi > 0
            sector += turn > start
        self.piece = (sector % count).astype(np.int32)

    def rim(self):
        """The edge of the pit: straight pieces with sharp turns, near the circle, and a jump at every main break."""
        x, y, out = self.x.ravel(), self.y.ravel(), self.out.ravel()
        self.inside, self.beyond = [], []
        for k in np.unique(self.piece):
            where = np.nonzero(self.piece.ravel() == k)[0]
            base = self.radius * self.rng.uniform(0.82, 0.96)
            line = jag(self.rng, 4.2 * self.radius, 0.21 * self.radius, 0.085 * self.radius)
            aside, flat = line(np.arctan2(y[where], x[where]) * self.radius)
            beside = out[where] - base - aside
            self.gap(where, np.abs(beside) * flat, 1.2)
            self.inside.append(where[beside <= 0])
            self.beyond.append(where[beside > 0])

    def cross_breaks(self, crushed, small, large, wide):
        """What lies between the main breaks breaks across, each time across its longer side, until it is small enough for its place."""
        waiting = [(where, True) for where in self.inside] + [(where, False) for where in self.beyond]
        x, y, out = self.x.ravel(), self.y.ravel(), self.out.ravel()
        done = []
        while waiting:
            where, sinks = waiting.pop()
            if len(where) < 12:
                done.append((where, sinks))
                continue
            # A SAMPLE is enough to find its middle and its longer side.
            some = where[:: max(1, len(where) // 3000)]
            px, py = x[some], y[some]
            middle = np.array((px.mean(), py.mean()))
            size = np.sqrt(len(where)) * self.step
            far = np.hypot(*middle)
            wanted = 13 + (small - 13) * smooth(0.35 * crushed, 1.3 * crushed, far) + (large - small) * smooth(1.0 * crushed, 1.05 * self.radius, far) ** 1.1
            if not sinks:
                wanted = 0.85 * self.radius
            if size < wanted * self.rng.uniform(0.62, 1.6):
                done.append((where, sinks))
                continue
            spread = np.cov(np.stack((px, py)))
            _, ways = np.linalg.eigh(spread)
            angle = np.arctan2(ways[1, 1], ways[0, 1]) + np.radians(self.rng.normal(0, 24))
            across = np.array((np.cos(angle), np.sin(angle)))
            along = np.array((-across[1], across[0]))
            start = middle + across * size * self.rng.uniform(-0.26, 0.26)
            line = jag(self.rng, 5 * size + 50, max(size * 0.38, 5), max(size * 0.075, 0.8))
            dx, dy = x[where] - start[0], y[where] - start[1]
            aside, flat = line(dx * along[0] + dy * along[1])
            beside = dx * across[0] + dy * across[1] - aside
            half = self.rng.choice((0.25, 0.7, 1.6, 3.4), p=(0.34, 0.33, 0.22, 0.11)) * np.clip(1.25 - out[where] / self.radius, 0.0, 1) * wide / 11
            half = np.where(out[where] > self.radius * 1.12, -0.5, half)
            self.gap(where, np.abs(beside) * flat, half)
            waiting += [(where[beside > 0], sinks), (where[beside <= 0], sinks)]
        flat = self.piece.ravel()
        for k, (where, _) in enumerate(done):
            flat[where] = k
        self.pieces = done

    def sink(self, crushed):
        """Each piece goes down by its place in the bowl and leans by itself. The edge of the pit is the edge of those that sank."""
        x, y = self.x.ravel(), self.y.ravel()
        down, sank, self.own = (np.zeros(x.size, np.float32) for _ in range(3))
        for where, sinks in self.pieces:
            if not len(where):
                continue
            middle = np.array((x[where].mean(), y[where].mean()))
            far = np.hypot(*middle)
            size = np.sqrt(len(where)) * self.step
            self.own[where] = self.rng.uniform(-1, 1)
            if not sinks:
                continue
            share = far / self.radius
            bowl = self.deep * (0.66 * (1 - share**1.7) + 0.14) + self.rng.uniform(-0.12, 0.12) * self.deep * min(1.0, size / 50)
            # THE BOWL'S OWN SLOPE leans it inward, and it leans some way of its own by 4 to 15 degrees.
            inward = 0.62 * self.deep * 1.8 * share**0.8 / self.radius * self.rng.uniform(0.3, 1.5)
            way, steep = self.rng.uniform(0, 2 * np.pi), np.tan(np.radians(self.rng.uniform(4, 15))) * min(1.0, 120 / size)
            slope = -middle / max(far, 1) * inward + np.array((np.cos(way), np.sin(way))) * steep
            here = bowl + (x[where] - middle[0]) * slope[0] + (y[where] - middle[1]) * slope[1]
            # NOTHING OF IT STANDS ABOVE THE FLOOR: the picture cannot show that. The slabs that do are models of their own.
            here += max(0.0, 2.0 - here.min())
            down[where], sank[where] = here, 1
        self.down, self.sank, self.own = down.reshape(self.x.shape), sank.reshape(self.x.shape), self.own.reshape(self.x.shape)

    def wear(self, hairs):
        """Chips off the edges, the depth of the gaps with ledges in their walls, hair cracks, and the grain of stone."""
        x, y, seed = self.x, self.y, self.seed * 100
        face, _ = facets(x + 2 * noise(x, y, 9, seed), y + 2 * noise(x, y, 9, seed + 1), 7.5, seed + 2)
        big, _ = facets(x, y, 19, seed + 3)
        self.torn = 0.6 * face + 0.6 * big + 0.5 * noise(x, y, 3.1, seed + 12)
        broken = np.maximum(self.sank, smooth(-0.2, 0.5, self.into))
        self.into = self.into + (1.1 * face + 0.35 * noise(x, y, 1.7, seed + 4)) * smooth(-0.8, 0.6, self.half)
        # CHIPS of 3 to 15 cm, here and there along an edge and not all along it.
        reach = np.clip(13 * rough(x, y, 30, seed + 5) - 1.5, 0, 13) * smooth(0.0, 1.2, self.half) * (0.35 + 0.65 * self.sank)
        chip = np.clip(reach + self.into, 0, None) * (self.into < 0)
        fallen = np.clip(0.42 * chip + 1.5 * big * smooth(0, 3, chip) + 0.8 * face * smooth(0, 2, chip), 0, None)
        self.fresh = smooth(0.2, 1.5, fallen)
        # A GAP'S WALL falls at once, stops at a ledge or two, and falls again to a bottom of rubble.
        far = np.clip(self.into, 0, None)
        ledge = 2.0 + 2.5 * rough(x, y, 45, seed + 7)
        drop = (0.30 + 0.35 * smooth(ledge, ledge + 0.9, far) + 0.35 * smooth(ledge * 2.3 + 1, ledge * 2.3 + 2.2, far)) * smooth(-0.15, 0.75, self.into)
        hollow = np.minimum(self.half * 4.2 + 3.0, 0.52 * self.deep) * (0.8 + 0.25 * rough(x, y, 60, seed + 8))
        grain = 0.10 * rough(x, y, 2.4, seed + 9, 3) + 0.22 * np.minimum(rough(x, y, 13, seed + 10), 0)
        torn = 1.3 * face + 0.7 * rough(x, y, 6, seed + 11) + 1.2 * big
        self.down = self.down + fallen + drop * hollow + broken * grain * (1 - self.fresh) + (0.35 * torn * self.fresh + torn * smooth(0, 1, self.into)) * broken
        self.walls(face, big)
        self.hair = np.zeros(x.shape, np.float32)
        for _ in range(hairs):
            self.hair_crack()
        self.down = np.maximum(self.down + self.hair * 3.2, 0)

    def walls(self, face, big):
        """NO WALL FALLS STRAIGHT DOWN: a picture of heights shows stripes there. Stone juts out below its edge, more here and less there,
        in steps where its layers end."""
        x, y, seed = self.x, self.y, self.seed * 100
        fall = 2.4 * np.exp(0.75 * face + 0.5 * big + 0.5 * noise(x, y, 5, seed + 20)) * self.step
        before = self.down.copy()
        for turn in range(round(26 / self.step)):
            ways = ((1, 0), (-1, 0), (0, 1), (0, -1)) if turn % 2 else ((1, 1), (-1, 1), (1, -1), (-1, -1))
            for u, v in ways:
                self.down = np.minimum(self.down, np.roll(self.down, (v, u), (0, 1)) + fall * (1.0 if turn % 2 else 1.41))
        self.wall = smooth(0.4, 3.0, before - self.down)
        self.down += self.wall * (1.2 * face + 1.4 * big + 0.5 * noise(x, y, 2.2, seed + 21))
        layer = 6.5 + 2.0 * noise(x, y, 90, seed + 22)
        self.down += self.wall * 0.16 * layer * np.sin(2 * np.pi * self.down / layer)
        self.down = np.maximum(self.down, 0)

    def hair_crack(self):
        """A crack less than a centimetre wide that begins at an edge and ends inside a slab."""
        while True:
            u, v = self.rng.integers(self.size, size=2)
            if -1.5 < self.into[v, u] < 0 and 0.3 < self.out[v, u] / self.radius < 1.05:
                break
        at = np.array((self.x[v, u], self.y[v, u]))
        way = np.arctan2(at[1], at[0]) + self.rng.normal(0, 0.75)
        long = self.radius * self.rng.uniform(0.06, 0.22)
        side = np.array((-np.sin(way), np.cos(way)))
        ahead = np.array((np.cos(way), np.sin(way)))
        low = [int(np.clip((min(at[k], (at + ahead * long)[k]) - 25 + REACH * self.radius) / self.step, 0, self.size - 1)) for k in (0, 1)]
        high = [int(np.clip((max(at[k], (at + ahead * long)[k]) + 25 + REACH * self.radius) / self.step, 1, self.size)) for k in (0, 1)]
        box = np.s_[low[1] : high[1], low[0] : high[0]]
        dx, dy = self.x[box] - at[0], self.y[box] - at[1]
        s = dx * ahead[0] + dy * ahead[1]
        aside, flat = jag(self.rng, long + 60, 14, 3.2)(s)
        line = np.abs(dx * side[0] + dy * side[1] - aside) * flat
        half = 0.75 * np.clip(1 - s / long, 0, 1) * (s > 0) + 0.25
        self.hair[box] = np.maximum(self.hair[box], np.clip((half - line) / 0.6 + 0.5, 0, 1) * ((s > 0) & (s < long)))

    def scatter(self, count):
        """Rubble: broken bits with flat sides, very many small ones and few large, where the ground is low, crushed or below a wall."""
        self.loose = np.zeros(self.x.shape, np.float32)
        if not count:
            return
        coarse = max(1, self.size // 512)
        part = self.down[::coarse, ::coarse]
        wall = blurred(part, max(1, round(22 / self.step / coarse)))
        low = np.clip((part - wall) / 7, 0, 1.6) ** 1.5
        weight = (0.05 + low + 1.1 * smooth(0.34, 0.08, self.out[::coarse, ::coarse] / self.radius)) * (part > 5) * (0.5 + 0.5 * rough(self.x, self.y, 120, 5)[::coarse, ::coarse]).clip(0.1)
        chance = (weight / weight.sum()).ravel()
        sizes = np.sort(np.clip(2.0 * (self.rng.random(count) + 1e-4) ** (-1 / 2.1), 2.0, 15))
        for size, spot in zip(sizes, self.rng.choice(chance.size, count, p=chance), strict=True):
            v, u = divmod(int(spot), part.shape[1])
            self.stone((v * coarse + self.rng.integers(coarse), u * coarse + self.rng.integers(coarse)), size)
        self.down = np.maximum(self.down, 0)

    def stone(self, at, size):
        """One bit of stone pressed into the picture: what is left between a few flat faces."""
        reach = int(size * 1.7 / self.step) + 2
        box = np.s_[max(at[0] - reach, 0) : at[0] + reach + 1, max(at[1] - reach, 0) : at[1] + reach + 1]
        dx, dy = self.x[box] - self.x[at], self.y[box] - self.y[at]
        high = size * self.rng.uniform(0.45, 0.85) + dx * self.rng.normal(0, 0.22) + dy * self.rng.normal(0, 0.22)
        turn, count = self.rng.uniform(0, 2 * np.pi), self.rng.integers(4, 7)
        long = self.rng.uniform(0.65, 1.0)
        for k in range(count):
            a = turn + (k + self.rng.uniform(-0.3, 0.3)) * 2 * np.pi / count
            far = size * self.rng.uniform(0.6, 1.0) * (long + (1 - long) * np.cos(a - turn) ** 2)
            high = np.minimum(high, (far - dx * np.cos(a) - dy * np.sin(a)) * self.rng.uniform(1.0, 3.2))
        a = self.rng.uniform(0, 2 * np.pi)
        high = np.minimum(high, size * self.rng.uniform(0.5, 0.8) - 0.6 * (dx * np.cos(a) + dy * np.sin(a)))
        # ITS FACES ARE BROKEN STONE and not cut: the ground's own small facets go over it.
        high = np.where(high > 0, high + size * 0.16 * self.torn[box] * smooth(3, 8, size), high)
        top = self.down[at] + 0.12 * size - high
        there = (high > 0) & (top < self.down[box])
        self.down[box] = np.where(there, top, self.down[box])
        self.loose[box] = np.where(there, self.rng.uniform(0.35, 1.0), self.loose[box])

    # what the pictures need --------------------------------------------------------------------------------------------

    def light(self, ways=12, reach=70.0):
        """How open each point is to the sky: how high the ground stands round it, looked for in `ways` directions."""
        total = np.zeros(self.down.shape, np.float32)
        steps = np.unique(np.maximum(1, np.round(np.geomspace(1, reach / self.step, 9)))).astype(int)
        for k in range(ways):
            a = 2 * np.pi * k / ways
            above = np.zeros(self.down.shape, np.float32)
            for s in steps:
                u, v = round(s * np.cos(a)), round(s * np.sin(a))
                far = max(np.hypot(u, v), 1) * self.step
                above = np.maximum(above, (self.down - np.roll(self.down, (-v, -u), (0, 1))) / far)
            total += 1 / (1 + above**2)
        return total / ways


def blurred(a, r):
    """The mean over a square of 2r+1 points, by sums."""
    for axis in (0, 1):
        pad = [(r + 1, r) if k == axis else (0, 0) for k in (0, 1)]
        total = np.cumsum(np.pad(a.astype(np.float64), pad, mode="edge"), axis)
        n = a.shape[axis]
        a = (np.take(total, np.arange(2 * r + 1, 2 * r + 1 + n), axis) - np.take(total, np.arange(n), axis)) / (2 * r + 1)
    return a.astype(np.float32)


def main(arguments):
    folder = pathlib.Path(arguments[0])
    folder.mkdir(parents=True, exist_ok=True)
    for name in arguments[1:]:
        ground = Ground(**LOOKS[name])
        np.savez(folder / f"{name}.npz", down=ground.down, own=ground.own, sank=ground.sank, fresh=ground.fresh, loose=ground.loose, light=ground.light(),
                 into=ground.into, wall=ground.wall, radius=ground.radius)
        print(name, "pieces", len(ground.pieces), "deepest", round(float(ground.down.max()), 1), "cm")


if __name__ == "__main__":
    main(sys.argv[1:])
