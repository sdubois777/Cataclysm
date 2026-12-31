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


# what War's Spear tears along a way ----------------------------------------------------------------------------------------------------

#: A PICTURE OF A WHOLE WAY holds three of them, each in a band of its own: the middle of the first lies so far above the picture's middle and the middle
#: of the last as far below, in rows, and a band is as high. `M_War_TornGround` draws one band (`BandStep` in `tools/generate_war_spear.py`).
BAND_ROWS = 328
#: A furrow picture is laid 4 m long, from -0.97 to +0.97 of its radius, which is then 206 cm. A CRACK'S IS LAID 2.2 m LONG, at a radius of 113: the cracks of
#: Iron Fortress are 1.6 to 2.7 m long, and one drawn for 3.5 m was pressed to less than half along its way, its steps a saw's teeth (the readers, 2026-12-30).
FURROW_CM = 1 / 206.0
CRACK_CM = 1 / 113.0


def wavers(rng, x, knots, by):
    """A line that wanders smoothly: so far to either side, with so many turns over the picture."""
    at = np.linspace(-1.3, 1.3, knots)
    high = rng.uniform(-by, by, knots)
    fine = np.linspace(-1.3, 1.3, 400)
    soft = np.interp(fine, at, high)
    for _ in range(3):
        soft = np.convolve(np.pad(soft, 12, mode="edge"), np.ones(25) / 25, "valid")
    return np.interp(x, fine, soft)


def furrows(seed=131, size=1024):
    """What two dragged heels tear into a stone floor, from -x to +x: two gouges, 12 to 18 cm wide and about 34 cm apart, that waver, get
    shallower and deeper, and jump where they cross a joint between two stones. Their edges are scratched pale, only the deepest third is
    dark, and the crumbs lie along one side of each. They begin and end at different places. Its depth, what of it is scratched stone, and no
    piece of the old floor's top."""
    rng = np.random.default_rng(seed)
    x, y = grid(size)
    cm = FURROW_CM
    xb = x + 1.0 * cm * (noise(rng, 60, size) - 0.5)
    yb = y + 2.0 * cm * (noise(rng, 48, size) - 0.5) + 0.8 * cm * (noise(rng, 150, size) - 0.5)
    grain, fine = noise(rng, 110, size), noise(rng, 230, size)
    # SCRATCHES RUN ALONG IT: fine across and long along, so the pale stone is streaked and not a painted band.
    streaks = np.asarray(Image.fromarray(rng.random((260, 14)).astype(np.float32), mode="F").resize((size, size), Image.BICUBIC))
    streaks = np.clip(0.55 * streaks + 0.45 * grain, 0, 1)
    depth, cover = np.zeros_like(x), np.zeros_like(x)
    line = x[0]
    for side, begins, ends in ((1.0, -0.99, 0.84), (-1.0, -0.78, 0.99)):
        # THE STONES IT CROSSES are 40 to 75 cm long: at a joint the heel jumps 2 to 4 cm aside, and at some it skips a hand's width.
        joints = np.cumsum(rng.uniform(40, 75, 14)) * cm - 1.4 + rng.uniform(0, 0.25)
        jump = np.cumsum(rng.uniform(2.0, 4.0, 15) * rng.choice((-1, 1), 15)) * cm
        stone = np.searchsorted(joints, line)
        middle = side * 17 * cm + wavers(rng, line, 9, 6.5 * cm) + np.clip(jump[stone] - jump.mean(), -5 * cm, 5 * cm)
        skipped = joints[rng.random(len(joints)) < 0.55]
        skips = smooth(1.0 * cm, 7 * cm, np.abs(line[:, None] - skipped[None, :]).min(1))
        half = (7.5 + 3.0 * wavers(rng, line, 14, 1.0)) * cm * (0.62 + 0.38 * skips)
        deep = np.clip(0.64 + 1.1 * wavers(rng, line, 12, 1.0), 0.2, 1.0) * (0.3 + 0.7 * skips)
        runs = smooth(begins, begins + 0.18, line) * smooth(ends, ends - 0.22, line)
        half, deep = half * (0.4 + 0.6 * runs), deep * runs
        off = (yb - np.interp(xb, line, middle)) / np.interp(xb, line, half)
        there = np.interp(xb, line, runs) > 0.02
        ragged = np.abs(off) + 0.36 * (grain - 0.5) + 0.2 * (fine - 0.5)
        # DEEP ONLY IN ITS MIDDLE THIRD, and there only where the heel bit.
        depth = np.maximum(depth, np.interp(xb, line, deep) * np.clip(1 - np.abs(off), 0, 1) ** 1.25 * (0.8 + 0.4 * grain) * there)
        # THE SCRATCHED EDGES: pale stone to the gouge's rim, in streaks, eaten away at the outside.
        cover = np.maximum(cover, smooth(1.12, 0.84, ragged) * (0.45 + 0.75 * streaks) * there)
        # THIN SCRATCHES beside it, of what was dragged along: each for a stretch only.
        for _ in range(3):
            aside = rng.uniform(1.35, 2.3) * rng.choice((-1, 1))
            stretch = smooth(0.52, 0.64, noise(rng, 7, size)) * np.interp(xb, line, runs)
            scratch = smooth(0.13, 0.04, np.abs(off - aside - 0.5 * (noise(rng, 20, size) - 0.5))) * stretch
            cover, depth = np.maximum(cover, 0.7 * scratch), np.maximum(depth, 0.12 * scratch)
        # THE CRUMBS LIE ALONG ONE SIDE, the outer one: small, in loose heaps, none where the heel skipped.
        heaps = smooth(0.60, 0.70, 0.6 * fine + 0.4 * noise(rng, 30, size)) * smooth(1.05, 1.3, side * off) * smooth(2.9, 1.6, side * off)
        heaps = heaps * there * np.interp(xb, line, 0.3 + 0.7 * skips)
        cover, depth = np.maximum(cover, 0.9 * heaps), np.maximum(depth, 0.08 * heaps)
    return np.clip(depth, 0, 1), np.clip(cover, 0, 1), np.zeros_like(depth)


