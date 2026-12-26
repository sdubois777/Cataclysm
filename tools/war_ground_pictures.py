"""The height pictures of the floor that War's Warhammer breaks, in the form `tools/ground_pictures.py` explains. Nothing in them glows.

    python tools/war_ground_pictures.py <folder outside the repository>

By our own arithmetic, the same picture every time. It also saves `preview.png`, how each looks from the game's camera, without Unreal.
"""
from __future__ import annotations

import pathlib
import sys

import numpy as np
from ground_pictures import REACH, blocks, blur, finished, grid, noise, seen, smooth
from PIL import Image


def shards(rng, x, y, count, reach):
    """Broken plates: for each point its plate's middle, its plate's number, and how near the edge between two plates is."""
    at = rng.uniform(-reach, reach, (count, 2))
    first, second = np.full(x.shape, 9.0), np.full(x.shape, 9.0)
    which = np.zeros(x.shape, int)
    # ONLY SO FAR ROUND EACH as it can be the nearest, or hundreds of them take minutes.
    size, near = x.shape[0], int(min(1.0, 5.0 / np.sqrt(count)) * reach / REACH * x.shape[0]) + 1
    for number, (cx, cy) in enumerate(at):
        i, j = (int((each / REACH + 1) / 2 * size) for each in (cx, cy))
        here = (slice(max(j - near, 0), j + near), slice(max(i - near, 0), i + near))
        turn = rng.uniform(0, np.pi)
        dx, dy = x[here] - cx, y[here] - cy
        # LONGER THAN WIDE, as rock splits, each its own way.
        far = np.hypot((dx * np.cos(turn) + dy * np.sin(turn)) * 0.8, (dy * np.cos(turn) - dx * np.sin(turn)) * 1.25)
        nearer = far < first[here]
        second[here] = np.where(nearer, first[here], np.minimum(second[here], far))
        which[here] = np.where(nearer, number, which[here])
        first[here] = np.minimum(first[here], far)
    return at, which, second - first


def bent(rng, x, y, size):
    """The place a little moved, so that no edge is straight."""
    return (x + 0.05 * (noise(rng, 11, size) - 0.5) + 0.022 * (noise(rng, 44, size) - 0.5),
            y + 0.05 * (noise(rng, 11, size) - 0.5) + 0.022 * (noise(rng, 44, size) - 0.5))


def plates(seed=71, size=1024):
    """A round field of floor in pieces: each has sunk at one side and stands at the other, with black gaps between. The rim is ragged."""
    rng = np.random.default_rng(seed)
    x, y = grid(size)
    xb, yb = bent(rng, x, y, size)
    at, which, edge = shards(rng, xb, yb, 62, 1.05)
    lean, sunk = rng.uniform(-1.5, 1.5, (len(at), 2)), rng.uniform(0.18, 0.5, len(at))
    depth = sunk[which] + lean[which, 0] * (xb - at[which, 0]) + lean[which, 1] * (yb - at[which, 1])
    # WHOLE PLATES AT THE RIM, not a circle cut out of the floor.
    out = np.hypot(at[:, 0], at[:, 1])[which] + 0.05 * (rng.random(len(at))[which] - 0.5)
    broken = out < 0.80
    gap = 1 - smooth(0.012, 0.05, edge)
    fine = noise(rng, 90, size)
    depth = np.clip(depth * (1 - 0.55 * smooth(0.45, 0.85, out)), 0.03, 0.66) + 0.05 * (fine - 0.5)
    depth = np.where(broken, np.maximum(depth, gap * 0.95), gap * 0.5 * smooth(1.0, 0.82, np.hypot(x, y)))
    inside = smooth(1.12, 1.04, np.hypot(x, y))
    cover = np.where(broken, 1.0, smooth(0.25, 0.6, gap) * smooth(1.02, 0.86, np.hypot(x, y)))
    a, b = finished(np.clip(depth, 0, 1) * inside, np.zeros_like(depth), cover * inside, size)
    # THE OLD FLOOR LIES ON EACH PLATE: it is seen there, darker, and only the gaps are broken stone.
    b[..., 3] = blur((broken * smooth(0.05, 0.10, edge)).astype(float), 2) * 0.85
    return a, b


#: Half a trench's width as a share of its radius. Where it leaves the picture it is as wide at both ends, so that one joins the next.
TRENCH_HALF = 0.15


