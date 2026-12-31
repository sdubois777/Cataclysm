"""The three crests the owner chooses from, each one field of `ornament`: a relief in millimetres with its gold.

Our own designs: (a) `tower`, the Pillar in the middle of the empire, crowned, with broken rays behind it; (b) `raven`,
two heads, the wings spread; (c) `beast`, a horned head in full relief that bites a ring. A crest is made of masses,
wires and feathers as a creature is made of parts, seen from the front and pressed flat to 12 to 18 mm; `CRESTS[name]`
gives the function, so the emblem on a plate is one name that can be exchanged. `drawing` is the flat picture of one,
`relief` the coarse net that becomes real geometry on the breast (the fine form stays in the height).
"""

from __future__ import annotations

import math

import numpy as np
from ornament import STEP, Field, blob, blur, cut, leaf, shape, step, wire

#: how tall each crest stands on the breast, cm (the Pillar and the beast are upright, the raven is wide)
TALL = {"tower": 16.0, "raven": 15.0, "beast": 16.0}


def curve(points, rounds=3):
    """A line through few points with its corners cut round."""
    line = np.asarray(points, dtype=float)
    for _ in range(rounds):
        cutted = np.empty((2 * len(line) - 2, 2))
        cutted[0::2], cutted[1::2] = 0.75 * line[:-1] + 0.25 * line[1:], 0.25 * line[:-1] + 0.75 * line[1:]
        line = np.vstack((line[:1], cutted, line[-1:]))
    return line


def pit(f, at, r, deep):
    got = f.box(at[0] - 3 * r, at[1] - 3 * r, at[0] + 3 * r, at[1] + 3 * r)
    if got is not None:
        part, x, y = got
        f.h[part] -= deep * np.exp(-((x - at[0]) ** 2 + (y - at[1]) ** 2) / (r * r))


def press(f, corners, deep, bevel=0.06):
    """A sunk panel: a door, a window."""
    sunk = Field(f.wide, f.tall, f.step)
    shape(sunk, corners, deep, bevel, gold=0.0)
    f.h -= sunk.h


def over(f, at):
    return float(f.h[min(f.h.shape[0] - 1, int(at[1] / f.step)), min(f.h.shape[1] - 1, int(at[0] / f.step))])


def sized(draw, wide, tall, size, step, mirror):
    """Draw at the design's own size on a finer net, then read it as `size` cm tall."""
    k = size / tall
    f = Field(wide, tall, step / k)
    draw(f)
    if mirror:
        f = f.mirrored()
    f.wide, f.tall, f.step = f.wide * k, f.tall * k, step
    f.gold = np.clip(np.maximum(f.gold, step_(f.h)), 0, 1) * (f.h > 0.05) * (1.0 - f.ground)      # a hollow's floor is not gilded
    return f


def step_(h):
    return step(0.1, 0.3, h)