def crack(seed=149, size=1024):
    """A split that ran through a stone floor from -x, where the spear's butt came down, to +x, where a machine comes up: open, in straight steps
    of 20 to 50 cm, each of a width of its own between 2 and 14 cm and narrower toward its end, with three side cracks of 16 to 30 cm that end in
    nothing. NOTHING OF IT LIES FARTHER THAN 34 cm BESIDE ITS WAY, which is where its band of the picture ends. Its
    walls slope, so that the one toward the sun is seen and only its middle is dark; where it turns a corner of the floor has broken off and lies
    in it. Its depth, what of it is broken stone, and where a piece of the old floor's top lies."""
    rng = np.random.default_rng(seed)
    x, y = grid(size)
    cm = CRACK_CM
    xb = x + 1.2 * cm * (noise(rng, 70, size) - 0.5)
    yb = y + 1.2 * cm * (noise(rng, 70, size) - 0.5)
    grain, fine = noise(rng, 90, size), noise(rng, 220, size)
    # ITS CORNERS: a step of 20 to 50 cm, then a turn, mostly to the other side.
    corners, at, side = [(-1.02, 0.0)], -1.02, rng.choice((-1, 1))
    while at < 1.0:
        at += rng.uniform(20, 50) * cm
        side = -side if rng.random() < 0.75 else side
        corners.append((min(at, 1.04), side * rng.uniform(3, 10) * cm))
    corners[-1] = (corners[-1][0], 0.0)
    corners = np.array(corners)
    out, half = np.full(x.shape, 9.0), np.full(x.shape, cm)

    def piece(p, q, wide_p, wide_q):
        """A straight piece from p to q, so wide at each end: how far outside it each point is, below nought inside, and half its width there."""
        nonlocal out, half
        d = q - p
        t = np.clip(((xb - p[0]) * d[0] + (yb - p[1]) * d[1]) / (d @ d), 0, 1)
        here = 0.5 * (wide_p + (wide_q - wide_p) * t)
        far = np.hypot(xb - p[0] - t * d[0], yb - p[1] - t * d[1]) - here
        half = np.where(far < out, np.maximum(here, 0.5 * cm), half)
        out = np.minimum(out, far)

    def wide(at_x, own):
        return float(np.clip((14 - 10 * smooth(-0.35, 0.97, at_x)) * own, 2.0, 14.0)) * cm

    for p, q in zip(corners[:-1], corners[1:], strict=True):
        # EACH STEP HAS ITS OWN WIDTH at each of its ends, as stone parts: a hand wide here, two fingers there.
        piece(p, q, wide(p[0], rng.uniform(0.3, 1.25)), wide(q[0], rng.uniform(0.3, 1.25)))
    # THREE SIDE CRACKS, from corners in its wider half, thin, and gone after 16 to 30 cm: they end in nothing.
    turns = rng.choice(np.arange(1, max(4, len(corners) - 3)), 3, replace=False)
    for index in turns:
        p = corners[index]
        way = np.radians(rng.uniform(30, 55)) * (1 if p[1] > corners[index - 1][1] else -1)
        thick = 0.5 * wide(p[0], 1.0)
        for part in range(2):
            q = p + rng.uniform(8, 15) * cm * np.array([np.cos(way), np.sin(way)])
            piece(p, q, thick * (1.0 - 0.55 * part), thick * (0.45 - 0.45 * part))
            p, way = q, way + rng.uniform(-0.7, 0.7)
    # WHERE IT TURNS, A CORNER OF THE FLOOR HAS BROKEN OFF AND LIES IN IT: a notch in its edge, and the piece a little below the floor, at a slant.
    lies, slant = np.zeros(x.shape, bool), np.zeros_like(x)
    for index in range(1, len(corners) - 1):
        if index in turns or rng.random() < 0.35:
            continue
        p = corners[index]
        outward = np.sign(p[1] - 0.5 * (corners[index - 1][1] + corners[index + 1][1])) or 1.0
        long, broad, turn = rng.uniform(5, 11) * cm, rng.uniform(3, 6) * cm, rng.uniform(-0.6, 0.6)
        for lying in (False, True):
            # THE NOTCH on the outside of the turn; the piece that came out of it across from it, inside the split.
            cx, cy = p[0] + rng.uniform(-2, 2) * cm, p[1] + outward * (1.0 if not lying else -0.35) * 3.0 * cm
            dx, dy = xb - cx, yb - cy
            along, aside = dx * np.cos(turn) + dy * np.sin(turn), dy * np.cos(turn) - dx * np.sin(turn)
            box = np.maximum(np.abs(along) - 0.5 * long, np.abs(aside) - 0.5 * broad) + 0.25 * cm * (grain - 0.5)
            if lying:
                piece_here = (box < 0) & (out < -0.4 * cm)
                lies |= piece_here
                slant = np.where(piece_here, rng.uniform(0.22, 0.42) + rng.uniform(-3.0, 3.0) * along + rng.uniform(-3.0, 3.0) * aside, slant)
            else:
                half = np.where(box < out, np.maximum(0.5 * broad, half), half)
                out = np.minimum(out, box)
            long, broad, turn = long * rng.uniform(0.6, 0.9), broad * rng.uniform(0.6, 0.9), turn + rng.uniform(0.5, 1.4)
    ragged = out / cm + 1.0 * (grain - 0.5) + 0.6 * (fine - 0.5)
    # SMALL PIECES HAVE BROKEN OUT OF ITS EDGES: each is whole or gone, so the edge has corners and is nowhere a ruled line.
    at, which, _ = shards(rng, xb, yb, 2600, 1.12)
    chipped = np.where(rng.random(len(at)) < 0.4, 0.0, rng.uniform(0.5, 3.0, len(at))) * (1 - 0.6 * smooth(-0.2, 1.0, at[:, 0]))
    i = np.clip(((at[:, 0] / REACH) * 0.5 + 0.5) * size, 0, size - 1).astype(int)
    j = np.clip(((at[:, 1] / REACH) * 0.5 + 0.5) * size, 0, size - 1).astype(int)
    broken = (ragged[j, i] < chipped)[which] & (ragged > 0)
    # ITS WALLS SLOPE to a bottom a quarter of its width: a wide place is deep, a narrow one is not.
    into = np.clip(-ragged * cm / half, 0, 1)
    walls = smooth(0.0, 0.75, into) * np.clip(half / (4.0 * cm), 0.3, 1.0)
    ledge = broken * (0.08 + 0.10 * smooth(3.0, 0.0, ragged) + 0.06 * (grain - 0.5))
    depth = np.maximum(ledge, walls)
    depth = np.where(lies, np.minimum(depth, np.clip(slant, 0.12, 0.6)), depth)
    cover = np.maximum(broken.astype(float), smooth(0.7, 0.0, ragged))
    # A FEW CRUMBS beside its wide half.
    crumbs = smooth(0.66, 0.76, 0.5 * fine + 0.5 * noise(rng, 40, size)) * smooth(9.0, 4.0, ragged) * smooth(0.5, 2.0, ragged) * smooth(0.6, -0.4, x)
    cover, depth = np.maximum(cover, 0.9 * crumbs), np.maximum(depth, 0.08 * crumbs)
    inside = smooth(1.12, 1.04, np.abs(x)) * smooth(0.36, 0.30, np.abs(y))
    return np.clip(depth, 0, 1) * inside, np.clip(cover, 0, 1) * inside, lies.astype(float) * inside