def trench(seed=83, size=1024):
    """A crooked crack in the earth from -x to +x, about 60 cm from wall to wall at a radius of 2 m: whole pieces have broken out along it."""
    rng = np.random.default_rng(seed)
    x, y = grid(size)
    xb, yb = bent(rng, x, y, size)

    def middle(at):
        return np.interp(at, [-1.0, -0.78, -0.52, -0.33, -0.05, 0.12, 0.40, 0.60, 0.82, 1.0], [0, 0.04, 0.12, -0.05, -0.11, 0.07, 0.11, -0.07, -0.03, 0])

    at, which, edge = shards(rng, xb, yb, 620, 1.12)
    # EACH PIECE IS IN OR OUT AS A WHOLE, so the walls have corners.
    ends = smooth(1.0, 0.7, np.abs(at[:, 0]))
    off = np.abs(at[:, 1] - middle(at[:, 0])) - TRENCH_HALF * (1 + ends * rng.uniform(-0.55, 0.5, len(at)))
    gone = (off < 0) & (np.abs(at[:, 0]) < 1.02)
    # THOSE BESIDE IT have cracked off and sunk a little, fewer the farther out.
    loose = ~gone & (off < rng.uniform(0.0, 0.26, len(at))) & (np.abs(at[:, 0]) < 1.02)
    grain, fine = noise(rng, 60, size), noise(rng, 160, size)
    into = blur(gone[which].astype(float), 9)
    depth = np.where(gone[which], 0.5 + 0.45 * into + 0.10 * (grain - 0.5), 0.0)
    # A FEW PIECES LIE IN IT, tilted.
    fell = gone & (rng.random(len(at)) < 0.3)
    depth = np.where(fell[which], 0.42 + 2.2 * (xb - at[which, 0]) * rng.uniform(-1, 1, len(at))[which] + 1.6 * (yb - at[which, 1]), depth)
    gap = 1 - smooth(0.006, 0.026, edge)
    depth = np.where(loose[which], np.maximum(rng.uniform(0.03, 0.16, len(at))[which], 0.7 * gap), depth)
    crumbs = smooth(0.70, 0.78, fine) * smooth(0.34, 0.12, np.abs(y - middle(x)))
    cover = np.maximum((gone | loose)[which].astype(float), 0.8 * crumbs)
    inside = smooth(1.16, 1.10, np.abs(x)) * smooth(0.95, 0.85, np.abs(y))
    depth = np.maximum(depth, 0.12 * crumbs)
    a, b = finished(np.clip(depth, 0, 1) * inside, np.zeros_like(depth), cover * inside, size)
    # IT OPENS ALONG ITS WHOLE LENGTH AT ONCE: what runs along the line is one piece after another.
    a[..., 2] = np.clip(0.15 + 0.9 * np.abs(y), 0, 1)
    b[..., 3] = blur((loose[which] * smooth(0.03, 0.06, edge)).astype(float), 2) * 0.8
    return a, b


def ruts(seed=97, size=1024):
    """A star that heels tore away from the middle: torn-up earth in short tracks, deep where each begins, with clods heaped at its end."""
    rng = np.random.default_rng(seed)
    x, y = grid(size)
    xb, yb = bent(rng, x, y, size)
    middle_, grain, fine = noise(rng, 26, size), noise(rng, 80, size), noise(rng, 180, size)
    depth, cover, heap = np.zeros_like(x), np.zeros_like(x), np.zeros_like(x)
    count = 13
    for number in range(count):
        turn = 2 * np.pi * (number + rng.uniform(-0.32, 0.32)) / count
        begins, long = rng.uniform(0.20, 0.44), rng.uniform(0.26, 0.44)
        along = (xb * np.cos(turn) + yb * np.sin(turn) - begins) / long
        aside = yb * np.cos(turn) - xb * np.sin(turn) + 0.03 * (middle_ - 0.5)
        ran = smooth(-0.05, 0.06, along) * smooth(1.04, 0.92, along)
        # A RAGGED TRACK as wide as two feet, and in it the two grooves of the heels, no two as deep.
        track = smooth(0.0, 0.02, 0.055 * (0.75 + 0.7 * (grain - 0.4)) - np.abs(aside)) * ran
        cover = np.maximum(cover, track)
        deep = 0.26 * track * (0.5 + grain)
        for foot, strong in ((-0.024, rng.uniform(0.6, 1.0)), (0.024, rng.uniform(0.6, 1.0))):
            deep = np.maximum(deep, strong * smooth(0.0, 0.016, 0.017 - np.abs(aside - foot)) * ran * (1 - 0.6 * np.clip(along, 0, 1)))
        depth = np.maximum(depth, deep)
        heap = np.maximum(heap, smooth(0.10, 0.02, np.hypot((along - 1.04) * long, aside * 0.8)))
    # THE HOLE OF THE HAMMER'S HEAD in the middle, no wider than that is, and the floor cracked round it.
    at, which, edge = shards(rng, xb, yb, 700, 1.12)
    far = np.hypot(at[:, 0], at[:, 1])
    hole, loose = (far < 0.06)[which], (far < rng.uniform(0.08, 0.22, len(at)))[which]
    depth = np.maximum.reduce([depth, np.where(loose, np.maximum(0.12, 0.6 * (1 - smooth(0.004, 0.018, edge))), 0), np.where(hole, 0.95, 0)])
    clods = heap * smooth(0.42, 0.6, 0.5 * grain + 0.5 * fine)
    cover = np.maximum.reduce([cover, (hole | loose).astype(float), clods, 0.8 * smooth(0.74, 0.8, fine) * smooth(0.95, 0.5, np.hypot(x, y))])
    depth = np.maximum(depth, 0.16 * clods)
    inside = smooth(1.12, 1.04, np.hypot(x, y))
    return finished(np.clip(depth, 0, 1) * inside, np.zeros_like(depth), cover * inside, size)