def tower(size=TALL["tower"], step=STEP, seed=7) -> Field:
    def draw(f):
        rng = np.random.default_rng(seed)
        cx, heart = 8.2, np.array((8.2, 10.6))
        for k in range(20):                                   # the rays: long and short by turns, seven of them broken
            angle = math.radians(9 + 18 * k)
            way, beside = np.array((math.cos(angle), math.sin(angle))), np.array((-math.sin(angle), math.cos(angle)))
            long = 7.6 if k % 2 == 0 else 5.4
            if way[1] > 0.2:
                long = min(long, (16.9 - heart[1]) / way[1])
            long = min(long, 7.9 / max(abs(way[0]), 1e-6))
            broken = k in (1, 4, 7, 10, 13, 16, 18)
            t = np.linspace(0.18, 1.0, 14)
            thick, high = 0.5 * (1 - t) ** 0.8 + 0.035, 2.4 - 1.2 * t
            if not broken:
                wire(f, heart + way * long * t[:, None], thick, high)
                continue
            at = rng.uniform(0.45, 0.7)
            near = t < at
            wire(f, heart + way * long * t[near][:, None], np.maximum(thick[near], 0.1), high[near])
            if k % 3:                                         # the piece broken off lies a little aside and askew
                far = t > at + 0.09
                turn = rng.choice((-1, 1)) * rng.uniform(0.12, 0.26)
                way2 = way * math.cos(turn) + beside * math.sin(turn)
                start = heart + way * long * (at + 0.09) + beside * rng.choice((-1, 1)) * 0.22
                wire(f, start + way2 * long * (t[far] - at - 0.09)[:, None], thick[far], high[far])
        blob(f, heart, 2.9, 2.9, 2.4)                         # the disc the rays stand on
        cut(f, heart + 2.55 * np.stack((np.cos(np.linspace(0, 6.3, 60)), np.sin(np.linspace(0, 6.3, 60))), 1), 0.08, 0.5)
        shape(f, [(cx - 3.5, 0.4), (cx + 3.5, 0.4), (cx + 3.0, 1.35), (cx - 3.0, 1.35)], 5.0, 0.15)
        shape(f, [(cx - 2.55, 1.35), (cx + 2.55, 1.35), (cx + 2.3, 2.15), (cx - 2.3, 2.15)], 6.5, 0.12)
        low, top, wide_low, wide_top = 2.15, 11.6, 1.95, 1.42
        shape(f, [(cx - wide_low, low), (cx + wide_low, low), (cx + wide_top, top), (cx - wide_top, top)], 10.0, 0.1, round_across=0.55)
        course = 0
        for y in np.arange(low + 0.72, top - 0.2, 0.74):      # the courses of stone and their joints
            half = np.interp(y, (low, top), (wide_low, wide_top))
            cut(f, [(cx - half, y), (cx + half, y)], 0.07, 0.6)
            for x in np.linspace(-half, half, 5)[1:-1] + (0.4 if course % 2 else 0.0) * half * 0.5:
                cut(f, [(cx + x, y), (cx + x, y + 0.74)], 0.06, 0.5)
            course += 1
        arch = [(cx - 0.62, 2.15), (cx + 0.62, 2.15), (cx + 0.62, 3.5), (cx + 0.36, 4.05), (cx, 4.25), (cx - 0.36, 4.05), (cx - 0.62, 3.5)]
        press(f, arch, 3.5)
        for y in (6.3, 8.9):
            press(f, [(cx - 0.17, y), (cx + 0.17, y), (cx + 0.17, y + 1.15), (cx, y + 1.4), (cx - 0.17, y + 1.15)], 2.5)
        shape(f, [(cx - 1.75, 11.45), (cx + 1.75, 11.45), (cx + 2.2, 12.05), (cx + 2.2, 12.55), (cx - 2.2, 12.55), (cx - 2.2, 12.05)], 11.5, 0.1, round_across=0.4)
        for x in np.linspace(-1.5, 1.5, 6):
            cut(f, [(cx + x, 11.5), (cx + x * 1.22, 12.05)], 0.09, 1.0)
        for x, tall_, lean in ((-2.05, 2.0, -0.28), (-1.02, 1.15, -0.1), (0.0, 2.5, 0.0), (1.02, 1.15, 0.1), (2.05, 2.0, 0.28)):   # the crown's points
            foot, way = np.array((cx + x, 13.5)), np.array((math.sin(lean), math.cos(lean)))
            beside, tip = np.array((way[1], -way[0])), np.array((cx + x, 13.5)) + tall_ * np.array((math.sin(lean), math.cos(lean)))
            shape(f, [foot - beside * 0.44, foot + beside * 0.44, tip + beside * 0.1, tip - beside * 0.1], 11.5, 0.14)
            if tall_ > 1.5:                                   # the tall ones open like a lily
                for side in (-1.0, 1.0):
                    leaf(f, tip - way * 0.75, math.atan2(way[1], way[0]) + side * 1.0, 0.78, 0.4, 2.0, base=9.5, lobes=0)
            blob(f, tip, 0.27, 0.27, 3.0, base=10.5)
        shape(f, [(cx - 2.2, 12.7), (cx + 2.2, 12.7), (cx + 2.5, 13.6), (cx - 2.5, 13.6)], 12.5, 0.1, round_across=0.3)
        for x in (-1.45, 0.0, 1.45):
            shape(f, [(cx + x - 0.3, 13.15), (cx + x, 12.9), (cx + x + 0.3, 13.15), (cx + x, 13.4)], 14.0, 0.12)
        for y in (12.8, 13.5):
            cut(f, [(cx - 2.4, y), (cx + 2.4, y)], 0.06, 0.6)

    return sized(draw, 16.4, 17.2, size, step, mirror=False)


