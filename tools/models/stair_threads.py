"""The black threads that hold the stairs shut in the Void's Quest dungeon: one bundle, whole and torn. The game sets it twice across the stairs and turns the second one.

    python stair_threads.py <folder>        writes void_threads_colour/normal/orm.png (1024)

A bundle runs along x over the stairs as the game builds them (`ACataclysmDungeonStairs`): three square steps, 400, 300 and 200 cm wide, 20 cm high each.
On both sides it grows out of the floor in a splayed root, rises to a man's hip and is drawn tight to the other side. TORN is not drawn by hand: every
thread is cut somewhere over the stairs and falls, in numbers, until it lies on the steps.
"""

from __future__ import annotations

import functools
import pathlib
import sys

import numpy as np
from dark_seal import Grid, mix, step, stored
from war_parts import Pile, smooth_way, unit

#: One surface fills the whole picture: 200 cm along a thread, and exactly once round it.
STRIPS = {"rope": (0.0, 1.0)}
#: The stairs' steps: half as wide, and how high.
STEPS = ((200.0, 20.0), (150.0, 40.0), (100.0, 60.0))
#: Where the two roots stand, how many threads there are, and what one state may have in triangles: two bundles stand on a floor.
ROOTS, MANY, MOST = 226.0, 11, 8000


def ground(spots):
    """How high the floor or a step is under each point."""
    side = np.abs(spots[..., :2]).max(-1)
    return np.select([side < half for half, _ in STEPS[::-1]], [high for _, high in STEPS[::-1]], 0.0)


@functools.cache
def ways():
    """For each thread its way from floor to floor and how thick it is there."""
    rng, made = np.random.default_rng(91), []
    for k in range(MANY):
        thin = rng.uniform(0.75, 1.0) if k < 7 else rng.uniform(0.38, 0.55)
        ends = []
        for sign in (-1, 1):
            a = rng.uniform(0, 2 * np.pi)
            far = rng.uniform(26, 52)
            # BESIDE THE LOWEST STEP and not under it, or a foot comes out of the stone again as a loose hook.
            foot = np.array((sign * max(ROOTS + sign * np.cos(a) * far, STEPS[0][0] + 14), np.sin(a) * far * 1.25, -2.5))
            # CLOSE TO EACH OTHER where they leave the floor together, wound once round the others.
            neck = np.array((sign * (ROOTS - 4), 0, 34)) + 7.5 * np.array((np.cos(a + 0.9), np.sin(a + 0.9), 0))
            crest = np.array((sign * (ROOTS - 30), rng.uniform(-24, 24), rng.uniform(74, 112)))
            ends.append((foot, foot * (0.4, 0.4, 0) + (sign * ROOTS * 0.6, 0, 5.0), neck, crest))
        (a0, a1, a2, a3), (b0, b1, b2, b3) = ends
        # ACROSS THE STAIRS they cross each other and hang a little.
        middle = [a3 + (b3 - a3) * s + (0, rng.uniform(-15, 15), -rng.uniform(4, 13) * np.sin(np.pi * s)) for s in (0.27, 0.5, 0.73)]
        way = smooth_way(np.array((a0, a1, a2, a3, *middle, b3, b2, b1, b0)), 60)
        way[:, 2] = np.where(np.abs(way[:, 0]) < 200, np.maximum(way[:, 2], ground(way) + 7), way[:, 2])
        far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(way, axis=0), axis=1))))
        s = far / far[-1]
        near_root = np.minimum(s, 1 - s)
        thick = thin * 1.5 * (2.5 + 3.6 * np.exp(-((near_root - 0.11) / 0.07) ** 2) + 0.5 * np.sin(s * 21 + k)) * step(near_root, -0.015, 0.05)
        made.append((way, np.maximum(thick, 0.5)))
    return made