#: Half the strip as a share of the picture's radius, which in play is about 1.4 m: `RutHalfWidthCm` in `CataclysmWarGreatswordLooks.cpp`.
TRODDEN_HALF = 0.34


def trodden(seed=113, size=1024):
    """A strip of floor that boots have stamped to earth, from -x to +x: shallow, prints over each other, no hole and no edge that is a line."""
    rng = np.random.default_rng(seed)
    x, y = grid(size)
    xb, yb = bent(rng, x, y, size)
    broad, grain, fine = noise(rng, 5, size), noise(rng, 22, size), noise(rng, 90, size)
    middle = np.interp(x, [-1.0, -0.62, -0.2, 0.24, 0.66, 1.0], [0, 0.05, -0.06, 0.05, -0.05, 0])
    # AS WIDE AT BOTH ENDS, so that one joins the next; between them wider here and narrower there.
    half = TRODDEN_HALF * (1 + 1.3 * (broad - 0.5) * smooth(1.0, 0.75, np.abs(x)))
    into = half - np.abs(yb - middle) + 0.34 * (grain - 0.5) + 0.12 * (fine - 0.5)
    earth = smooth(-0.05, 0.12, into)
    depth = earth * (0.30 + 0.30 * (grain - 0.4))
    for _ in range(46):
        cx, cy = rng.uniform(-1.1, 1.1), rng.normal(0, 0.17)
        # ROUND THE BANNER AND NOT ACROSS IT, more or less. A boot is 30 cm long.
        turn = rng.normal(0, 0.6) + (np.pi if rng.random() < 0.2 else 0)
        dx, dy = xb - cx, yb - cy
        along, aside = dx * np.cos(turn) + dy * np.sin(turn), dy * np.cos(turn) - dx * np.sin(turn)
        near = np.minimum(np.hypot((along - 0.03) / 0.078, aside / 0.040), np.hypot((along + 0.078) / 0.034, aside / 0.033))
        # A PRINT IS PRESSED INTO THE EARTH, and the earth stands up a little round it.
        depth = depth + earth * (rng.uniform(0.12, 0.30) * smooth(1.12, 0.75, near) - 0.10 * smooth(0.9, 1.1, near) * smooth(1.5, 1.2, near))
    # ITS ENDS ARE EATEN AWAY and not cut: that of a piece of the ring is one of them.
    inside = smooth(1.13, 1.00, np.abs(x) + 0.30 * (grain - 0.5)) * smooth(1.18, 1.12, np.abs(x)) * smooth(0.95, 0.85, np.abs(y))
    crumbs = smooth(0.62, 0.74, fine) * smooth(0.72, 0.34, np.abs(y - middle))
    cover = np.maximum(earth * np.clip(0.8 + 0.8 * (grain - 0.45), 0.45, 1), 0.7 * crumbs)
    depth = np.maximum(np.clip(depth, 0, 0.72), 0.16 * crumbs)
    a, b = finished(np.clip(depth, 0, 1) * inside, np.zeros_like(depth), cover * inside, size)
    a[..., 2] = np.clip(0.15 + 0.9 * np.abs(y), 0, 1)
    return a, b


def everything():
    """The name of each look, its two pictures, how wide and how deep it is in play."""
    return {"Plates": (*plates(), 200.0, 34.0), "Trench": (*trench(), 200.0, 45.0), "Ruts": (*ruts(), 500.0, 22.0), "Trodden": (*trodden(), 136.0, 6.0)}


if __name__ == "__main__":
    folder, looks = pathlib.Path(sys.argv[1]), everything()
    folder.mkdir(parents=True, exist_ok=True)
    for name, (a, b, _, _) in looks.items():
        for letter, picture in (("A", a), ("B", b)):
            Image.fromarray((picture * 255 + 0.5).astype(np.uint8), "RGBA").save(folder / f"T_Ground_War_{name}_{letter}.png")
    shown = [np.vstack([seen(a, b, blocks(level), radius=radius, deep=deep, wide=700, high=460) for level in (0.45, 0.07)])
             for a, b, radius, deep in looks.values()]
    Image.fromarray((np.hstack(shown) * 255).astype(np.uint8)).save(folder / "preview.png")
    print("made")