def raven(size=TALL["raven"], step=STEP) -> Field:
    def draw(f):
        for k, (angle, long) in enumerate(((-52, 3.2), (-65, 3.8), (-78, 4.3), (-90, 4.6))):       # the tail, a wedge
            leaf(f, (0.15, 5.2), math.radians(angle), long, 1.3, 1.5, base=0.5 + 0.5 * k, feather=True)
        shank = curve([(1.5, 4.9), (2.0, 4.0), (2.7, 3.3)])
        wire(f, shank, np.linspace(0.3, 0.16, len(shank)), 3.2)
        for angle in (-15, -55, -100, 160):                     # the foot's claws
            a = math.radians(angle)
            claw = curve([(2.7, 3.3), (2.7 + 0.7 * math.cos(a), 3.3 + 0.7 * math.sin(a)), (2.7 + 1.15 * math.cos(a - 0.5), 3.3 + 1.15 * math.sin(a - 0.5))], 2)
            wire(f, claw, np.linspace(0.16, 0.03, len(claw)), np.linspace(2.8, 1.2, len(claw)))
        shoulder, elbow, wrist = np.array((1.4, 9.4)), np.array((3.5, 11.2)), np.array((5.6, 12.0))
        arm = curve([shoulder, elbow, wrist], 2)
        along = lambda t: np.array((np.interp(t, np.linspace(0, 1, len(arm)), arm[:, 0]), np.interp(t, np.linspace(0, 1, len(arm)), arm[:, 1])))  # noqa: E731
        for k in range(7):                                    # the long feathers of the arm, from the body outward
            t = 0.1 + 0.8 * k / 6
            leaf(f, along(t) - (0, 0.3), math.radians(-84 + 46 * t), 4.3 - 0.6 * (1 - t), 1.05, 1.5, base=0.8 + 0.12 * k, feather=True)
        for k, angle in enumerate((-36, -19, -2, 15, 32, 50, 68)):       # the hand's feathers, spread like fingers
            leaf(f, wrist - (0.2, 0.1), math.radians(angle), 4.5 - 0.012 * abs(angle - 20), 0.95, 1.6, base=1.7 + 0.15 * k, feather=True)
        for row, (long, lift, count) in enumerate(((1.9, 3.2, 9), (1.25, 4.0, 8))):                   # two rows of short ones over them
            for k in range(count):
                t = 0.04 + 0.92 * k / (count - 1)
                leaf(f, along(t) + (0, 0.1 * row), math.radians(-78 + 60 * t), long, 0.85, 1.3, base=lift + 0.05 * k, feather=True)
        wire(f, arm, np.linspace(0.42, 0.26, len(arm)), 2.2, base=4.4)
        blob(f, (1.25, 5.5), 0.85, 1.35, 5.5, angle=math.radians(25), soft=1.0)                     # the thigh
        blob(f, (0.0, 7.7), 2.1, 3.3, 8.5, soft=1.5)
        neck = curve([(0.55, 9.9), (1.15, 11.6), (1.75, 12.6), (2.15, 13.3)], 2)
        wire(f, neck, np.linspace(1.0, 0.72, len(neck)), np.linspace(7.5, 6.5, len(neck)), soft=1.2)
        blob(f, (2.3, 13.55), 1.0, 0.86, 7.6, soft=1.0)
        beak = curve([(2.95, 13.75), (3.75, 13.72), (4.35, 13.5), (4.62, 13.12)], 2)
        wire(f, beak, np.linspace(0.44, 0.05, len(beak)), np.linspace(6.8, 3.0, len(beak)))
        wire(f, [(2.9, 13.3), (3.6, 13.2), (4.15, 13.05)], (0.2, 0.14, 0.04), (4.5, 3.5, 2.0))
        cut(f, [(2.9, 13.47), (3.7, 13.42), (4.3, 13.2)], 0.07, 1.4)
        pit(f, (2.5, 13.78), 0.2, 2.2)
        blob(f, (2.5, 13.78), 0.11, 0.11, 1.0, base=over(f, (2.5, 13.78)))
        for row, y in enumerate(np.arange(10.2, 4.9, -0.62)):  # the body's feathers lie like scales, each on the body's own round
            for x in np.arange(0.0 if row % 2 else 0.36, 1.9, 0.72):
                high = over(f, (x, y - 0.3))
                if high > 2.5:
                    leaf(f, (x, y), math.radians(-90 + 9 * x), 0.95, 0.66, 0.9, base=high - 0.25, feather=True)
        for k, at in enumerate(((1.1, 11.9), (1.45, 12.35), (1.75, 12.75), (1.55, 11.5), (1.95, 12.2))):   # the throat's hackles
            leaf(f, at, math.radians(-62 - 6 * k), 1.05, 0.5, 1.0, base=over(f, at) - 0.2, feather=True)

    return sized(draw, 9.9, 16.5, size, step, mirror=True)


