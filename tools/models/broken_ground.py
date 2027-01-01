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

#: `radius` is what is hit, in cm: only hair cracks go further. `deep` is what 1 in the height picture means, about the deepest place.
#: `main` breaks run outward, `wide` cm in half at their widest and as long as `long` says, in radii. Pieces are `small` where the hammer
#: hit and `large` at the edge. Without a `pit` the ground only cracks and settles.
LOOKS = {
    "crater": {"seed": 4, "radius": 500.0, "deep": 80.0, "size": 2048, "main": 8, "long": (0.88, 1.10), "wide": 14.0, "crushed": 85.0,
               "small": 42.0, "large": 230.0, "hairs": 45, "rubble": 6000, "forks": 5, "pit": True},
    "bowl": {"seed": 11, "radius": 1200.0, "deep": 110.0, "size": 2048, "main": 9, "long": (0.90, 1.10), "wide": 22.0, "crushed": 170.0,
             "small": 48.0, "large": 380.0, "hairs": 60, "rubble": 15000, "forks": 8, "pit": True},
}
for _k, _main in enumerate((5, 4, 6)):
    LOOKS[f"crack_{_k + 1}"] = {"seed": 31 + _k, "radius": 200.0, "deep": 60.0, "size": 1024, "main": _main, "long": (0.55, 1.03), "wide": 17.0,
                                "crushed": 34.0, "small": 26.0, "large": 120.0, "hairs": 16, "rubble": 700, "forks": 5, "pit": False}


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

    def __init__(self, seed, radius, deep, size, main, long, wide, crushed, small, large, hairs, rubble, forks, pit):
        self.rng = np.random.default_rng(seed)
        self.seed, self.radius, self.deep, self.size, self.pit = seed, radius, deep, size, pit
        line = ((np.arange(size) + 0.5) / size * 2 - 1).astype(np.float32) * REACH * radius
        self.step = 2 * REACH * radius / size
        self.x, self.y = np.meshgrid(line, line)
        self.out = np.hypot(self.x, self.y)
        #: How far a point lies inside a gap, in cm: nought at the gap's edge, below it on the stone.
        self.into = np.full(self.x.shape, -1e3, np.float32)
        self.half = np.ones(self.x.shape, np.float32)
        self.piece = np.zeros(self.x.shape, np.int32)
        self.main_breaks(main, long, wide)
        self.forks(forks)
        self.main_into = self.into.copy()
        self.rim(pit)
        self.cross_breaks(crushed, small, large, wide)
        (self.sink if pit else self.settle)()
        self.wear(hairs)
        self.scatter(rubble)

    def gap(self, where, far, half):
        """A break runs through these points: `far` from its line, `half` its half width there."""
        into, wide = self.into.ravel(), self.half.ravel()
        half = np.broadcast_to(np.asarray(half, np.float32), far.shape)
        more = half - far > into[where]
        into[where] = np.where(more, half - far, into[where])
        wide[where] = np.where(more, half, wide[where])

    def main_breaks(self, count, longs, wide):
        """From the blow outward, wide in the middle and as thin as a hair at the end, each of its own length."""
        turn = np.arctan2(self.y, self.x)
        starts = np.sort((np.arange(count) + self.rng.uniform(-0.3, 0.3, count)) / count * 2 * np.pi - np.pi)
        everywhere = np.arange(self.x.size)
        sector = np.zeros(self.x.shape, np.int32)
        # EVERY LENGTH IS CLEARLY ANOTHER, and long and short ones stand beside each other.
        shares = self.rng.permutation(np.linspace(*longs, count))
        self.breaks = []
        for start, share in zip(starts, shares, strict=True):
            line = jag(self.rng, self.radius * 1.6, self.radius * 0.13, self.radius * 0.05)
            aside, flat = line(self.out)
            beside = ((turn - start + np.pi) % (2 * np.pi) - np.pi) * self.out - aside * smooth(0, 0.25 * self.radius, self.out)
            long = self.radius * share
            self.breaks.append((start, line, long))
            half = wide * self.rng.uniform(0.6, 1.15) * np.clip(1 - self.out / long, 0, 1) ** 0.8 + 0.35 * (self.out < long) - 3.0 * (self.out >= long)
            half = half * (0.75 + 0.4 * noise(self.out, self.out * 0, 40, int(1e3 * (start + 4))))
            # OUTSIDE WHAT THE BLOW STRIKES it is a hair: what is drawn is what is hit.
            half = np.where(self.out > self.radius, np.minimum(half, 0.8), half)
            near = np.abs(beside) * flat < 60
            self.gap(everywhere[near.ravel()], (np.abs(beside) * flat)[near], half[near])
            sector += beside > 0
            sector -= (turn - start + np.pi) % (2 * np.pi) - np.pi > 0
            # A BREAK A LITTLE BEFORE MINUS HALF A TURN lies a little before half a turn: counted where it is, or the parts are cut along a level line.
            sector += 1 + (turn > start + 2 * np.pi) if start < -np.pi else turn > start
        self.piece = (sector % count).astype(np.int32)

    def forks(self, count):
        """A main break splits here and there: a thinner arm leaves it at 25 to 50 degrees and ends in the stone."""
        for _ in range(count):
            start, line, long = self.breaks[self.rng.integers(len(self.breaks))]
            far = long * self.rng.uniform(0.25, 0.7)
            way = start + float(line(np.array([far]))[0][0]) / far
            at = far * np.array((np.cos(way), np.sin(way)))
            way += np.radians(self.rng.uniform(25, 50)) * self.rng.choice((-1, 1))
            reach = min(self.radius * self.rng.uniform(0.15, 0.36), self.radius * 1.02 - far)
            dx, dy = self.x - at[0], self.y - at[1]
            s = dx * np.cos(way) + dy * np.sin(way)
            aside, flat = jag(self.rng, reach * 1.5, self.radius * 0.07, self.radius * 0.022)(s)
            line_ = np.abs(dy * np.cos(way) - dx * np.sin(way) - aside * smooth(0, 0.05 * self.radius, s)) * flat
            here = (s > 0) & (s < reach) & (line_ < 40)
            wide = 0.45 * self.half[np.unravel_index(np.argmin(np.hypot(dx, dy)), dx.shape)]
            self.gap(np.nonzero(here.ravel())[0], line_[here], (wide * (1 - s / reach).clip(0) ** 0.7 + 0.25)[here])

    def rim(self, pit):
        """The edge of the pit: straight pieces with sharp turns, near the circle, and a jump at every main break.

        In three of the parts between two main breaks the pit ends earlier, and slabs that only cracked and settled lie outside it.
        """
        x, y, out = self.x.ravel(), self.y.ravel(), self.out.ravel()
        parts = np.unique(self.piece)
        self.inside, self.beyond, self.around = [], [], []
        self.edge = np.full(x.size, 1e6, np.float32)
        self.held = np.zeros(x.size, np.float32)
        if not pit:
            self.inside = [np.nonzero(self.piece.ravel() == k)[0] for k in parts]
            return
        early = set(self.rng.choice(len(parts), 3, replace=False))
        for n, k in enumerate(parts):
            where = np.nonzero(self.piece.ravel() == k)[0]
            base = self.radius * (self.rng.uniform(0.66, 0.74) if n in early else self.rng.uniform(0.91, 0.96))
            line = jag(self.rng, 4.2 * self.radius, 0.21 * self.radius, 0.05 * self.radius)
            # THE ANGLE JUMPS from half a turn to minus half a turn on the left; the part that lies across it needs one that goes on, or its edge jumps too.
            turn = np.arctan2(y[where], x[where])
            if turn.max() > 2.6 and turn.min() < -2.6:
                turn = np.where(turn < 0, turn + 2 * np.pi, turn)
            aside, flat = line(turn * self.radius)
            beside = out[where] - base - aside
            # NO LINE ALL ROUND: along about half of the edge the stone still hangs together.
            whole = smooth(-0.35, -0.1, noise(x[where], y[where], 0.3 * self.radius, self.seed * 100 + 61))
            self.gap(where, np.abs(beside) * flat, 1.2 - 2.4 * whole)
            self.inside.append(where[beside <= 0])
            self.edge[where] = base + aside
            outer, turn = where[beside > 0], turn[beside > 0]
            if n in early:
                line = jag(self.rng, 4.2 * self.radius, 0.17 * self.radius, 0.06 * self.radius)
                aside, flat = line(turn * self.radius)
                beside = out[outer] - 0.96 * self.radius - aside
                # HERE AND THERE A SLAB STILL HANGS ON THE FLOOR, without a crack: one line all round is a drawn ring.
                hangs = smooth(-0.4, -0.1, noise(x[outer], y[outer], 0.34 * self.radius, self.seed * 100 + 60))
                self.held[outer] = hangs * smooth(-0.22 * self.radius, 0, beside)
                self.gap(outer, np.abs(beside) * flat, 1.1 - 2.2 * hangs)
                self.around.append(outer[beside <= 0])
                outer = outer[beside > 0]
            self.beyond.append(outer)

    def cross_breaks(self, crushed, small, large, wide):
        """What lies between the main breaks breaks across, each time across its longer side, until it is small enough for its place."""
        done = []
        waiting = [(w, 2) for w in self.inside] + [(w, 1) for w in self.around]
        done += [(w, 0) for w in self.beyond]
        x, y, out = self.x.ravel(), self.y.ravel(), self.out.ravel()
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
            if sinks == 1:
                wanted = 0.42 * self.radius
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
            half = np.where(out[where] > self.radius, -0.5, half)
            if not self.pit:
                # NO SHEETS WITH A LINE ALL ROUND THEM: away from the blow such a break shows only here and there, and is wider where it does.
                shown = smooth(-0.1, 0.2, noise(x[where], y[where], 0.16 * self.radius, self.seed * 100 + 62) + 0.5 - 1.1 * out[where] / self.radius)
                half = half * (0.7 + 1.2 * shown) - 2.2 * (1 - shown)
            self.gap(where, np.abs(beside) * flat, half)
            waiting += [(where[beside > 0], sinks), (where[beside <= 0], sinks)]
        flat = self.piece.ravel()
        for k, (where, _) in enumerate(done):
            flat[where] = k
        self.pieces = done

    def lay(self, where, plane, sank=1.0):
        """One slab lies as deep as `plane` says, and never above the floor: the picture cannot show that."""
        self.down[where], self.sank[where] = plane + max(0.0, 1.0 - plane.min()), sank
        self.own[where] = self.rng.uniform(-1, 1)

    def slabs(self):
        """Every piece with its points, how it broke, its middle, how far that is from the blow, and its size."""
        self.down, self.sank, self.own, self.order = (np.zeros(self.x.size, np.float32) for _ in range(4))
        for where, sinks in self.pieces:
            if len(where):
                px, py = self.x.ravel()[where], self.y.ravel()[where]
                middle = np.array((px.mean(), py.mean()))
                self.order[where] = np.clip(np.hypot(*middle) / self.radius + (self.rng.uniform(-0.06, 0.06) if sinks else 1), 0, 1)
                yield where, sinks, px - middle[0], py - middle[1], middle, float(np.hypot(*middle)), np.sqrt(len(where)) * self.step
        shape = self.x.shape
        self.down, self.sank, self.own, self.order = (a.reshape(shape) for a in (self.down, self.sank, self.own, self.order))

    def sink(self):
        """Each piece goes down by its place in the bowl and leans by itself, by 4 to 15 degrees.

        ABOUT HALF OF THE RIM HAS NO WALL: there the outermost slab begins at the floor and dips inward. Where a wall stays it is 5 to 45 cm high.
        """
        self.high = np.zeros(self.x.size, np.float32)
        out = self.out.ravel()
        # THE RIM COMES APART: the further out a slab lies, the likelier it is still the old floor, with only cracks round it. By numbers of its
        # own, so that nothing else of the ground changes.
        lot = np.random.default_rng(self.seed + 500)
        for where, sinks, dx, dy, middle, far, size in self.slabs():
            if not sinks:
                continue
            if sinks == 1:
                way = self.rng.uniform(0, 2 * np.pi)
                self.lay(where, self.rng.uniform(1.0, 3.0) + (dx * np.cos(way) + dy * np.sin(way)) * 0.012, 0.0)
                self.down[where] *= 1 - self.held[where]
                continue
            share, inward = far / self.radius, -middle / max(far, 1)
            if lot.random() < 0.62 * smooth(0.52, 0.86, share):
                way = lot.uniform(0, 2 * np.pi)
                # AT THE FLOOR'S OWN HEIGHT and not a centimetre lower, or the picture replaces it.
                self.down[where] = np.clip((dx * np.cos(way) + dy * np.sin(way)) * 0.006 - 0.3, 0, 0.18)
                continue
            bowl = self.deep * (0.62 * (1 - share**1.7) + 0.14) + self.rng.uniform(-0.12, 0.12) * self.deep * min(1.0, size / 50)
            dip = dx * inward[0] + dy * inward[1]
            way, steep = self.rng.uniform(0, 2 * np.pi), np.tan(np.radians(self.rng.uniform(4, 15))) * min(1.0, 120 / size)
            to_edge = self.edge[where] - out[where]
            if to_edge.min() < 4 * self.step and share > 0.45:
                outer = dip.min()
                if self.rng.random() < 0.65:
                    # THE FLOOR BENDS DOWN: its outer side stays where it was.
                    here = np.maximum(dip - outer, 0) * min(bowl * 1.25 / max(dip.max() - outer, 1), 0.42) + 0.4
                else:
                    wall = self.rng.uniform(5, 45)
                    here = wall + (dip - outer) * self.rng.uniform(0.02, 0.2) + 0.5 * steep * (dx * np.cos(way) + dy * np.sin(way))
                    self.high[where] = wall
            else:
                lean = 0.62 * self.deep * 1.7 * share**0.7 / self.radius * self.rng.uniform(0.3, 1.5)
                here = bowl + dip * lean + (dx * np.cos(way) + dy * np.sin(way)) * steep
            self.lay(where, here)
        self.high = self.high.reshape(self.x.shape)

    def settle(self):
        """No pit: near the blow the pieces sank a few centimetres and lean toward the cracks."""
        self.high = np.zeros(self.x.shape, np.float32)
        lot, tilted = np.random.default_rng(self.seed + 500), 0
        for where, _, dx, dy, middle, far, size in self.slabs():
            share, inward = far / self.radius, -middle / max(far, 1)
            if share > 0.24:
                # THE OLD FLOOR STAYS WHOLE BETWEEN THE CRACKS; only two plates really tilt, their far side level with the floor.
                if tilted < 2 and 0.15 * self.radius < size < 0.42 * self.radius and share < 0.6 and lot.random() < 0.6:
                    tilted += 1
                    dip = dx * inward[0] + dy * inward[1]
                    self.lay(where, (dip - dip.min()) * lot.uniform(0.2, 0.3), 1.0)
                continue
            strong = smooth(0.85, 0.12, share)
            if strong < 0.03:
                continue
            here = strong * self.rng.uniform(3, 20) + (dx * inward[0] + dy * inward[1]) * strong * self.rng.uniform(0.05, 0.34)
            # THE OUTER SLABS GO ON INTO THE WHOLE FLOOR, so they come up to it before the radius ends.
            rise = smooth(1.0, 0.75, self.out.ravel()[where] / self.radius)
            self.lay(where, np.maximum(here, 0) * rise, float(strong > 0.25))
            self.down[where] = np.maximum(here, 0) * rise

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
        hollow = np.minimum(self.half * (4.2 if self.pit else 5.5) + 3.0, (0.5 if self.high.any() else 0.8) * self.deep) * (0.8 + 0.25 * rough(x, y, 60, seed + 8))
        grain = 0.10 * rough(x, y, 2.4, seed + 9, 3) + 0.22 * np.minimum(rough(x, y, 13, seed + 10), 0)
        torn = 1.3 * face + 0.7 * rough(x, y, 6, seed + 11) + 1.2 * big
        self.down = self.down + fallen + drop * hollow + broken * grain * (1 - self.fresh) + (0.35 * torn * self.fresh + torn * smooth(0, 1, self.into)) * broken
        self.walls(face, big)
        self.hair = np.zeros(x.shape, np.float32)
        for _ in range(hairs):
            self.hair_crack()
        self.down = np.maximum(self.down + self.hair * 3.2, 0)
        if not self.pit:
            self.only_what_hangs_together()

    def only_what_hangs_together(self):
        """A bit of crack out in the whole floor that touches no other is taken out: a break runs outward from the blow."""
        bit = self.down > 0.45
        # A GAP OF HALF A CENTIMETRE is still seen as touching, one of two is not.
        near = blurred(bit.astype(np.float32), 1) > 0.02
        found = near & (self.out < 0.2 * self.radius)
        while True:
            before = found.sum()
            for _ in range(24):
                more = found.copy()
                more[1:] |= found[:-1]
                more[:-1] |= found[1:]
                more[:, 1:] |= found[:, :-1]
                more[:, :-1] |= found[:, 1:]
                found = more & near
            if found.sum() == before:
                break
        loose = near & ~found
        self.taken_out = float((loose & bit).sum()) * self.step**2
        self.down, self.into = np.where(loose, 0, self.down), np.where(loose, -1e3, self.into)
        self.hair, self.fresh = np.where(loose, 0, self.hair), np.where(loose, 0, self.fresh)
        self.wall = np.where(loose, 0, self.wall)

    def walls(self, face, big):
        """NO WALL FALLS STRAIGHT DOWN: a picture of heights shows stripes there. Stone juts out below its edge, and its layers run level."""
        x, y, seed = self.x, self.y, self.seed * 100
        # ONE OR TWO BROKEN LEDGES along a wall of the rim, wide in one place and gone in another.
        inside = np.where(self.high > 12, self.edge.reshape(x.shape) - self.out, 0)
        for k, (share, wide) in enumerate(((0.38, 13), (0.70, 24))):
            reach = wide * (0.4 + 1.1 * rough(x, y, 70, seed + 30 + k)) + 3.5 * face + 4 * big
            on = (inside > 0) & (inside < reach)
            self.down = np.where(on, np.minimum(self.down, self.high * share + 0.8 * big + 0.5 * face), self.down)
        fall = (2.6 if self.pit else 4.2) * np.exp(0.3 * big + 0.35 * noise(x, y, 28, seed + 20)) * self.step
        before = self.down.copy()
        self.lean(fall, 26)
        self.wall = smooth(0.4, 3.0, before - self.down)
        # WHAT BREAKS THE WALL UP CHANGES WITH THE DEPTH, or it would run down it in ribs.
        z = self.down.copy()
        chunk, _ = facets(x + 1.6 * z, y - 1.3 * z, 9.0, seed + 23)
        small, _ = facets(x - 2.3 * z, y + 2.1 * z, 4.0, seed + 24)
        layer = 5.5 + 2.0 * noise(x, y, 120, seed + 22)
        step = (z / layer) % 1.0
        self.down += self.wall * (2.6 * chunk + 1.2 * small + layer * 0.55 * (smooth(0.35, 0.65, step) - step))
        self.down = np.maximum(self.down, 0)

    def lean(self, fall, reach, soften=True):
        """No side falls more than `fall` centimetres from one point to the next, looked at over `reach` centimetres."""
        before = self.down
        for turn in range(round(reach / self.step)):
            ways = ((1, 0), (-1, 0), (0, 1), (0, -1)) if turn % 2 else ((1, 1), (-1, 1), (1, -1), (-1, -1))
            for u, v in ways:
                self.down = np.minimum(self.down, np.roll(self.down, (v, u), (0, 1)) + fall * (1.0 if turn % 2 else 1.41))
        if not soften:
            return
        # EVERY NOTCH OF THE EDGE ABOVE RUNS DOWN such a side as a rib: they are smoothed away on the side and not at its edge.
        side = smooth(1.0, 5.0, before - self.down)
        soft = blurred(blurred(self.down, max(1, round(1.6 / self.step))), max(1, round(1.6 / self.step)))
        self.down = self.down * (1 - side) + soft * side

    def hair_crack(self):
        """A crack less than a centimetre wide that begins at an edge and ends inside a slab."""
        while True:
            u, v = self.rng.integers(self.size, size=2)
            if -1.5 < self.into[v, u] < 0 and 0.2 < self.out[v, u] / self.radius < 0.93:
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
        self.hair[box] = np.maximum(self.hair[box], np.clip((half - line) / 0.6 + 0.5, 0, 1) * ((s > 0) & (s < long)) * smooth(1.09, 1.0, self.out[box] / self.radius))

    def scatter(self, count):
        """Rubble: broken bits with flat sides, very many small ones and few large, where the ground is low, crushed or below a wall."""
        self.loose = np.zeros(self.x.shape, np.float32)
        if not count:
            return
        coarse = max(1, self.size // 512)
        part = self.down[::coarse, ::coarse]
        wall = blurred(part, max(1, round(22 / self.step / coarse)))
        low = np.clip((part - wall) / 7, 0, 1.6) ** 1.5
        beside = np.exp(-np.clip(-self.into[::coarse, ::coarse] - 1, 0, None) / 5.0) * smooth(0.5, 1.5, self.half[::coarse, ::coarse])
        # GATHERED at the foot of walls, along the breaks and where the hammer hit; the slabs between are swept clean.
        crushed = smooth(0.34, 0.08, self.out[::coarse, ::coarse] / self.radius)
        patches = smooth(-0.2, 0.7, rough(self.x, self.y, 0.2 * self.radius, 5)[::coarse, ::coarse])
        weight = (low + 0.5 * beside * patches + 1.1 * crushed) * (part > 3) * (0.25 + patches)
        chance = (weight / weight.sum()).ravel()
        sizes = np.sort(np.clip(2.6 * (self.rng.random(count) + 1e-4) ** (-1 / 2.2), 2.6, 15))
        for size, spot in zip(sizes, self.rng.choice(chance.size, count, p=chance), strict=True):
            v, u = divmod(int(spot), part.shape[1])
            self.stone((v * coarse + self.rng.integers(coarse), u * coarse + self.rng.integers(coarse)), size)
        self.lean(3.6 * self.step, 5, soften=False)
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
        # PRESSED DOWN where it would stand above the floor: cut off there, it would be a flat grey patch.
        top += max(0.0, 1.5 - top.min())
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


def pictures(ground: Ground):
    """What the game reads, every value from 0 to 1; x runs to the right and y down, the picture's middle is the blow.

    `H`, 16 bit: how deep, 1 is `deep` cm.
    `A`: R how far from the blow the slab lies that this place belongs to, one number for each slab, so that they can give way one after
    another, 0 at the blow and 1 at the edge and outside. G how hot. B the stone's own shade. A how much of the floor is replaced.
    `B`: R and G how steep along x and y, 0.5 is level and the full range is +-8 a radius, as the game's material has it. B how open to
    the light. A 1 where the old floor's surface lies on top, 0 where stone broke freshly.
    """
    deep = np.clip(ground.down / ground.deep, 0, 1)
    gy, gx = np.gradient(ground.down, ground.step)
    share = ground.out / ground.radius
    inside = smooth(1.2, 1.12, share)
    broken = np.maximum.reduce([ground.fresh, ground.wall, ground.hair, smooth(-0.3, 0.4, ground.into), (ground.loose > 0) * 1.0])
    # HEAT only deep in the main breaks and between the crushed stones, and none in the outer fifth.
    seed = ground.seed * 100 + 50
    wander = smooth(-0.5, 0.6, rough(ground.x, ground.y, 0.12 * ground.radius, seed))
    low = smooth(2, 9, ground.down - blurred(ground.down, max(1, round(9 / ground.step))))
    mains = smooth(0.8, 3.5, ground.main_into) * (ground.loose == 0)
    crushed = smooth(0.30, 0.10, share) * low
    heat = np.maximum(mains, 0.8 * crushed) * (0.35 + 0.65 * wander) * smooth(0.78, 0.12, share)
    shade = np.clip(0.5 + 0.14 * ground.own + 0.10 * rough(ground.x, ground.y, 9, seed + 1) + 0.25 * (ground.loose - 0.6) * (ground.loose > 0), 0, 1)
    cover = np.clip(np.maximum(broken, smooth(0.2, 1.0, ground.down)), 0, 1) * inside
    slope = [np.clip(g * ground.radius / ground.deep / 16 + 0.5, 0, 1) for g in (gx, gy)]
    # WITHOUT A PIT a crack between slabs that never sank opens from the blow outward; with one number a slab it would open all at once.
    order = ground.order if ground.pit else np.where(ground.sank > 0, ground.order, np.clip(share, 0, 1))
    a = np.stack([order, heat * inside, shade, cover], -1)
    b = np.stack([*slope, ground.light(), 1 - broken], -1)
    return deep * inside, np.clip(a, 0, 1), np.clip(b, 0, 1)


def main(arguments):
    # HERE AND NOT ABOVE: Blender's own Python has no PIL, and the Void's town reads this file's numbers there.
    from PIL import Image

    folder = pathlib.Path(arguments[0])
    folder.mkdir(parents=True, exist_ok=True)
    for name in arguments[1:]:
        ground = Ground(**LOOKS[name])
        deep, a, b = pictures(ground)
        Image.fromarray((deep * 65535 + 0.5).astype(np.uint16)).save(folder / f"{name}_H.png")
        for letter, picture in (("A", a), ("B", b)):
            Image.fromarray((picture * 255 + 0.5).astype(np.uint8), "RGBA").save(folder / f"{name}_{letter}.png")
        beyond = float(ground.out[(ground.down > 1.5) & (ground.out > ground.radius)].max(initial=0))
        print(name, "pieces", len(ground.pieces), "deepest", round(float(ground.down.max()), 1), "of", ground.deep, "cm, hot",
              round(100 * float((a[..., 1] > 0.25)[ground.out < ground.radius].mean()), 1), "%, broken out to", round(beyond), "cm")


if __name__ == "__main__":
    main(sys.argv[1:])