@functools.cache
def fallen():
    """The same threads after each was torn over the stairs: rows of (way, thickness), two for each thread."""
    rng, made = np.random.default_rng(92), []
    for way, thick in ways():
        cut = int(np.argmin(np.abs(way[:, 0] - rng.uniform(-70, 70))))
        for points, wide in ((way[: cut + 1].copy(), thick[: cut + 1].copy()), (way[:cut:-1].copy(), thick[:cut:-1].copy())):
            long = np.linalg.norm(np.diff(points, axis=0), axis=1)
            held = np.zeros(len(points), bool)
            # THE ROOT stands: only what was drawn over the stairs falls.
            held[: max(8, np.argmax(np.abs(points[:, 0]) < ROOTS - 14))] = True
            still, before = points.copy(), points.copy()
            # The tear springs back and curls.
            before[-6:] += np.sign(points[-1, 0] - points[0, 0]) * np.linspace(0, 5, 6)[:, None] * (1, 0, 0) + rng.uniform(-2.5, 2.5, (6, 3))
            for _ in range(420):
                ahead = points + (points - before) * 0.955 + (0, 0, -0.30)
                before = points.copy()
                points = ahead
                for _ in range(12):
                    gap = np.diff(points, axis=0)
                    now = np.linalg.norm(gap, axis=1)
                    push = gap * ((now - long) / np.maximum(now, 1e-6) * 0.5)[:, None]
                    # Two halves, so that no corner is moved twice at once.
                    for half in (0, 1):
                        points[half:-1:2] += push[half::2]
                        points[half + 1 :: 2] -= push[half::2]
                    # SINEW IS STIFF: each corner is drawn toward the line between its neighbours, so that it falls in bows and not in folds.
                    points[1:-1] += 0.02 * ((points[:-2] + points[2:]) / 2 - points[1:-1])
                    points[held] = still[held]
                low = ground(points) + wide * 0.8
                under = (points[:, 2] < low) & ~held
                points[under, 2] = low[under]
                before[under] = before[under] * 0.4 + points[under] * 0.6
            # FRAYED to a point at the tear.
            wide[-5:] *= np.linspace(1.0, 0.18, 5)
            made.append((points, wide))
    return made


class Threads(Pile):
    fine = True

    @staticmethod
    def strip(surface):
        low, high = STRIPS[surface]
        return low, (high - low) * 200.0

    def thread(self, way, thick, every=44.0, bend=42.0):
        """A wet black cord along a way, as thick as `thick` says at each of its points. It has a ring of corners every `every` cm, and one more for each `bend` degrees it turns."""
        # WHAT IS SMALLER than a hand along the cord is shiver of the fall and no bend.
        far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(way, axis=0), axis=1))))
        way = smooth_way(way, max(12, int(far[-1] / 2.5)))
        thick = np.interp(np.linspace(0, far[-1], len(way)), far, thick)
        for _ in range(8 if len(way) > 12 else 0):
            way[1:-1] = (way[:-2] + 2 * way[1:-1] + way[2:]) / 4
        far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(way, axis=0), axis=1))))
        go = unit(np.diff(way, axis=0))
        turns = np.degrees(np.arccos(np.clip((go[1:] * go[:-1]).sum(1), -1, 1)))
        due = far / every + np.concatenate(([0, 0], np.cumsum(turns))) / bend
        spots = np.interp(np.linspace(0, due[-1], max(5, round(due[-1]))), due, far)
        way = np.stack([np.interp(spots, far, way[:, k]) for k in range(3)], 1)
        thick = np.interp(spots, far, thick)
        ahead = unit(np.gradient(way, axis=0))
        side = [unit(np.cross(ahead[0], (0.31, 0.2, 0.93) if abs(ahead[0][2]) < 0.9 else (1, 0.1, 0)))]
        for d in ahead[1:]:
            side.append(unit(side[-1] - d * (side[-1] @ d)))
        side = np.array(side)
        around = self.sides(np.percentile(thick, 85))
        a = np.arange(around) / around * 2 * np.pi
        # NOT ROUND ALL OVER: two or three sinews show along it.
        r = thick[:, None] * (1 + 0.10 * np.sin(2 * a + spots[:, None] * 0.05) + self.rng.uniform(-0.03, 0.03, (len(way), around)))
        rings = way[:, None] + (np.cos(a) * r)[..., None] * side[:, None] + (np.sin(a) * r)[..., None] * np.cross(ahead, side)[:, None]
        self.loft(rings, "rope", "rope", wrap=True)