def hollow(f, corners, floor, bevel=0.07):
    """A hard-edged dark hollow: an eye socket, an open mouth. Its floor lies `floor` mm over the plate and is not gilded."""
    cutter = Field(f.wide, f.tall, f.step)
    shape(cutter, corners, 1.0, bevel, gold=0.0)
    f.h = np.where(cutter.h > 0, np.minimum(f.h, f.h * (1 - cutter.h) + floor * cutter.h), f.h)
    f.ground = np.maximum(f.ground, (cutter.h > 0.6).astype(np.float32))


def lock(f, points, wide, high, low=2.2, strands=3):
    """A lock of hair: separate strands side by side, each a hard ridge, that run together into one point."""
    line = curve(points, 3)
    t = np.linspace(0, 1, len(line))
    way = np.gradient(line, axis=0)
    beside = np.stack((-way[:, 1], way[:, 0]), 1) / np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9)
    taper = (1 - t) ** 0.7
    for k in range(strands):
        off = (k - (strands - 1) / 2) / max(1, strands - 1)
        strand = line + beside * (off * wide * 1.15 * taper)[:, None]
        wire(f, strand, 0.62 * wide / strands ** 0.5 * taper + 0.05, (high - (high - low) * t) * (1.0 - 0.12 * abs(off)), edge=0.75)