def whole_way(one, seeds, size=1024):
    """Three of `one`, each in a band of its own, as the two pictures of one height. EACH BREAKS FROM ITS NEAR END TO ITS FAR ONE, -x to +x, as what
    tears it goes; and where a piece of the old floor's top lies is in the second picture's last number."""
    step = BAND_ROWS * size // 1024
    x, y = grid(size)
    depth, cover, top = (np.zeros_like(x) for _ in range(3))
    for band, seed in zip((-1, 0, 1), seeds, strict=True):
        made = [np.roll(np.where(np.abs(y) < 0.4, each, 0.0), band * step, axis=0) for each in one(seed, size)]
        depth, cover, top = np.maximum(depth, made[0]), np.maximum(cover, made[1]), np.maximum(top, made[2])
    a, b = finished(depth, np.zeros_like(depth), cover, size)
    a[..., 2] = np.clip(0.5 + 0.5 * x / 0.97, 0, 1)
    b[..., 3] = top
    return a, b


def everything():
    """The name of each look, its two pictures, how wide and how deep it is in play."""
    return {"Plates": (*plates(), 200.0, 34.0), "Trench": (*trench(), 200.0, 45.0), "Ruts": (*ruts(), 500.0, 22.0), "Trodden": (*trodden(), 136.0, 6.0),
            "Furrow": (*whole_way(furrows, (131, 137, 139)), 206.0, 7.0), "Crack": (*whole_way(crack, (149, 151, 157)), 113.0, 16.0)}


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