def bundle(torn=False):
    p = Threads(33)
    for way, thick in fallen() if torn else ways():
        p.thread(way, thick, bend=52 if torn else 42)
    if not torn:
        # THIN SKINS OF THREAD between neighbours, where two of them stuck to each other as they grew.
        rng, made = np.random.default_rng(93), ways()
        for _ in range(13):
            one, two = rng.choice(MANY, 2, replace=False)
            i = int(rng.integers(18, 42))
            a, b = made[one][0][i], made[two][0][np.clip(i + int(rng.integers(-4, 5)), 14, 46)]
            p.thread(smooth_way(np.array((a, (a + b) / 2 - (0, 0, 2.5), b)), 6), np.array((1.9, 1.0, 0.75, 0.75, 1.0, 1.9)), 26)
    return p


def pictures():
    """Black sinew under a film of slime: long wet fibres, a few of them sprung out, hardly a dull place. It meets itself on all four sides."""
    grid = Grid(1024, 100.0, seed=9)
    f, across = np.fft.rfftfreq(grid.size, grid.cm)[None], np.fft.fftfreq(grid.size, grid.cm)[:, None]

    def fibre(size, long, seed):
        white = np.random.default_rng(9100 + seed).normal(size=grid.x.shape)
        made = np.fft.irfft2(np.fft.rfft2(white) * np.exp(-2 * (np.pi * size / 2.5) ** 2 * ((f * long) ** 2 + across**2)), white.shape)
        return made / made.std()

    # The picture is 200 cm high but goes round a cord of 16: everything is that much taller here.
    high = 0.5 * fibre(26, 0.9, 1) + 0.30 * fibre(9, 2.2, 2) + 0.10 * fibre(4, 3.0, 3)
    split = step(-np.abs(fibre(20, 1.2, 4)), -0.10, 0.0) * step(grid.cloud(30, 5), 0.2, 0.9)
    high -= 0.5 * split
    dry = step(grid.rough(26, 6), 0.1, 1.2)
    colour = mix(mix((0.0065, 0.0060, 0.0075), (0.032, 0.030, 0.034), step(high, -0.6, 1.0)), (0.060, 0.057, 0.058), 0.25 * dry * step(high, 0.0, 0.9))
    up, along = np.gradient(high * 0.35, grid.cm)
    normal = np.stack((-along, -up * 9, np.ones_like(high)), -1)
    normal /= np.linalg.norm(normal, axis=-1, keepdims=True)
    return {"colour": stored(colour), "normal": normal * (0.5, -0.5, 0.5) + 0.5,
            "orm": np.stack((1 - 0.6 * step(-high, 0.1, 1.2), np.clip(0.15 + 0.13 * dry - 0.03 * high, 0.07, 1), 0 * high), -1)}


NOWHERE = (0.0, 0.0, 0.0)


#: In the pictures the stairs stand under the threads: from where to where each block goes.
UNDER = [((-half, -half, high - 20), (half, half, high)) for half, high in STEPS]


def two(torn_second):
    """As the game sets them: the same bundle twice, the second one turned."""
    return lambda: {"first": (bundle(), NOWHERE, NOWHERE), "second": (bundle(torn_second), NOWHERE, (0.0, 0.0, 97.0))}


STATES = {
    "whole": (lambda: {"whole": (bundle(), NOWHERE, NOWHERE)}, 0.0),
    "both": (two(False), 0.0),
    "one_left": (two(True), 0.0),
    "torn": (lambda: {"torn": (bundle(True), NOWHERE, NOWHERE)}, 0.0),
}

PIECES = {
    "root": (lambda: {"piece": (bundle(), NOWHERE, NOWHERE)}, (-215, 0, 45), (-0.5, -1, 0.7)),
}

if __name__ == "__main__":
    from PIL import Image  # Blender reads this file for its shapes and has no Pillow.

    folder = pathlib.Path(sys.argv[1])
    for name, one in pictures().items():
        Image.fromarray((np.clip(one[::-1], 0, 1) * 255 + 0.5).astype(np.uint8)).save(folder / f"void_threads_{name}.png")
        print("wrote", folder / f"void_threads_{name}.png")