def beast(size=TALL["beast"], step=STEP, horns: bool = True) -> Field:
    """The horned beast that bites a ring, as cast and chased metal: hard ridges, dark hollows, nothing modelled soft.
    Without `horns` it is the face alone, for where the horns are real ones."""

    def draw(f):
        ring = np.array((0.0, 3.55)) + 2.9 * np.stack((np.sin(np.linspace(0, math.pi, 50)), np.cos(np.linspace(0, math.pi, 50))), 1)
        wire(f, ring, 0.5, 9.0, twist=0.95)
        for k, (start, bend, end) in enumerate((((2.9, 12.0), (4.7, 12.3), (5.9, 11.2)), ((3.3, 11.2), (5.1, 11.0), (5.9, 9.6)), ((3.5, 10.3), (5.2, 9.7), (5.5, 8.2)),
                                                ((3.5, 9.4), (4.9, 8.4), (4.9, 6.9)), ((3.3, 8.5), (4.4, 7.4), (4.1, 5.9)), ((2.9, 7.7), (3.7, 6.6), (3.3, 5.2)),
                                                ((2.4, 7.2), (3.0, 6.3), (2.55, 4.9)))):       # the mane: seven locks a side, three strands each
            lock(f, [start, bend, end], 0.62 - 0.03 * k, 8.5 - 0.5 * k)
        leaf(f, (2.9, 12.5), math.radians(28), 2.3, 1.15, 4.0, base=2.5, lobes=0)                    # the ear, behind the horn
        if horns:
            horn = curve([(2.0, 13.25), (3.5, 13.75), (5.3, 14.1), (6.7, 14.8), (7.55, 15.9), (7.45, 17.0)], 3)
            t = np.linspace(0, 1, len(horn))
            wire(f, horn, 0.95 * (1 - t) ** 0.8 + 0.07, 13.0 - 7.5 * t, ribs=0.5)
        blob(f, (0.0, 11.0), 3.3, 3.5, 11.5, soft=1.0)                                              # the skull
        blob(f, (2.35, 8.9), 1.35, 1.7, 6.0, soft=0.8, power=0.35)                                              # the cheek, low: it is hollow
        wire(f, curve([(2.15, 7.35), (3.0, 8.1), (3.45, 9.5), (3.4, 10.6)], 2), (0.34, 0.42, 0.45, 0.42, 0.4, 0.38, 0.36, 0.34, 0.3, 0.3), 10.5, edge=0.6)   # the jaw's corner
        wire(f, curve([(0.95, 9.75), (2.3, 10.05), (3.35, 10.85)], 2), 0.5, np.linspace(12.5, 11.0, 6), edge=0.7)    # the cheekbone, a hard edge over the hollow
        pit(f, (2.3, 8.8), 0.7, 3.2)
        blob(f, (0.0, 5.25), 1.4, 0.72, 10.5, soft=0.5)                                             # the chin, inside the ring
        wire(f, curve([(0.0, 5.95), (1.0, 5.9), (1.55, 5.6)], 2), (0.24, 0.24, 0.22, 0.2, 0.16, 0.1), 11.5, edge=0.5)      # the lower lip
        blob(f, (0.0, 9.05), 1.7, 1.9, 14.0, soft=0.8, power=0.3)                                              # the muzzle
        wire(f, [(0.0, 11.3), (0.0, 8.6)], (0.75, 1.0), (15.5, 17.0), edge=0.3)                    # the nose's bridge
        for k in range(3):                                                                          # the snarl: three folds beside the bridge, a deep cut under each
            y = 10.25 - 0.47 * k
            fold = curve([(0.42, y + 0.12), (1.0, y), (1.6, y - 0.4)], 2)
            wire(f, fold, np.linspace(0.2, 0.1, len(fold)), 1.5, base=over(f, (0.95, y)) - 0.2, edge=0.8)
            cut(f, fold - (0.0, 0.2), 0.12, 1.6)
        wire(f, curve([(0.0, 7.22), (0.9, 7.1), (1.65, 7.3), (2.15, 7.95)], 2), (0.3, 0.32, 0.34, 0.34, 0.3, 0.26, 0.22, 0.16, 0.12, 0.1), 15.0, edge=0.5)   # the lip, drawn up
        shape(f, [(0.0, 8.8), (0.7, 8.68), (1.12, 8.1), (0.86, 7.5), (0.0, 7.38)], 18.0, 0.2)       # the nose: a flat pad with hard sides
        cut(f, curve([(0.4, 7.6), (0.74, 7.74), (0.98, 8.12)], 2), 0.26, 4.5)        # the nostril
        cut(f, [(0.0, 7.36), (0.0, 6.95)], 0.08, 1.5)
        for foot, tip, thick, high in (((1.32, 7.25), (1.18, 5.2), 0.47, 15.5), ((0.6, 5.7), (0.7, 7.05), 0.36, 13.5)):      # FOUR FANGS over the ring: two down, two up
            fang = curve([foot, 0.5 * (np.array(foot) + tip) + (0.07, 0.0), tip], 2)
            wire(f, fang, np.linspace(thick, 0.03, len(fang)), np.linspace(high, high - 4.0, len(fang)), edge=0.45)
        wire(f, curve([(0.18, 11.15), (1.1, 11.6), (2.4, 12.25), (3.3, 12.1)], 2), (0.5, 0.56, 0.6, 0.6, 0.56, 0.5, 0.44, 0.4, 0.34, 0.3), np.linspace(17.5, 13.0, 10), edge=0.75)  # the brow, a bony ridge
        socket = [(0.72, 10.92), (1.45, 11.3), (2.45, 11.42), (2.85, 10.95), (2.1, 10.5), (1.2, 10.45)]
        hollow(f, socket, 4.5)                                                                     # the eye: a dark hollow under the brow
        rim = curve([socket[0], socket[5], socket[4], socket[3]], 2)
        wire(f, rim, 0.07, 1.3, base=10.0)                                                         # its lower lid, a thin rim
        blob(f, (1.75, 10.86), 0.27, 0.2, 2.2, base=5.0)                                           # and the eye in it
        wire(f, [(0.0, 12.5), (0.0, 14.35)], (0.3, 0.42, 0.3), (12.5, 13.5, 11.5), edge=0.8)                    # a crest of bone up the forehead
        for marks, deep in (([(0.5, 12.3), (1.5, 12.75), (2.6, 13.1)], 1.0), ([(0.6, 13.0), (1.2, 13.6), (1.3, 14.2)], 0.8), ([(2.4, 9.4), (3.0, 8.9), (3.1, 8.1)], 0.7)):
            cut(f, curve(marks, 2), 0.09, deep)                                                    # a frown, and a few strokes of the chisel
        cut(f, curve([(2.55, 12.75), (3.3, 13.1), (3.9, 13.05)], 2), 0.1, 1.2)                      # the ear's hollow

    return sized(draw, 8.7, 17.5, size, step, mirror=True)


CRESTS = {"tower": tower, "raven": raven, "beast": beast}


def drawing(f: Field, points: int = 700):
    """The crest as a flat drawing on paper: ink where the form turns, a wash where it is gold. [rows, columns, 3] bytes."""
    every = max(1, f.h.shape[0] // points)
    h, gold = blur(f.h, every * 0.6)[::every, ::every], f.gold[::every, ::every]
    gy, gx = np.gradient(h)
    oy, ox = np.gradient(blur(gold, 1))
    ink = np.clip(step(0.08, 0.55, np.hypot(gx, gy)) + step(0.1, 0.3, np.hypot(ox, oy)), 0, 1)
    shade = np.clip(0.5 + 0.9 * (gx - gy), 0.0, 1.0)                       # lit from the upper left, as an engraver hatches
    wash = np.array((205, 176, 118), np.float32) * (0.72 + 0.4 * shade[..., None])
    paper = np.array((232, 222, 198), np.float32)
    page = paper * (1 - gold[..., None]) + wash * gold[..., None]
    return np.clip(page * (1 - 0.88 * ink[..., None]), 0, 255).astype(np.uint8)[::-1]


def relief(f: Field, cell: float = 0.3, most: int = 2500, like: Field | None = None):
    """The crest as a coarse net for real geometry: (places in the field [n, m, 2] cm, heights [n, m] mm, which cells are
    kept [n - 1, m - 1]). The net is made coarser until its triangles are no more than `most`.

    `like` is the same crest drawn once at the standard step: the net and its kept cells are then decided on IT, and only
    the heights are read from `f`. A picture's step follows the plate it is made for, and a cell at the crest's edge
    would be kept on one body and dropped on the next; so every body gets the same points and the same faces."""
    if like is not None:
        lattice, _, keep = relief(like, cell, most)
        n, m = lattice.shape[:2]
        cell = f.tall / (n - 1)
    while True:
        if like is None:
            n, m = int(f.tall / cell) + 1, int(f.wide / cell) + 1
        ys, xs = np.linspace(0, f.tall, n), np.linspace(0, f.wide, m)
        inner = np.clip(f.h, 0, None)                                      # the net lies INSIDE the form, or its slopes would stand out beyond the outline
        for axis in (0, 1):
            source = inner.copy()
            for shift in range(1, int(0.8 * cell / f.step) + 1):
                inner = np.minimum(inner, np.minimum(np.roll(source, shift, axis), np.roll(source, -shift, axis)))
        smooth = blur(inner, 0.3 * cell / f.step)
        rows = np.clip((ys / f.step).astype(int), 0, f.h.shape[0] - 1)
        cols = np.clip((xs / f.step).astype(int), 0, f.h.shape[1] - 1)
        high = smooth[np.ix_(rows, cols)]
        if like is not None:
            return np.stack(np.meshgrid(xs, ys), -1), high, keep
        full = (high > 0.35)
        keep = full[:-1, :-1] | full[1:, :-1] | full[:-1, 1:] | full[1:, 1:]
        if 2 * int(keep.sum()) <= most:
            return np.stack(np.meshgrid(xs, ys), -1), high, keep
        cell *= 1.06
