"""The rings, necklaces and relics: 18 small pieces, each a model of its own that is seen only as its picture in the inventory.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/small_pieces.py --
    B take <folder> [row names]                     each piece's picture, 1024 dots, `<folder>/<row name>.png`
    python tools/models/small_pieces.py shrink <folder> <out> [row names]      `<out>/T_Item_<row name>.png`, 256 dots (no Blender)
    python tools/models/small_pieces.py sheet <out> <file> [other pictures]    one sheet of all: 256, 96 and 48 dots on a cell's ground

A recipe builds its piece in the scene, about 10 units high, and answers how it is turned to the eye: (turn, lean, roll) in degrees, see
`small_kit.shot`. A cell of the inventory is a square, a relic's as well, so a relic stands upright and fills its height. NO TWO ALIKE IN OUTLINE.
"""

from __future__ import annotations

import math
import pathlib
import sys
import traceback

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

TWO = 2 * math.pi


def notch(x, at, wide):
    """A cut with flat sides: 1 at its bottom, 0 beside it."""
    return np.clip(1 - np.abs(x - at) / wide, 0, 1)


def off_top(s):
    """How far round a hoop from its top, 0 at the top and 1 at the bottom, with its sign."""
    return (np.asarray(s) + 0.5) % 1.0 * 2 - 1


# rings ---------------------------------------------------------------------------------------------------------------


def ring_band():
    """PLAIN: a broad iron band out of a smith's scrap, faceted by the hammer, three deep notches filed into it."""
    from small_kit import hoop, noise

    def forged(q):
        outer = np.clip(q["u"] / 0.3, 0, 1)
        way = off_top(q["s"]) * math.pi * 4.4
        rng, places = np.random.default_rng(5), np.stack((way, q["v"]), -1)
        far = np.full(way.shape, 9.0)
        for blow in np.stack((rng.uniform(-14, 14, 190), rng.uniform(-2, 2, 190)), 1):      # each blow left a shallow dent, and ridges stand between them
            far = np.minimum(far, ((places - blow) ** 2).sum(-1))
        high = 0.17 * np.minimum(far, 1.0) * outer + 0.05 * noise(q["p"], 1.6, 8)
        bare = np.zeros_like(high)
        for at, lean, deep in ((-1.75, 0.10, 0.56), (0.0, -0.06, 0.64), (1.7, 0.04, 0.58)):
            cut = notch(way + lean * q["v"], at, 0.52) * outer
            high = high - deep * cut
            bare = np.maximum(bare, (cut > 0.04) * (cut < 0.75))
        return high, {"cut": 0.22 * bare}

    hoop("band", "iron", 4.3, lambda s: 0.50 + 0.05 * np.cos(TWO * s), lambda s: 1.85 + 0.10 * np.sin(5 * TWO * s) + 0.12 * np.cos(TWO * s), forged, power=6, sides=170)
    return 38, 34, 24


def ring_signet():
    """RICH: heavy old gold, our horned beast sunk into an oval of black stone, filigree on the shoulders."""
    import crests
    import ornament as orn
    from small_kit import hoop, lathe, mesh, noise, read, rope

    strip = orn.band(16.2, 5.4, 11, axis=False)
    top = 5.35

    def shoulders(q):
        outer = np.clip(q["u"] / 0.25, 0, 1)
        d = np.abs(off_top(q["s"])) * math.pi * 4.3
        wide = np.abs(q["v"]).max(axis=1, keepdims=True)
        across = (q["v"] / wide * 0.5 + 0.5) * 5.4
        high, gold, ground = read(strip, np.where(off_top(q["s"]) > 0, d - 1.6, d - 1.2) * 1.89, across)
        fade = np.clip((9.4 - d) / 0.5, 0, 1) * outer
        return (high * 0.62) * fade + 0.03 * noise(q["p"], 1.2, 2), {"deep": np.maximum(ground * fade, 0.55 * np.clip((np.abs(q["v"]) / wide - 0.80) / 0.1, 0, 1) * (d < 10))}

    hoop("hoop", "gold", 4.3, lambda s: 0.40 + 0.30 * np.exp(-(off_top(s) / 0.35) ** 2), lambda s: 0.85 + 1.75 * np.exp(-(np.abs(off_top(s)) / 0.40) ** 2.4), shoulders, power=4.5, sides=190)
    squash = (0.86, 1.0)
    lathe("bezel", "gold", [(0.1, 3.9), (2.0, 4.0), (2.7, 4.6), (3.35, 5.0), (3.45, top + 0.12), (3.3, top + 0.30), (3.02, top + 0.26), (2.96, top - 0.12), (0.1, top - 0.14)],
          squash=squash, sides=260, gap=0.04, detail=lambda q: (0.02 * noise(np.stack((q["r"] * np.cos(q["a"]), q["r"] * np.sin(q["a"]), q["z"]), -1), 0.7, 5), {}))
    a = np.linspace(0, TWO, 400, endpoint=False)
    rope("cord", "gold", np.stack((3.50 * np.cos(a) * squash[0], 3.50 * np.sin(a), np.full(400, top - 0.02)), 1), 0.13, strands=2, pitch=0.42, closed=True, up=(0, 0, 1))
    beads = np.stack((3.17 * np.cos(a[::5]) * squash[0], 3.17 * np.sin(a[::5]), np.full(80, top + 0.27)), 1)
    for k, at in enumerate(beads):
        lathe(f"bead {k}", "gold", [(0.0, -0.1), (0.075, -0.03), (0.085, 0.03), (0.05, 0.08), (0.0, 0.09)], at=at, sides=14, gap=0.03)
    head = crests.beast(size=5.1, step=0.02)
    n = 330
    r = np.linspace(0, 1, n)
    x, y = np.outer(r, np.cos(np.linspace(0, TWO, 720, endpoint=False))) * 2.97 * squash[0], np.outer(r, np.sin(np.linspace(0, TWO, 720, endpoint=False))) * 2.97
    high, gold, ground = read(head, x + head.wide / 2, y + head.tall / 2 - 0.05)
    there = np.clip(high / 0.03, 0, 1)
    z = top + 0.02 - 0.06 * there + 0.22 * high + 0.05 * (1 - r[:, None] ** 2)
    from small_kit import grid_faces
    mesh("stone", "onyx", np.stack((x, y, z), -1), grid_faces(n, 720, True), {"gold": there * (1 - 0.9 * ground), "deep": 0.8 * ground * there})
    return 15, 52, 0


def ring_loop():
    """WORKED: two thick strands of bronze round each other, a dark red stone held by four claws."""
    from small_kit import circle, lathe, rope, spline, stone, sweep

    rope("hoop", "bronze", circle(4.1), 0.80, strands=2, pitch=3.0, closed=True, sides=40, tight=0.60, phase=0.7)
    top = 4.9
    lathe("cup", "bronze", [(0.05, top - 0.5), (1.2, top - 0.35), (1.8, top + 0.35), (2.20, top + 1.0), (2.24, top + 1.30), (2.08, top + 1.36), (1.95, top + 1.1), (0.05, top + 0.0)],
          sides=220, detail=lambda q: (0.05 * np.sin(q["a"] * 26) * np.clip(q["out"], 0, 1) * (q["z"] < top + 0.95), {}))
    stone("garnet", "garnet", "round", (0, 0, top + 1.34), 2.05, (0, 0, 12), foil="foil red", leaf=0.72)
    for k in range(4):
        a = math.radians(45 + 90 * k)
        way = np.array((math.cos(a), math.sin(a), 0))
        line = spline([way * r + (0, 0, z) for r, z in ((1.25, top - 0.1), (1.95, top + 0.55), (2.28, top + 1.25), (2.05, top + 1.66), (1.55, top + 1.80))], 40)
        sweep(f"claw {k}", "bronze", line, lambda s: 0.21 * (1 - 0.45 * s), lambda s: 0.25 * (1 - 0.5 * s ** 2), power=2.6, up=way)
    return 32, 38, 18


def ring_circle():
    """WORKED: thin silver, worn, two lines and small strokes cut round it; a square blue stone stands high over it in a cage of four posts."""
    from small_kit import hoop, lathe, spline, stone, sweep

    def engraved(q):
        outer = np.clip(q["u"] / 0.12, 0, 1)
        d = np.abs(off_top(q["s"])) * math.pi * 4.3
        lines = notch(np.abs(q["v"]), 0.52, 0.08)
        strokes = notch((d + 0.5 * np.abs(q["v"])) % 0.52, 0.26, 0.09) * (np.abs(q["v"]) < 0.42)
        cut = np.maximum(lines, strokes) * outer * (d > 1.5)
        return -0.085 * cut, {"deep": 0.9 * cut}

    hoop("hoop", "silver", 4.0, lambda s: 0.27 + 0.10 * np.exp(-(off_top(s) / 0.2) ** 2), lambda s: 0.70 + 0.35 * np.exp(-(off_top(s) / 0.4) ** 2), engraved, power=4, sides=110)
    top = 6.0
    for x, y in ((1, 1), (1, -1), (-1, 1), (-1, -1)):                     # the posts begin on the hoop's shoulders and bend over the stone's corners
        line = spline([(2.35 * x, 0.45 * y, 3.45), (1.95 * x, 0.95 * y, 4.35), (1.70 * x, 1.55 * y, top - 0.7), (1.80 * x, 1.80 * y, top + 0.05), (1.60 * x, 1.60 * y, top + 0.45), (1.20 * x, 1.20 * y, top + 0.50)], 60)
        sweep(f"post {x} {y}", "silver", line, lambda s: 0.22 - 0.07 * s, sides=24, gap=0.04)
    a = np.linspace(0, TWO, 300, endpoint=False)
    k = (np.abs(np.cos(a)) ** 9 + np.abs(np.sin(a)) ** 9) ** (-1 / 9)
    box = np.stack((np.cos(a) * k, np.sin(a) * k, np.zeros(300)), 1)
    for z, r, thick in ((top - 0.14, 1.88, 0.12), (top - 0.95, 1.55, 0.11)):
        sweep(f"rail {z}", "silver", box * (r, r, 1) + (0, 0, z), thick, thick * 1.5, closed=True, sides=24, power=3, up=(0, 0, 1))
    lathe("seat", "silver", [(0.02, 3.8), (1.5, 3.9), (1.25, top - 1.7), (1.55, top - 1.0), (0.9, top - 0.75), (0.02, top - 0.7)], sides=120, detail=lambda q: (0.06 * np.cos(12 * q["a"]) * (q["r"] > 1.0), {}))
    stone("sapphire", "sapphire", "square", (0, 0, top + 0.10), 1.98, foil="foil blue", leaf=0.74)
    return 30, 24, 20


def ring_coil():
    """WORKED: the spine of a small beast wound twice round the finger, its skull at the upper end."""
    from field import Ball, Cone, Field, Tube
    from small_kit import carved, even, frames, kit

    f = Field((-0.75, -1.1, -0.75), (0.75, 1.1, 1.5), 0.03, far=0.8)      # one bone of it: +X along the spine, +Z outward
    f.add(Cone((-0.34, 0, 0), (0.34, 0, 0), 0.40, 0.44), 0.05)
    f.cut(Ball((0, 0, -0.62), (0.26, 0.6, 0.35)), 0.15)
    f.add(Tube([(0.05, 0, 0.3), (-0.12, 0, 0.8), (-0.42, 0, 1.22)], (0.20, 0.14, 0.07)), 0.18)
    for y in (-1, 1):
        f.add(Tube([(0.0, 0.3 * y, 0.05), (-0.1, 0.68 * y, 0.0), (-0.30, 0.95 * y, -0.12)], (0.19, 0.13, 0.08)), 0.18)
        f.add(Tube([(-0.35, 0.22 * y, 0.42), (0.40, 0.26 * y, 0.40)], (0.10, 0.12)), 0.12)
    first = carved("bone 0", "bone", f, rough=((0.25, 0.02),))
    turns, long = 2.02, 0.86
    t = np.linspace(0, 1, 4000)
    a = TWO * turns * t - 0.35
    r = 3.85 + 0.12 * np.sin(5 * a)
    line = np.stack((np.sin(a) * r, 1.15 - 2.25 * t + 0.1 * np.sin(3 * a), np.cos(a) * r), 1)
    line = even(line, long)
    out = np.stack((line[:, 0], 0 * line[:, 0], line[:, 2]), 1)
    along, ups, side = frames(line, out)
    import bpy
    for k in range(len(line) - 1):
        thing = first if k == 0 else bpy.data.objects.new(f"bone {k}", first.data)
        if k:
            bpy.context.scene.collection.objects.link(thing)
        big = float(np.interp(k / len(line), (0, 0.35, 1), (0.42, 0.98, 1.06)))          # thin at the tail
        axes = np.stack((along[k], side[k] * (1 + 0.05 * math.sin(k * 2.3)), ups[k]), 1) * big
        thing.matrix_world = kit.Matrix([(*row, w) for row, w in zip(axes, line[k], strict=True)] + [(0, 0, 0, 1)])
    end = line[-1]
    beast_skull("skull", end + along[-1] * 1.30 + ups[-1] * 0.30, along[-1] - 0.05 * ups[-1], ups[-1], 1.50)
    return 26, 24, 14


def beast_skull(name, at, ahead, up, size):
    """A small hunter's skull, long in the jaw, with its fangs: `ahead` is where its nose points."""
    from field import Ball, Cone, Field, Tube
    from small_kit import carved, unit

    f = Field((-1.8, -1.3, -1.15), (2.0, 1.3, 1.1), 0.024, far=0.8)
    f.add(Ball((-0.65, 0, 0.12), (1.02, 0.78, 0.68)), 0.1)
    f.add(Cone((0.15, 0, 0.10), (1.62, 0, -0.10), 0.52, 0.27), 0.35)
    f.add(Tube([(-1.45, 0, 0.45), (-0.7, 0, 0.86), (0.05, 0, 0.62)], (0.07, 0.09, 0.05)), 0.2)
    for y in (-1, 1):
        f.add(Tube([(0.85, 0.36 * y, -0.18), (0.35, 0.80 * y, -0.20), (-0.35, 1.0 * y, -0.12), (-1.0, 0.72 * y, -0.05)], (0.16, 0.14, 0.12, 0.12)), 0.15)
        f.add(Tube([(0.62, 0.30 * y, 0.42), (0.30, 0.56 * y, 0.52), (0.02, 0.74 * y, 0.38)], (0.09, 0.12, 0.06)), 0.12)     # the brow over the eye
        f.cut(Ball((0.36, 0.60 * y, 0.16), (0.40, 0.46, 0.33)), 0.05)
        f.cut(Ball((-0.42, 0.95 * y, 0.22), (0.46, 0.26, 0.26)), 0.15)
        f.cut(Ball((1.62, 0.13 * y, 0.06), (0.24, 0.10, 0.13)), 0.05)
        f.add(Cone((1.40, 0.21 * y, -0.30), (1.50, 0.25 * y, -0.92), 0.12, 0.02), 0.05)                       # the fang
        for k in range(5):
            f.add(Cone((1.15 - 0.24 * k, (0.27 + 0.03 * k) * y, -0.30), (1.13 - 0.24 * k, (0.28 + 0.03 * k) * y, -0.52), 0.10, 0.03), 0.03)
        f.add(Tube([(-0.55, 0.72 * y, -0.42), (-0.3, 0.68 * y, -0.86), (0.6, 0.36 * y, -0.90), (1.42, 0.14 * y, -0.84)], (0.12, 0.15, 0.12, 0.11)), 0.1)   # the lower jaw
        f.add(Cone((1.36, 0.14 * y, -0.78), (1.44, 0.18 * y, -0.42), 0.09, 0.02), 0.04)
        for k in range(4):
            f.add(Cone((1.05 - 0.26 * k, (0.24 + 0.06 * k) * y, -0.80), (1.03 - 0.26 * k, (0.25 + 0.06 * k) * y, -0.62), 0.08, 0.03), 0.03)
    x, z = unit(ahead), np.asarray(up, float)
    z = unit(z - x * (z @ x))
    axes = np.stack((x, np.cross(z, x), z), 1) * size

    def masks(p, away):
        eyes = np.linalg.norm((np.abs(p) * (0, 1, 0) + p * (1, 0, 1) - (0.36, 0.52, 0.16)) / (0.42, 0.42, 0.35), axis=1)
        nose = np.linalg.norm((p - (1.66, 0, 0.06)) / (0.2, 0.22, 0.16), axis=1)
        return {"deep": np.maximum(np.clip(3.0 - 2.6 * eyes, 0, 1), np.clip(2.0 - 2.0 * nose, 0, 1)), "tint": np.clip(0.4 - 1.2 * (p[:, 2] < -0.2), -1, 1)}

    return carved(name, "bone", f, masks, rough=((0.3, 0.02),), move=lambda p: p @ axes.T + np.asarray(at))


def ring_halo():
    """WORKED: a band of silver, a domed moonstone on it, and round the stone a close crown of short gold rays with small clear stones between them."""
    from small_kit import hoop, lathe, rope, stone, sweep, turned

    def shoulders(q):                                                     # two grooves that run up the shoulders and part there
        d = np.abs(off_top(q["s"]))
        cut = notch(np.abs(q["v"]), 0.24 + 0.22 * np.exp(-((d / 0.3) ** 2)), 0.08) * np.clip(q["u"] / 0.12, 0, 1) * (d < 0.62)
        return -0.09 * cut, {"deep": 0.9 * cut}

    hoop("band", "silver", 3.85, lambda s: 0.34 + 0.14 * np.exp(-(off_top(s) / 0.25) ** 2), lambda s: 0.72 + 0.62 * np.exp(-(off_top(s) / 0.26) ** 2), shoulders, power=3.2, sides=120)
    top = 5.35
    # the basket the crown stands on, fluted, wider toward the stone
    lathe("basket", "silver", [(0.05, 3.7), (1.15, 3.75), (1.05, 4.15), (1.30, 4.6), (1.95, top - 0.12), (2.02, top + 0.02), (1.7, top + 0.06), (0.05, top + 0.02)], sides=240,
          detail=lambda q: (0.09 * np.cos(14 * q["a"]) * np.clip(q["out"], 0, 1) * (q["z"] < top - 0.2), {"deep": np.clip(-0.9 * np.cos(14 * q["a"]), 0, 1) * (q["z"] < top - 0.2)}))
    lathe("bezel", "silver", [(1.50, top - 0.1), (1.86, top), (1.80, top + 0.38), (1.66, top + 0.50), (1.55, top + 0.42), (1.50, top + 0.1)], sides=200)
    rope("bezel's cord", "gold", round_line(1.95, (0, 0, top + 0.10), (0, 0, 0)), 0.13, strands=2, pitch=0.40, closed=True)
    stone("moonstone", "moonstone", "dome", (0, 0, top + 0.20), 1.66)
    count, rise = 14, 0.20
    for k, far in enumerate((3.75, 3.25, 3.55, 3.10, 3.70, 3.30, 3.50, 3.15, 3.80, 3.20, 3.60, 3.10, 3.65, 3.25)):
        a = TWO * k / count
        way = np.array((math.cos(a), math.sin(a), rise))
        line = [way * r + (0, 0, top - 0.42) for r in (1.75, 2.4, far)]
        sweep(f"ray {k}", "gold", line, lambda s: 0.17 * (1 - s) ** 0.6 + 0.015, lambda s: 0.38 * (1 - s) ** 0.75 + 0.015, power=1.25, sides=28, up=(0, 0, 1), gap=0.03)
        a += TWO / count / 2
        at = np.array((2.36 * math.cos(a), 2.36 * math.sin(a), top + 0.08))
        lathe(f"collet {k}", "gold", [(0.02, -0.42), (0.22, -0.36), (0.36, 0.0), (0.37, 0.10), (0.30, 0.12), (0.26, 0.02)], at=at, sides=40, gap=0.03)
        stone(f"small stone {k}", "crystal", "round", at + (0, 0, 0.09), 0.31, foil="foil white", leaf=0.82)
    for k in range(4):                                                    # four small claws over the dome's rim
        a = math.radians(45 + 90 * k)
        sweep(f"claw {k}", "silver", turned([(1.74, 0, top + 0.25), (1.62, 0, top + 0.68), (1.30, 0, top + 0.98)], 0, 0, math.degrees(a)), lambda s: 0.15 * (1 - 0.4 * s), sides=16)
    return 32, 42, 18


# necklaces -----------------------------------------------------------------------------------------------------------


def hung(look, left, right, high, spread, seed=1, long=0.72, wide=0.50, wire=0.085, sag=0.5):
    """A chain from the two sides of a pendant's eye up and apart, as it hangs from a neck."""
    from small_kit import chain, spline

    for k, (start, way) in enumerate(((left, -1), (right, 1))):
        start = np.asarray(start, float)
        end = np.array((way * spread, 1.2, high))
        middle = start * 0.55 + end * 0.45 + np.array((-way * sag, 0.3, -sag * 0.6))
        chain(f"chain {k}", look, spline((start, middle, end), 200), long, wide, wire, seed + k)


def filigreed(strip, r, a, inner, outer, start=0.0):
    """An ornament's strip bent round: (height, gold, ground) at places of a disc."""
    from small_kit import read

    k = (outer - inner) / strip.tall
    return read(strip, ((a + start) % TWO) / TWO * strip.wide, (outer - r) / k)


def disc(name, look, radius, shape, squash=(1.0, 1.0), at=(0, 0, 0), turn=(90, 0, 0), rows=260, around=900):
    """A plate whose height is worked out point by point: `shape(r, a, x, y)` answers the height and the masks. Its face looks at the eye."""
    from small_kit import grid_faces, mesh, turned

    r, a = np.meshgrid(np.linspace(0, radius, rows), np.linspace(0, TWO, around, endpoint=False), indexing="ij")
    x, y = r * np.cos(a), r * np.sin(a)
    high, masks = shape(r, a, x, y)
    p = np.stack((x * squash[0], y * squash[1], np.broadcast_to(high, r.shape)), -1)
    return mesh(name, look, turned(p.reshape(-1, 3), *turn, at=at), grid_faces(rows, around, True), masks)


def round_line(radius, at=(0, 0, 0), turn=(90, 0, 0), squash=(1.0, 1.0), count=400):
    from small_kit import turned

    a = np.linspace(0, TWO, count, endpoint=False)
    return turned(np.stack((np.cos(a) * radius * squash[0], np.sin(a) * radius * squash[1], np.zeros(count)), 1), *turn, at=at)


def necklace_amulet():
    """WORKED: a round of silver, filigree in a ring about a domed blue stone, eight small rounds at its edge."""
    import ornament as orn
    from small_kit import lathe, noise, rope, stone, sweep

    strip = orn.band(40.0, 5.1, 21)
    for layer in (strip.h, strip.gold, strip.ground):                     # its two ends run into each other
        layer[:, -20:] = layer[:, :20][:, ::-1]

    def face(r, a, x, y):
        high, gold, ground = filigreed(strip, r, a, 2.12, 3.62)
        return 0.30 + 0.85 * high + 0.02 * noise(np.stack((x, y, 0 * x), -1), 0.9, 3) - 0.10 * (r / 3.7) ** 4, {"deep": ground}

    disc("face", "silver", 3.66, face, rows=300, around=1500)
    lathe("rim", "silver", [(3.40, -0.35), (3.75, -0.40), (3.98, -0.15), (3.98, 0.20), (3.80, 0.36), (3.60, 0.30)], turn=(90, 0, 0), sides=240)
    rope("edge", "silver", round_line(3.86, (0, -0.33, 0)), 0.10, strands=2, pitch=0.33, closed=True)
    for k in range(8):
        a = TWO * k / 8 + TWO / 16
        at = (4.08 * math.cos(a), 0.0, 4.08 * math.sin(a))
        lathe(f"round {k}", "silver", [(0.02, -0.3), (0.42, -0.25), (0.55, 0.0), (0.42, 0.28), (0.02, 0.42)], at=at, turn=(90, 0, 0), sides=40)
        lathe(f"round's bead {k}", "gold", [(0.02, 0.3), (0.24, 0.32), (0.22, 0.5), (0.02, 0.62)], at=at, turn=(90, 0, 0), sides=30)
    lathe("setting", "silver", [(1.4, 0.2), (2.10, 0.3), (2.16, 0.62), (2.00, 0.80), (1.86, 0.68), (1.74, 0.4)], turn=(90, 0, 0), sides=140,
          detail=lambda q: (0.05 * np.cos(q["a"] * 28) * (q["r"] > 1.98), {}))
    stone("lapis", "lapis", "dome", (0, -0.50, 0), 1.88, (90, 0, 0))
    eye = (0, 0.0, 4.95)
    sweep("eye", "silver", round_line(0.55, eye, (90, 0, 0)), 0.17, closed=True, sides=20)
    lathe("eye's foot", "silver", [(0.02, 3.7), (0.55, 3.9), (0.34, 4.25), (0.45, 4.5), (0.02, 4.6)], sides=40)
    hung("silver", (-0.35, 0.05, 5.35), (0.35, 0.05, 5.35), 7.7, 3.4, 5, long=0.84, wide=0.58, wire=0.088)
    return 16, 8, 14


def necklace_pendant():
    """WORKED: a narrow drop of dark steel like a dagger's point, a red stone in it, bright along both edges; a fine chain."""
    from small_kit import lathe, rope, stone, sweep

    def ground(q):
        across = np.abs(q["v"]) / np.maximum(np.abs(q["v"]).max(axis=1, keepdims=True), 1e-6)
        fuller = notch(across, 0.0, 0.26) * np.clip((0.62 - q["s"]) / 0.1, 0, 1) * np.clip((q["s"] - 0.10) / 0.05, 0, 1)
        return -0.10 * fuller, {"cut": np.clip((across - 0.70) / 0.06, 0, 1), "deep": 0.8 * fuller}

    def half(s):
        return np.interp(s, (0, 0.05, 0.16, 0.30, 0.6, 0.85, 1.0), (0.60, 1.05, 1.68, 1.55, 1.08, 0.50, 0.015))

    sweep("drop", "black steel", np.array(((0, 0, 1.6), (0, 0, -8.0))), lambda s: 0.44 * half(s) ** 0.8, half, power=1.12, sides=140, up=(0, -1, 0), detail=ground, gap=0.04)
    sweep("edge", "silver", np.array(((0, 0, 1.52), (0, 0, -8.25))), lambda s: 0.27 * half(s) ** 0.8, lambda s: 1.13 * half(s), power=1.12, sides=140, up=(0, -1, 0), gap=0.03)      # ground bright on both sides
    lathe("collar", "black steel", [(0.35, 1.05), (0.72, 1.1), (0.80, 1.35), (0.55, 1.55), (0.62, 1.8), (0.40, 2.1), (0.30, 2.35), (0.02, 2.4)], sides=60, squash=(1.0, 0.8), gap=0.03)
    rope("collar's wire", "silver", round_line(0.80, (0, 0, 1.33), (0, 0, 0), (1.0, 0.8)), 0.09, strands=2, pitch=0.3, closed=True)
    for x in (-1, 1):                                                     # two small thorns beside it, a guard no longer than a nail
        sweep(f"thorn {x}", "black steel", [(0.4 * x, 0, 1.42), (1.40 * x, 0, 1.62), (2.25 * x, 0, 1.25), (2.65 * x, 0, 0.35)], lambda s: 0.30 * (1 - s) ** 0.7 + 0.015, sides=20)
    stone("garnet", "light garnet", "round", (0, -0.88, -0.35), 0.98, (90, 0, 20), foil="foil red", leaf=0.86)
    lathe("garnet's seat", "silver", [(0.02, 0.1), (1.04, 0.2), (1.15, 0.74), (1.03, 0.86), (0.92, 0.70)], at=(0, 0, -0.35), turn=(90, 0, 0), sides=60, gap=0.03)
    sweep("eye", "black steel", round_line(0.42, (0, 0, 2.72), (90, 0, 90)), 0.12, closed=True, sides=18)
    hung("silver", (-0.12, 0, 2.95), (0.12, 0, 2.95), 5.4, 2.9, 3, long=0.62, wide=0.44, wire=0.085, sag=0.35)
    return 14, 6, 28


def beast_head(name, look, at, ahead, up, size, horns="gold"):
    """The head of the horned beast at a bar's end, cast in one piece with it: `ahead` is where its muzzle points."""
    from field import Ball, Cone, Field, Tube, spline
    from small_kit import carved, sweep, unit

    f = Field((-1.6, -1.35, -1.25), (2.05, 1.35, 1.35), 0.024, far=0.9)
    f.add(Cone((-1.3, 0, 0), (0.0, 0, 0.0), 0.98, 0.80), 0.1)
    f.add(Cone((0.1, 0, 0.12), (1.35, 0, -0.02), 0.72, 0.46), 0.3)
    f.add(Ball((1.42, 0, 0.12), (0.42, 0.44, 0.32)), 0.12)                                                     # the nose
    f.add(Cone((0.0, 0, -0.45), (1.25, 0, -0.58), 0.40, 0.26), 0.12)                                             # the lower jaw
    f.cut(Tube([(0.45, 0, -0.30), (1.2, 0, -0.28), (2.0, 0, -0.30)], (0.10, 0.17, 0.24)), 0.05)                   # the mouth, open
    for y in (-1, 1):
        f.cut(Tube([(0.40, 0.8 * y, -0.27), (1.1, 0.62 * y, -0.28), (1.9, 0.4 * y, -0.28)], (0.08, 0.16, 0.2)), 0.05)
        f.add(Tube([(1.02, 0.18 * y, 0.52), (0.45, 0.42 * y, 0.70), (0.0, 0.78 * y, 0.60)], (0.13, 0.21, 0.13)), 0.08)   # the brow
        f.cut(Ball((0.48, 0.66 * y, 0.36), (0.27, 0.24, 0.17), (0, 0, -20 * y)), 0.05)
        f.add(Ball((0.50, 0.55 * y, 0.34), 0.13), 0.02)
        f.cut(Ball((1.70, 0.20 * y, 0.22), (0.16, 0.10, 0.10)), 0.05)
        f.add(Ball((0.15, 0.66 * y, -0.12), (0.50, 0.24, 0.36)), 0.15)                                           # the cheek
        for x, long in ((1.45, 0.42), (1.12, 0.26), (0.86, 0.22)):
            f.add(Cone((x, 0.30 * y, -0.14), (x + 0.04, 0.33 * y, -0.14 - long), 0.10, 0.02), 0.03)
        f.add(Cone((1.25, 0.20 * y, -0.52), (1.32, 0.24 * y, -0.12), 0.09, 0.02), 0.03)
        f.add(Tube([(-0.35, 0.62 * y, 0.30), (-0.72, 1.05 * y, 0.32), (-1.10, 1.25 * y, 0.12)], (0.20, 0.17, 0.04)), 0.1)  # the ear
        for k in range(4):                                                                                    # locks of the mane, laid back
            f.add(Tube([(-0.2 - 0.12 * k, 0.55 * y, 0.62 - 0.34 * k), (-0.85, 0.80 * y, 0.55 - 0.42 * k), (-1.45, 0.86 * y, 0.62 - 0.46 * k)], (0.14, 0.17, 0.05)), 0.07)
    f.add(Tube([(0.75, 0, 0.62), (0.1, 0, 0.86), (-0.9, 0, 0.98)], (0.09, 0.14, 0.06)), 0.1)
    for x in (0.95, 1.12, 1.29):
        f.cut(Tube([(x, -0.5, 0.35), (x + 0.05, 0, 0.52), (x, 0.5, 0.35)], 0.035), 0.04)
    x, z = unit(ahead), np.asarray(up, float)
    z = unit(z - x * (z @ x))
    axes = np.stack((x, np.cross(z, x), z), 1) * size
    carved(name, look, f, move=lambda p: p @ axes.T + np.asarray(at))
    for y in (-1, 1):
        line = spline([(-0.05, 0.42 * y, 0.62), (-0.45, 0.78 * y, 1.12), (-1.15, 0.98 * y, 1.38), (-1.75, 0.90 * y, 1.12), (-1.92, 0.78 * y, 0.62)], 60) @ axes.T + np.asarray(at)
        sweep(f"{name} horn {y}", horns, line, lambda s: size * (0.24 * (1 - s) ** 0.75 + 0.015), sides=28, gap=0.03,
              detail=lambda q: (0.035 * size * np.abs(np.sin(q["run"] / (0.13 * size) * math.pi / 2)) * (1 - q["s"]), {}))


def necklace_torc():
    """RICH: an open neck ring of old gold ropes, a horned beast's head at each of its two ends."""
    from small_kit import circle, even, frames, lathe, noise, rope

    gap = math.radians(45)
    ring = circle(4.1, 900, gap, TWO - gap, "z") * (-1, -1, 1)               # it is open toward the eye
    ring[:, 2] = 0.28 * np.cos(np.linspace(-math.pi, math.pi, 900))

    def grown_dark(q):
        spots = np.clip(noise(q["p"], 0.9, 3) + 0.6 * noise(q["p"], 0.3, 4) - 0.15, 0, 0.8)
        wires = np.abs(np.sin(3.5 * q["a"] - q["run"] * 2.6))                                       # each strand is seven wires twisted, 1 to 2 mm thick
        return 0.045 * wires ** 0.6 - 0.03 + 0.012 * noise(q["p"], 0.7, 6), {"deep": np.maximum(0.6 * spots, np.clip(0.9 - 2.2 * wires, 0, 1))}

    rope("ring", "gold", ring, lambda s: 0.58 + 0.20 * np.sin(math.pi * s) ** 0.8, strands=7, pitch=5.2, sides=84, gap=0.03, tight=0.315, detail=grown_dark)
    line = even(ring, 0.05)
    along, _, _ = frames(line)
    for n, (k, way) in enumerate(((12, -1), (len(line) - 13, 1))):
        t = along[k] * way
        x = np.cross(t, (0, 0, 1.0))
        x /= np.linalg.norm(x)
        from small_kit import kit
        for name, look, profile in (("collar", "gold", [(0.5, -0.55), (0.88, -0.5), (0.98, -0.3), (0.84, -0.12), (0.92, 0.1), (0.84, 0.3), (0.98, 0.45), (0.86, 0.62), (0.5, 0.66)]),):
            thing = lathe(f"{name} {n}", look, profile, sides=90, gap=0.03)
            thing.matrix_world = kit.Matrix([(*row, w) for row, w in zip(np.stack((x, np.cross(t, x), t), 1), line[k] + t * 0.15, strict=True)] + [(0, 0, 0, 1)])
        beast_head(f"head {n}", "gold", line[k] + t * 1.62, t, (0, 0, 1), 0.98, "gold")
    return 0, 50, -16


def necklace_locket():
    """WORKED: an oval of silver half open like a shell, mother of pearl in it, filigree on its lid."""
    import ornament as orn
    from small_kit import lathe, noise, rope, sweep, turned

    squash, big = (0.80, 1.0), 3.9
    strip = orn.band(34.0, 5.1, 33)
    for layer in (strip.h, strip.gold, strip.ground):
        layer[:, -20:] = layer[:, :20][:, ::-1]
    lathe("back", "silver", [(0.02, -0.95), (2.0, -0.85), (3.3, -0.5), (big, 0.0), (big - 0.02, 0.16), (big - 0.42, 0.18), (big - 0.52, 0.02), (big - 0.62, -0.1)], turn=(90, 0, 0), squash=squash, sides=240)

    def inside(r, a, x, y):
        return -0.12 - 0.42 * (1 - (r / 3.4) ** 2) + 0.03 * noise(np.stack((x, y, 0 * x), -1), 0.8, 2), {}

    disc("pearl", "pearl", 3.36, inside, squash, rows=120, around=400)
    rope("lip", "gold", round_line(big - 0.45, (0, -0.18, 0), squash=squash), 0.075, strands=2, pitch=0.25, closed=True)
    a = np.radians(-62)                                                   # the lid turns about its left edge
    hinge = np.array((-big * squash[0] - 0.12, -0.28, 0))

    def lid(p):
        p = np.asarray(p, float) - (-big * squash[0] - 0.12, 0, 0)
        return np.stack((p[..., 0] * np.cos(a) - p[..., 1] * np.sin(a), p[..., 0] * np.sin(a) + p[..., 1] * np.cos(a), p[..., 2]), -1) + hinge

    def face(r, a_, x, y):
        high, gold, ground = filigreed(strip, r, a_, 1.62, big - 0.28)
        heart = np.zeros_like(r)
        for k in range(8):                                               # a small rose in its middle
            t = TWO * k / 8
            along, across = x * math.cos(t) + y * math.sin(t), -x * math.sin(t) + y * math.cos(t)
            heart = np.maximum(heart, 0.24 * np.sqrt(np.clip(1 - ((along - 0.82) / 0.58) ** 2 - (across / 0.27) ** 2, 0, 1)))
        heart = np.maximum(heart, 0.34 * np.sqrt(np.clip(1 - (r / 0.34) ** 2, 0, 1)))
        dome = 0.62 * (1 - (r / big) ** 2)
        return dome + np.where(r > 1.62, 0.65 * high, heart), {"deep": np.maximum(ground, ((r < 1.55) & (heart < 0.03)) * 0.9), "gold": (heart > 0.03) * 1.0}

    from small_kit import grid_faces, mesh
    r, t = np.meshgrid(np.linspace(0, big, 300), np.linspace(0, TWO, 1500, endpoint=False), indexing="ij")
    x, y = r * np.cos(t), r * np.sin(t)
    high, masks = face(r, t, x, y)
    mesh("lid", "silver", lid(turned(np.stack((x * squash[0], y * squash[1], high), -1).reshape(-1, 3), 90)), grid_faces(300, 1500, True), masks)
    mesh("lid's inside", "pearl", lid(turned(np.stack((x * squash[0], y * squash[1], 0.45 * (1 - (r / big) ** 2) - 0.12), -1)[::6, ::6].reshape(-1, 3), 90)), grid_faces(50, 250, True))
    sweep("lid's edge", "silver", lid(round_line(big, (0, 0, 0), squash=squash)), 0.20, 0.17, closed=True, sides=20)
    rope("lid's cord", "gold", lid(round_line(big - 0.16, (0, -0.20, 0), squash=squash)), 0.075, strands=2, pitch=0.25, closed=True)
    for z in (-0.9, 0.0, 0.9):
        sweep(f"hinge {z}", "silver", [hinge + (0, 0, z - 0.4), hinge + (0, 0, z + 0.4)], 0.24, sides=24, power=2.5)
    sweep("eye", "silver", round_line(0.52, (0, 0.05, 4.5), (90, 0, 0)), 0.16, closed=True, sides=20)
    hung("silver", (-0.3, 0.05, 4.85), (0.3, 0.05, 4.85), 7.0, 3.2, 8, long=0.84, wide=0.58, wire=0.088)
    return -6, 8, 12


def necklace_talisman():
    """WORKED: a small skull between three finger bones, tied with grave linen to a cord."""
    from small_kit import rags, real_bone, skull, spline, sweep

    skull("skull", (0, -0.85, 1.15), 4.4, (-6, 0, 8))
    for k, (x, lean, long, bones) in enumerate(((-1.75, -20, 5.6, ("proximal.index", "middle.index", "distal.index")), (0.12, 2, 6.2, ("proximal.middle", "middle.middle", "distal.middle")),
                                                 (1.85, 23, 5.4, ("proximal.ring", "middle.ring", "distal.ring")))):
        a = math.radians(lean)
        start = np.array((x * 0.8, 0.15, -0.3))
        real_bone(f"finger {k}", start, start + long * np.array((math.sin(a), -0.05, -math.cos(a))), 1.30, 90 + 20 * k, bones=bones)
        at = start + 0.55 * np.array((math.sin(a), 0, -math.cos(a)))
        coil = np.linspace(0, TWO * 3.3, 160)
        way, side = np.array((math.sin(a), 0, -math.cos(a))), np.array((math.cos(a), 0, math.sin(a)))
        sweep(f"tie {k}", "linen", at + np.outer(np.cos(coil) * 0.46, side) + np.outer(np.sin(coil) * 0.42, (0, 1, 0)) + np.outer(coil / TWO * 0.24 - 0.3, way), 0.05, 0.17, 3, sides=30, detail=lambda q, k=k: rags(q, k), up=(0, -1, 0.2))
    bar = spline([(-3.1, 0.35, 0.55), (-1.6, 0.5, -0.15), (0, 0.5, -0.35), (1.6, 0.5, -0.15), (3.1, 0.35, 0.55)], 100)
    cord = np.vstack((spline([(-3.5, 1.0, 5.3), (-3.75, 0.8, 3.6), (-3.55, 0.6, 1.9), (-3.1, 0.4, 0.55)], 90)[:-1], bar, spline([(3.1, 0.4, 0.55), (3.6, 0.6, 1.9), (3.95, 0.8, 3.7), (3.8, 1.0, 5.5)], 90)[1:]))
    from small_kit import rope
    rope("cord", "cord", cord, 0.27, strands=3, pitch=1.2)
    for n, (part, turns) in enumerate(((cord[15:150], 9), (cord[-150:-15], 9))):         # the linen round the cord, wound with gaps
        from small_kit import even, frames
        line = even(part, 0.03)
        _, u, b = frames(line)
        t = np.linspace(0, TWO * turns, len(line))[:, None]
        way = line + 0.33 * (u * np.cos(t) + b * np.sin(t))
        sweep(f"linen {n}", "linen", way, 0.05, 0.27, 3, sides=40, gap=0.04, detail=lambda q, n=n: rags(q, 5 + n), up=unit_rows(way - line))
    for n, (x, long, sway) in enumerate(((-2.75, 3.2, -0.7), (2.8, 3.7, 0.7))):        # its loose ends
        line = spline([(x, 0.3, 0.7), (x * 1.06 + 0.2 * sway, 0.1, -0.6), (x + sway, 0.25, -long * 0.6), (x + 0.6 * sway, 0.15, -long)], 80)
        sweep(f"loose end {n}", "linen", line, 0.035, lambda s: 0.36 - 0.12 * s, 3, sides=50, up=(0.35, -1, 0), twist=0.12 * (-1) ** n, detail=lambda q, n=n: rags(q, 9 + n))
    return 6, 4, 0


def unit_rows(a):
    return a / np.maximum(np.linalg.norm(a, axis=1, keepdims=True), 1e-9)


def necklace_charm():
    """PLAIN: a small flask of dark green poison with a bronze cap, a long thorn tied to its neck, on a leather cord."""
    from small_kit import lathe, noise, rope, spline, sweep

    outer = [(0.02, -3.55), (1.1, -3.5), (2.15, -2.85), (2.62, -1.6), (2.45, -0.3), (1.65, 0.75), (0.95, 1.4), (0.74, 1.8), (0.74, 2.3), (0.86, 2.5)]
    inner = [(max(r - 0.20, 0.02), z + (0.2 if k == 0 else 0.12 if k < 3 else 0)) for k, (r, z) in enumerate(outer)]
    lathe("glass", "bottle", outer + [(0.62, 2.52)] + inner[::-1][1:], sides=180, corner=4, detail=lambda q: (0.05 * noise(np.stack((q["r"] * np.cos(q["a"]), q["r"] * np.sin(q["a"]), q["z"]), -1), 2.4, 2) * np.clip(q["out"], 0, 1), {}))
    full = -0.15
    level = [(r, z) for r, z in inner if z < full]
    edge = np.interp(full, [z for _, z in inner], [r for r, _ in inner])
    lathe("poison", "poison", [(r - 0.02, z + 0.02) for r, z in level] + [(edge - 0.02, full - 0.05), (edge - 0.1, full), (0.02, full - 0.03)], sides=180, corner=4)
    lathe("cork", "cork", [(0.02, 1.6), (0.52, 1.65), (0.60, 2.6), (0.02, 2.65)], sides=60)

    def ribbed(q):
        return 0.06 * np.abs(np.sin(q["a"] * 9)) * ((q["z"] > 2.45) & (q["z"] < 3.0)), {}
    lathe("cap", "bronze", [(0.80, 1.95), (1.02, 1.98), (1.10, 2.15), (0.98, 2.35), (1.04, 2.5), (1.02, 2.95), (1.14, 3.1), (0.92, 3.32), (0.45, 3.6), (0.30, 3.8), (0.02, 3.85)], sides=150, detail=ribbed, gap=0.035)
    sweep("eye", "bronze", round_line(0.46, (0, 0, 4.18), (90, 0, 90)), 0.15, closed=True, sides=20)
    thorn = spline([(1.75, -0.95, 2.6), (2.55, -1.15, 1.2), (2.95, -1.3, -0.9), (2.6, -1.4, -3.0), (1.65, -1.45, -4.7)], 120)
    sweep("thorn", "horn", thorn, lambda s: np.interp(s, (0, 0.06, 0.14, 1), (0.42, 0.62, 0.46, 0.012)), sides=40, gap=0.04, detail=lambda q: (0.04 * noise(np.stack((q["a"] * 1.2, q["run"] * 0.3, 0 * q["a"]), -1), 0.4, 3), {"tint": 0.9 - 1.9 * q["s"]}))
    sweep("thorn's bud", "horn", [(2.55, -1.2, 0.9), (3.2, -1.3, 0.75), (3.62, -1.35, 0.15)], lambda s: 0.22 * (1 - s) + 0.01, sides=20)
    t = np.linspace(0, TWO * 4.2, 260)
    sweep("tie", "cord", np.stack((0.55 + 1.62 * np.cos(t), -0.45 + 1.35 * np.sin(t), 1.55 + 0.11 * t / TWO * 2 + 0.25 * np.cos(t)), 1), 0.12, sides=16)
    sweep("tie's end", "cord", spline([(-0.6, -1.65, 1.75), (-1.15, -1.85, 1.35), (-1.65, -1.9, 0.8), (-1.95, -2.1, 0.0)], 50), 0.11, sides=16)
    for k, line in enumerate(([(0.05, 0, 4.4), (-0.7, 0.2, 5.2), (-1.8, 0.5, 6.0), (-3.2, 0.9, 6.6)], [(-0.05, 0, 4.4), (0.75, 0.25, 5.2), (1.9, 0.6, 6.1), (3.0, 0.9, 7.0)])):
        rope(f"cord {k}", "cord", spline(line, 90), 0.23, strands=3, pitch=0.95)
    sweep("knot", "cord", np.stack((0.36 * np.cos(np.linspace(0, TWO * 2.2, 90)), 0.36 * np.sin(np.linspace(0, TWO * 2.2, 90)), 4.55 + np.linspace(0, 0.55, 90)), 1), 0.2, sides=16)
    return 10, 10, 12


# relics --------------------------------------------------------------------------------------------------------------


def relic_idol():
    """WORKED: a squat standing thing of black stone, great horns, hands on its belly, gold laid into its eyes."""
    from field import Ball, Cone, Field, Tube, noise, spline
    from small_kit import Drum, carved

    f = Field((-3.9, -2.6, -0.1), (3.9, 2.4, 10.4), 0.045, far=1.2)
    f.add(Cone((0, 0.1, 2.75), (0, 0.15, 4.1), 1.50, 1.45), 0.3)
    f.add(Ball((0, -0.45, 2.85), (1.60, 1.35, 1.22)), 0.3)                                    # the belly
    f.cut(Ball((0, -1.86, 2.55), 0.17), 0.05)
    for x in (-1, 1):
        f.add(Tube([(0.95 * x, 0.1, 2.2), (1.55 * x, -0.55, 1.55), (1.30 * x, -0.05, 0.75)], (0.82, 0.74, 0.60)), 0.08)   # short bent legs
        f.add(Ball((1.32 * x, -0.75, 0.58), (0.66, 1.05, 0.42)), 0.06)
        for k in (-1, 0, 1):
            f.cut(Tube([((1.32 + 0.26 * k) * x, -1.95, 0.5), ((1.32 + 0.24 * k) * x, -1.2, 0.98)], 0.07), 0.05)
        f.add(Ball((1.72 * x, 0.1, 4.25), (0.78, 0.72, 0.72)), 0.15)                           # the shoulder
        f.add(Tube([(1.85 * x, 0.1, 4.2), (2.35 * x, -0.25, 3.05), (1.55 * x, -1.25, 2.75), (0.62 * x, -1.80, 2.95)], (0.55, 0.50, 0.42, 0.34)), 0.08)
        for k in range(4):
            f.add(Cone((0.72 * x, -1.80, 3.22 - 0.21 * k), (0.12 * x, -1.90, 3.12 - 0.21 * k), 0.13, 0.11), 0.03)
    f.add(Ball((0, -0.25, 5.65), (1.75, 1.45, 1.40)), 0.12)                                   # the head, as wide as the body
    f.add(Cone((0, -0.95, 5.15), (0, -1.45, 4.85), 1.02, 0.86), 0.25)
    f.cut(Tube([(-1.05, -1.85, 4.98), (0, -2.35, 4.72), (1.05, -1.85, 4.98)], (0.10, 0.24, 0.10)), 0.05)   # its mouth
    for x in (-1, 1):
        for a, b, r in ((0.28, 0.40, 0.11), (0.62, 0.62, 0.16)):
            f.add(Cone((a * x, -2.02 + 0.22 * a, 4.95), (a * x * 1.03, -2.10 + 0.22 * a, 4.95 - b), r, 0.03), 0.02)
        f.add(Cone((0.42 * x, -2.04, 4.58), (0.46 * x, -2.12, 5.10), 0.13, 0.03), 0.02)
        f.add(Tube([(0.10 * x, -1.72, 5.85), (0.75 * x, -1.72, 6.22), (1.45 * x, -1.05, 6.20)], (0.22, 0.32, 0.22)), 0.06)   # the brow
        f.cut(Ball((0.72 * x, -1.62, 5.72), (0.46, 0.42, 0.29), (0, -14 * x, 0)), 0.04)
        f.add(Ball((0.74 * x, -1.42, 5.72), (0.40, 0.30, 0.24), (0, -16 * x, 0)), 0.02)          # the eye itself
        f.cut(Ball((0.24 * x, -2.12, 5.38), (0.11, 0.2, 0.09)), 0.03)
        f.add(Tube([(1.55 * x, -0.2, 5.75), (2.05 * x, -0.1, 5.65), (2.25 * x, 0.0, 5.05)], (0.30, 0.26, 0.10)), 0.08)       # the ear
        horn = spline([(0.95 * x, -0.35, 6.65), (1.85 * x, -0.2, 7.15), (2.75 * x, -0.1, 7.95), (2.85 * x, -0.25, 9.05), (2.15 * x, -0.45, 9.95)], 26)
        s = np.linspace(0, 1, 26)
        f.add(Tube(horn, 0.62 * (1 - s) ** 0.75 + 0.05 + 0.055 * np.cos(s * 46) * (1 - s)), 0.12)
    f.add(Cone((0, -1.75, 5.60), (0, -2.02, 5.35), 0.26, 0.32), 0.1)
    f.add(Tube([(0, -1.2, 6.55), (0, -0.6, 7.05), (0, 0.4, 6.95)], (0.14, 0.20, 0.12)), 0.1)
    for z in (3.62, 3.86):                                                                   # a collar cut into its breast
        a = np.linspace(-1.35, 1.35, 20)
        f.cut(Tube(np.stack((1.75 * np.sin(a), 0.05 - 1.62 * np.cos(a), z + 0.45 - 0.42 * np.cos(a)), 1), 0.055), 0.04)
    f.add(Drum((0, -0.15, 0.02), 2.45, 0.30), 0.03)                         # what it stands on

    def masks(p, away):
        eyes = np.zeros(len(p))
        for x in (-1, 1):
            eyes = np.maximum(eyes, np.clip(1.3 - np.linalg.norm((p - (0.74 * x, -1.55, 5.72)) / (0.42, 0.36, 0.27), axis=1), 0, 0.12) / 0.12)
        a = np.arctan2(p[:, 0], -(p[:, 1] - 0.05))
        line = 0.45 - 0.42 * np.cos(a)
        groove = np.maximum(np.clip(1.6 - np.abs(p[:, 2] - 3.62 - line) / 0.05, 0, 1), np.clip(1.6 - np.abs(p[:, 2] - 3.86 - line) / 0.05, 0, 1)) * (np.abs(a) < 1.3) * (p[:, 1] < -0.4) * (np.hypot(p[:, 0] / 1.75, (p[:, 1] - 0.05) / 1.62) < 0.985)
        lost = noise(p, 0.5, 3) > -0.35
        return {"gold": np.maximum(eyes, groove * lost)}

    carved("idol", "black stone", f, masks, rough=((1.4, 0.05), (0.35, 0.022), (0.11, 0.007)))
    return 24, 10, 0


def relic_fetish():
    """PLAIN: a crooked stick, feathers and hair bound to it, small bones and teeth that hang wide on strings."""
    from small_kit import feather, noise, real_bone, rope, spline, strands, sweep

    def bark(q):
        lines = noise(np.stack((q["a"] * 1.6, q["run"] * 0.45, 0 * q["a"]), -1), 0.5, 4)
        return 0.05 * lines, {"tint": np.clip(lines, -1, 0.6)}

    sweep("stick", "wood", spline([(0.35, 0, -5.4), (0.1, 0.05, -2.5), (-0.15, 0, 0.0), (0.10, 0, 2.2), (0.0, 0, 3.3)], 120), lambda s: 0.34 + 0.05 * np.sin(9 * s), sides=40, detail=bark)
    sweep("fork left", "wood", spline([(0.0, 0, 2.9), (-0.55, 0, 3.7), (-1.0, 0.05, 4.6), (-0.85, 0, 5.5)], 60), lambda s: 0.29 * (1 - 0.55 * s), sides=34, detail=bark)
    sweep("fork right", "wood", spline([(0.05, 0, 2.9), (0.7, 0, 3.5), (1.55, 0, 3.9), (2.05, 0.05, 4.75)], 60), lambda s: 0.26 * (1 - 0.6 * s), sides=34, detail=bark)
    sweep("cross", "wood", spline([(-4.5, -0.35, 2.75), (-2.2, -0.45, 2.05), (0.3, -0.42, 2.05), (2.4, -0.40, 1.85), (4.6, -0.30, 2.45)], 100), lambda s: 0.20 + 0.03 * np.cos(11 * s), sides=30, detail=bark)
    t = np.linspace(0, TWO * 7, 420)
    sweep("binding", "cord", np.stack((0.02 + 0.46 * np.cos(t), -0.2 + 0.66 * np.sin(t), 1.45 + 1.1 * t / t[-1]), 1), 0.105, sides=14)
    sweep("binding across", "cord", np.stack((0.62 * np.cos(t[:240]) * np.sin(0.8) - 0.0, -0.22 + 0.68 * np.sin(t[:240]), 1.98 + 0.52 * np.cos(t[:240]) + 0.02 * t[:240] / 6), 1), 0.10, sides=14)
    fan = ((-50, 4.2, "brown vane", 0.85), (-31, 5.0, "vane", 0.95), (-12, 5.4, "brown vane", 0.92), (8, 5.6, "vane", 0.95), (27, 5.0, "brown vane", 0.92), (46, 4.4, "vane", 0.88))
    for k, (angle, long, look, wide) in enumerate(fan):                    # they hang from the binding like a skirt
        a = math.radians(angle)
        start = np.array((0.35 * math.sin(a), -0.55 - 0.05 * (k % 2), 1.75))
        way = np.array((math.sin(a), -0.12, -math.cos(a)))
        end = start + way * long + np.array((0, 0, -0.35 * abs(math.sin(a)) * long * 0.4))
        feather(f"feather {k}", look, spline((start, start + way * long * 0.5 + np.array((0.10 * math.cos(a), 0, 0.12)), end), 100), wide, (0.15 * math.cos(k * 2.0), -1, 0.05), 11 + k)
    rng = np.random.default_rng(6)
    roots = np.c_[rng.normal(0, 0.28, 260), -0.62 + 0.12 * rng.normal(size=260), 1.6 + 0.2 * rng.random(260)]
    strands("hair", "hair", roots, np.c_[rng.normal(0, 0.32, 260), -0.18 + 0.1 * rng.normal(size=260), -np.ones(260)], 3.4, 0.028, 5, 0.12, 0.10)
    for k, (x, long, what) in enumerate(((-4.2, 1.5, "bone"), (-3.35, 2.7, "tooth"), (3.45, 1.4, "tooth"), (4.25, 1.9, "bone"), (-2.65, 0.9, "tooth"), (2.7, 0.8, "tooth"))):
        high = float(np.interp(x, (-4.5, -2.2, 0.3, 2.4, 4.6), (2.75, 2.05, 2.05, 1.85, 2.45)))
        top = np.array((x, -0.6, high))
        end = top + np.array((0.12 * math.copysign(1, x), -0.05, -long))
        sweep(f"loop {k}", "cord", np.stack((np.full(60, x) + 0.03 * np.arange(60) / 60, -0.36 + 0.27 * np.cos(np.linspace(0, TWO * 2, 60)), high + 0.27 * np.sin(np.linspace(0, TWO * 2, 60))), 1), 0.055, sides=10)
        sweep(f"string {k}", "cord", spline((top, 0.5 * (top + end) + (0.06, 0, 0), end), 40), 0.055, sides=10)
        if what == "bone":
            real_bone(f"bone {k}", end + (0, 0, 0.15), end + (0.12 * x / 3, -0.1, -2.7), 1.45, 30 * k)
        else:
            lean = 0.55 * math.copysign(1, x)
            sweep(f"tooth {k}", "bone", spline([end + (0, 0, 0.25), end + (0.05 * lean, 0, -0.45), end + (0.40 * lean, 0, -1.35), end + (1.15 * lean, 0, -1.95)], 50), lambda s: np.interp(s, (0, 0.15, 0.4, 1), (0.28, 0.42, 0.37, 0.015)), sides=30,
                  detail=lambda q: (0, {"tint": 0.9 * q["s"] - 0.5}))
        sweep(f"knot {k}", "cord", [end + (-0.02, 0, 0.32), end + (0.02, 0, 0.02)], 0.17, sides=16)
    rope("lower binding", "cord", np.stack((0.13 + 0.42 * np.cos(t[:180]), 0.05 + 0.42 * np.sin(t[:180]), -4.2 + 0.7 * t[:180] / t[180]), 1), 0.09, strands=2, pitch=0.5)
    return 8, 6, 3


def relic_reliquary():
    """RICH: a small house of black iron and old gold, a steep roof with a crest, a finger bone behind its crystal window."""
    import ornament as orn
    from small_kit import grid_faces, lathe, mesh, noise, read, real_bone, rope, sweep

    wide, deep, low, high, ridge = 2.75, 1.75, 1.35, 6.3, 9.35              # half measures across; heights

    def box(name, look, x, y, z, bevel=0.06):
        import bmesh
        import bpy
        from small_kit import surface
        solid = bmesh.new()
        bmesh.ops.create_cube(solid, size=1.0)
        for v in solid.verts:
            v.co = ((v.co.x + 0.5) * (x[1] - x[0]) + x[0], (v.co.y + 0.5) * (y[1] - y[0]) + y[0], (v.co.z + 0.5) * (z[1] - z[0]) + z[0])
        bmesh.ops.bevel(solid, geom=list(solid.edges), offset=bevel, segments=3, affect="EDGES", profile=0.5)
        data = bpy.data.meshes.new(name)
        solid.to_mesh(data)
        solid.free()
        data.set_sharp_from_angle(angle=math.radians(35))
        data.materials.append(surface(look, ()))
        thing = bpy.data.objects.new(name, data)
        bpy.context.scene.collection.objects.link(thing)
        return thing

    def panel(name, look, corner, across, up, w, h, shape, hole=None, step=0.022):
        """A wall whose height is worked out: `corner` its lower left, `across` and `up` its directions; `hole(x, y)` is where there is none."""
        n, m = int(h / step), int(w / step)
        y, x = np.meshgrid(np.linspace(0, h, n), np.linspace(0, w, m), indexing="ij")
        z, masks = shape(x, y)
        out = np.cross(across, up)
        p = np.asarray(corner, float) + x[..., None] * across + y[..., None] * up + np.asarray(z)[..., None] * out
        faces = grid_faces(n, m)
        if hole is not None:
            faces = faces[~hole(x, y).ravel()[faces].any(1)]
        return mesh(name, look, p.reshape(-1, 3), faces, {k: np.broadcast_to(v, x.shape).ravel() for k, v in masks.items()})

    X, Y, Z = np.eye(3)
    box("foot", "black steel", (-3.35, 3.35), (-2.35, 2.35), (0.35, 0.70), 0.10)
    box("step", "iron", (-3.15, 3.15), (-2.15, 2.15), (0.70, 1.05), 0.06)
    box("step above", "gold", (-3.0, 3.0), (-2.0, 2.0), (1.05, 1.35), 0.10)
    for x in (-1, 1):
        for y in (-1, 1):
            lathe(f"foot {x} {y}", "gold", [(0.02, -0.35), (0.42, -0.30), (0.60, 0.0), (0.42, 0.30), (0.30, 0.42), (0.02, 0.45)], at=(2.95 * x, 1.95 * y, 0.0), sides=50)
    middle, half, spring, foot = wide, 1.22, 2.75, 0.62                        # the window: a pointed arch, measured on the front wall

    def arch(x, y, more=0.0):
        """How far a place of the wall lies outside the window, below zero in it."""
        x = np.abs(x - middle)
        side = np.where(y < spring, x - half, np.hypot(x + half * 0.55, y - spring) - half * 1.55)
        return np.maximum(side, foot - y) - more

    strip = orn.band(16.0, 3.2, 41)

    def front(x, y):
        lifted, gold, ground = read(strip, y * 1.9 + 0.4, np.where(x < middle, 1.28 - x, x - (2 * middle - 1.28)) / 1.28 * 2.6 + 0.35)
        field = (arch(x, y) > 0.22) & (np.minimum(x, 2 * middle - x) > 0.28)
        over = arch(x, y) > 0.3
        lifted, gold, ground = (np.where(field & over & (np.minimum(x, 2 * middle - x) < 1.32), v, 0) for v in (lifted, gold, ground))
        return 0.75 * lifted + 0.02 * noise(np.stack((x, y, 0 * x), -1), 1.2, 2), {"gold": gold, "deep": ground}

    panel("front", "black steel", (-wide, -deep, low), X, Z, 2 * wide, high - low, front, lambda x, y: arch(x, y) < 0.04)

    def flank(x, y):
        w, h = 2 * deep, high - low
        edge = np.minimum(np.minimum(x, w - x), np.minimum(y, h - y))
        cross = np.minimum(np.abs((x / w - 0.5) - (y / h - 0.5)), np.abs((x / w - 0.5) + (y / h - 0.5)))
        band = np.clip((0.030 - cross) / 0.010, 0, 1)
        rose = np.clip((0.55 - np.hypot(x - w / 2, y - h / 2)) / 0.06, 0, 1) * (0.7 + 0.3 * np.cos(8 * np.arctan2(y - h / 2, x - w / 2)))
        frame = np.clip((0.22 - edge) / 0.04, 0, 1)
        gold = np.maximum(np.maximum(band, rose), frame)
        dots = np.exp(-((((x + 0.11 * (np.floor(y / 0.2) % 2)) % 0.22 - 0.11) ** 2 + (y % 0.2 - 0.1) ** 2) / 0.045**2)) * (gold < 0.1)      # the ground between is punched
        return 0.09 * np.maximum(band, frame) + 0.16 * rose - 0.05 * dots + 0.02 * noise(np.stack((x, y, 0 * x), -1), 1.0, 7), {"gold": gold, "deep": np.maximum(dots, 0.45) * (gold < 0.1)}

    panel("right", "black steel", (wide, -deep, low), Y, Z, 2 * deep, high - low, flank)
    panel("left", "black steel", (-wide, deep, low), -Y, Z, 2 * deep, high - low, flank)
    box("inside", "velvet", (-wide + 0.15, wide - 0.15), (deep - 0.35, deep - 0.05), (low, high), 0.02)
    box("inside's floor", "velvet", (-wide + 0.15, wide - 0.15), (-deep + 0.05, deep), (low, low + 0.62), 0.05)
    for x in (-1, 1):
        box(f"inside {x}", "velvet", ((-wide + 0.1, -half - 0.25) if x < 0 else (half + 0.25, wide - 0.1)), (-deep + 0.05, deep), (low, high), 0.02)
    t = np.linspace(0, 1, 60)
    r = half * 1.55
    reach = math.acos(0.55 / 1.55)
    left = np.vstack(([(-half, foot), (-half, spring)], np.stack((half * 0.55 - r * np.cos(reach * t), spring + r * np.sin(reach * t)), 1)[1:]))
    outline = np.vstack((left, (left * (-1, 1))[::-1][1:]))
    window = np.stack((outline[:, 0], np.full(len(outline), -deep - 0.08), outline[:, 1] + low), 1)
    sweep("window's frame", "gold", np.vstack((window, window[:1])), 0.10, 0.12, sides=22, power=2.5, up=(0, -1, 0))
    rope("window's cord", "gold", np.vstack((window, window[:1])) * (1.14, 1, 1) + (0, -0.02, 0.0) - np.outer(np.r_[outline[:, 1], outline[:1, 1]] < foot + 0.05, (0, 0, 0.2)), 0.055, strands=2, pitch=0.19)
    inner = np.array([(x * 0.97, z) for x, z in outline])
    pane = np.stack((inner[:, 0], np.full(len(inner), -deep + 0.02), inner[:, 1] + low), 1)
    thick = np.vstack((pane, pane + (0, 0.12, 0), [pane.mean(0) - (0, 0.10, 0)], [pane.mean(0) + (0, 0.12, 0)]))        # a crystal ground a little round
    n = len(pane)
    k = np.arange(n)
    j = (k + 1) % n
    faces = np.vstack((np.stack((k, j, j + n, k + n), 1), np.stack((j, k, np.full(n, 2 * n), np.full(n, -1)), 1), np.stack((k + n, j + n, np.full(n, 2 * n + 1), np.full(n, -1)), 1)))
    mesh("pane", "pane", thick, faces, sharp=20)
    real_bone("bone", (-0.22, -1.25, low + 0.80), (0.12, -1.15, low + 4.10), 2.1, 60, bones=("proximal.middle", "middle.middle", "distal.middle"))
    sweep("bone's thread", "gold", np.stack((0.44 * np.cos(np.linspace(0, TWO * 4, 120)) - 0.12, -1.22 + 0.42 * np.sin(np.linspace(0, TWO * 4, 120)), low + 1.55 + np.linspace(0, 0.3, 120)), 1), 0.045, sides=10)
    for x in (-1, 1):                                                      # the corner posts, turned
        for y in (-1, 1):
            if (x, y) == (-1, 1):
                continue
            lathe(f"post {x} {y}", "gold", [(0.02, low), (0.36, low), (0.38, low + 0.25), (0.22, low + 0.42), (0.24, 3.7), (0.33, 3.8), (0.33, 3.95), (0.24, 4.05), (0.22, high - 0.45), (0.38, high - 0.28), (0.38, high), (0.02, high)],
                  at=(wide * 1.02 * x, deep * 1.04 * y, 0), sides=60, detail=lambda q: (0.045 * np.sin(6 * q["a"] + 5 * q["z"]) * ((q["r"] < 0.30)), {}))
    box("cornice", "gold", (-3.05, 3.05), (-2.08, 2.08), (high, high + 0.28), 0.09)
    eave, over = high + 0.22, 0.42
    long = 2 * (wide + 0.38)
    fall = np.array((0, deep + over, ridge - eave))                       # the roof falls to the front and to the back
    slope = np.linalg.norm(fall)

    def tiles(x, y):
        """Scales of iron, each row shifted by half a scale; a border of gold."""
        h, w = 0.50, 0.56
        row = np.floor(y / h)
        best = np.zeros_like(x)
        for up in (0, 1):
            r_ = row + up
            cx = (np.floor((x / w) - 0.5 * (r_ % 2)) + 0.5 + 0.5 * (r_ % 2)) * w
            base = r_ * h
            far = np.hypot((x - cx) / (w * 0.52), (y - base) / (h * 1.02))
            inside = (y > base - h) & (far < 1.0) & (y <= base + 0.001)
            best = np.maximum(best, np.where(inside, 0.15 * (0.35 + 0.65 * (base - y) / h), 0))
        border = np.minimum(np.minimum(x, long - x), y)
        gold = np.clip((0.20 - border) / 0.03, 0, 1)
        return np.where(gold > 0.5, 0.13, best), {"gold": gold}

    up_front, up_back = unit3((0, fall[1], fall[2])), unit3((0, -fall[1], fall[2]))
    panel("roof", "iron", (-long / 2, -deep - over, eave), X, up_front, long, slope, tiles)
    panel("roof behind", "iron", (long / 2, deep + over, eave), -X, up_back, long, slope, tiles, step=0.06)
    for x in (-1, 1):                                                      # the gables
        g = np.array([(x * wide * 0.99, -deep, high), (x * wide * 0.99, deep, high), (x * wide * 0.99, 0, ridge - 0.42)])
        mesh(f"gable {x}", "black steel", g, np.array([(0, 1, 2)]), {"deep": 0.35})
        for y in (-1, 1):
            line = np.array([(x * (long / 2), y * (deep + over + 0.05), eave - 0.02), (x * (long / 2), 0, ridge + 0.05)])
            rope(f"verge {x} {y}", "gold", line, 0.10, strands=2, pitch=0.34)
        lathe(f"gable's rose {x}", "gold", [(0.02, 0.0), (0.62, 0.02), (0.66, 0.14), (0.42, 0.20), (0.30, 0.34), (0.02, 0.40)], at=(x * wide, 0, high + 1.05), turn=(0, 90 * x, 0), sides=60,
              detail=lambda q: (0.07 * np.cos(8 * q["a"]) * (q["r"] > 0.45), {}))
    sweep("ridge", "gold", [(-long / 2 - 0.05, 0, ridge), (long / 2 + 0.05, 0, ridge)], 0.12, 0.12, power=3, sides=24)
    count = 9
    for k in range(count):                                                 # the crest along the ridge: lilies and points by turns
        x = (k - (count - 1) / 2) * long / count
        tall = 0.95 if k % 2 == 0 else 0.55
        sweep(f"crest {k}", "gold", [(x, 0, ridge), (x, 0, ridge + tall)], lambda s: 0.12 * (1 - 0.75 * s), sides=16)
        if k % 2 == 0:
            for side in (-1, 1):
                from small_kit import spline
                sweep(f"leaf {k} {side}", "gold", spline([(x, 0, ridge + 0.35), (x + 0.24 * side, 0, ridge + 0.62), (x + 0.36 * side, 0, ridge + 0.48), (x + 0.28 * side, 0, ridge + 0.34)], 24), lambda s: 0.085 * (1 - 0.5 * s), sides=12)
    for x in (-1, 1):
        lathe(f"knob {x}", "gold", [(0.02, 0.0), (0.20, 0.05), (0.14, 0.3), (0.34, 0.55), (0.36, 0.75), (0.20, 0.98), (0.10, 1.25), (0.02, 1.5)], at=(x * (long / 2 - 0.02), 0, ridge + 0.08), sides=40)
    return -27, 13, 0


def unit3(a):
    a = np.asarray(a, float)
    return a / np.linalg.norm(a)


def relic_effigy():
    """PLAIN: a doll of rag and straw with its arms out, driven full of iron nails."""
    from field import Ball, Field, Tube, noise
    from small_kit import carved, nail, strands, sweep

    f = Field((-4.6, -1.8, -4.6), (4.6, 1.8, 5.2), 0.05, far=1.2)
    f.add(Tube([(0, 0, -1.9), (0, -0.1, -0.6), (0.05, 0, 1.2)], (1.22, 1.30, 1.18)), 0.4)
    f.add(Tube([(0.05, 0, 1.4), (0.1, 0, 2.2)], (0.75, 0.62)), 0.35)
    f.add(Ball((0.22, -0.05, 3.35), (1.32, 1.12, 1.42), (0, 9, 0)), 0.3)
    f.add(Tube([(-0.9, 0, 1.25), (-2.3, -0.05, 1.45), (-3.35, 0, 1.95)], (0.72, 0.60, 0.66)), 0.4)
    f.add(Tube([(0.95, 0, 1.25), (2.35, -0.05, 1.0), (3.35, 0, 0.75)], (0.72, 0.60, 0.66)), 0.4)
    f.add(Tube([(-0.62, 0, -1.9), (-0.95, -0.05, -3.2), (-1.15, 0, -4.0)], (0.78, 0.64, 0.68)), 0.35)
    f.add(Tube([(0.62, 0, -1.9), (0.95, -0.05, -3.1), (1.05, 0, -3.9)], (0.78, 0.64, 0.68)), 0.35)
    for at, way, r in (((-2.95, 0, 1.72), (-0.9, 0, 0.42), 0.52), ((2.95, 0, 0.86), (0.97, 0, -0.24), 0.52), ((-1.06, 0, -3.6), (-0.2, 0, -1), 0.54), ((1.0, 0, -3.5), (0.12, 0, -1), 0.54), ((0.12, 0, 2.12), (0.08, 0, 1), 0.52)):   # tied off
        from small_kit import unit
        t = unit(way)
        s = np.cross(t, (0, 1, 0))
        a = np.linspace(0, TWO, 40)
        ring = np.array(at) + np.outer(np.cos(a) * (r + 0.22), s) + np.outer(np.sin(a) * (r + 0.22), (0, 1, 0))
        f.cut(Tube(ring, 0.17), 0.16)
        for k in (0, 1):
            t_ = np.linspace(0, TWO * 3, 160)
            sweep(f"tie {at} {k}", "cord", np.array(at) + np.outer(np.cos(t_) * (r + 0.10), s) + np.outer(np.sin(t_) * (r + 0.10), (0, 1, 0)) + np.outer((t_ / TWO - 1.5) * 0.11 + 0.03 * k, t), 0.055, sides=12)

    def folded(p, away):
        lump = noise(p * (1, 1, 0.6), 0.5, 3)
        patch = (np.abs(p[:, 0] - 0.55) < 0.62) & (np.abs(p[:, 2] + 0.75) < 0.7) & (p[:, 1] < 0)
        return {"tint": np.clip(0.7 * lump + 0.9 * patch - 0.1, -1, 1), "blood": np.clip(1.25 - np.linalg.norm((p - (-0.25, -1.2, 0.75)) / (0.75, 1.2, 1.1), axis=1), 0, 0.8)}

    carved("rag", "sacking", f, folded, rough=((1.1, 0.13), (0.42, 0.055)))
    rng = np.random.default_rng(8)

    def straw(name, at, way, count, long, spread, wide=0.42):
        count = 2 * count
        t = unit3(way)
        s = np.cross(t, (0, 1.0, 0))
        a, r = rng.uniform(0, TWO, count), wide * np.sqrt(rng.random(count))
        roots = np.array(at) + np.outer(r * np.cos(a), s) + np.outer(r * np.sin(a), (0, 1, 0)) - t * 0.5
        strands(name, "straw", roots, t + spread * (np.outer(np.cos(a) * r / wide, s) + np.outer(np.sin(a) * r / wide, (0, 1, 0))) + 0.1 * rng.normal(size=(count, 3)), long, 0.036, 3, 0.03, 0.05, sides=7)

    straw("left hand", (-3.75, 0, 2.15), (-0.9, 0, 0.45), 90, 1.75, 0.50)
    straw("right hand", (3.8, 0, 0.65), (0.97, 0, -0.26), 90, 1.75, 0.50)
    straw("left foot", (-1.25, 0, -4.45), (-0.18, 0, -1), 90, 1.35, 0.42)
    straw("right foot", (1.12, 0, -4.35), (0.10, 0, -1), 90, 1.35, 0.42)
    straw("hair", (0.45, 0, 4.7), (0.15, 0, 1), 60, 1.15, 0.75, 0.55)
    straw("breast", (0.75, -1.05, -0.15), (0.35, -1, -0.5), 26, 0.95, 0.5, 0.2)
    for x, z in ((-0.30, 3.62), (0.78, 3.50)):                               # eyes: two stitches crossed
        for d in (-1, 1):
            sweep(f"eye {x} {d}", "cord", [(x - 0.26, -1.12, z - 0.24 * d), (x, -1.24, z), (x + 0.26, -1.12, z + 0.24 * d)], 0.075, sides=12)
    mouth = np.stack((np.linspace(-0.42, 0.92, 40), -1.20 + 0.18 * np.linspace(-1, 1, 40) ** 2, 2.86 + 0.10 * np.linspace(-1, 1, 40) ** 2), 1)
    sweep("mouth", "cord", mouth, 0.05, sides=10)
    for x in np.linspace(-0.32, 0.82, 6):
        sweep(f"stitch {x}", "cord", [(x, -1.10, 2.68), (x + 0.03, -1.28, 2.88), (x + 0.02, -1.08, 3.08)], 0.05, sides=10)
    nails = (((-0.35, -1.0, 0.85), (-0.55, -1.8, 0.75)), ((0.25, -1.05, 1.20), (0.75, -1.6, 0.9)), ((-0.85, -0.9, 0.05), (-1.0, -1.5, 0.35)), ((0.15, -1.2, 0.15), (0.15, -2.0, 0.3)), ((0.72, -0.95, 0.35), (1.25, -1.35, 0.55)),
             ((-0.35, -1.15, -0.80), (-0.7, -1.7, -0.5)), ((0.35, -1.15, -1.35), (0.55, -1.8, -1.2)), ((-0.75, -0.95, -1.75), (-1.35, -1.4, -1.5)), ((1.15, -0.35, 4.0), (1.4, -0.35, 1.0)), ((-0.65, -0.6, 4.15), (-1.3, -0.6, 1.1)),
             ((0.35, -1.0, 4.15), (0.35, -1.5, 1.0)), ((-2.0, -0.5, 1.60), (-0.2, -1.0, 1.7)), ((2.2, -0.5, 1.25), (0.35, -0.9, 1.7)), ((-0.95, -0.55, -2.95), (-1.2, -1.2, 0.1)), ((1.05, -0.5, -2.75), (1.35, -1.1, 0.3)),
             ((1.05, -0.4, 0.1), (1.9, -0.5, 0.15)), ((-1.1, -0.2, -0.7), (-1.9, -0.3, -0.2)), ((-1.55, -0.45, 1.9), (-0.5, -0.4, 1.5)), ((1.35, -0.4, -1.5), (1.7, -0.6, -0.4)))
    for k, (foot, way) in enumerate(nails):
        foot, way = np.array(foot), unit3(way)
        nail(f"nail {k}", foot + way * (1.25 + 0.3 * math.sin(k * 2.7)), foot - way * 0.5, 0.078, 0.215, "black steel", k, 0.06 * math.sin(k))
    return 10, 4, 0


def relic_totem():
    """WORKED: a post of dark wood, three faces one on the other, a bone across the lowest one's mouth."""
    from field import Ball, Cone, Field, Tube, noise
    from small_kit import carved, real_bone, sweep

    f = Field((-3.7, -2.75, -0.05), (3.7, 1.9, 10.6), 0.045, far=1.2)
    f.add(Tube([(0, 0, 0.0), (0, 0, 9.0)], (1.62, 1.42)), 0.1)

    def face(z, k):
        """The parts every face has: a brow, sunk eyes with a ball in them, cheeks."""
        for x in (-1, 1):
            f.add(Tube([(0.10 * x, -1.62 * k, z + 0.62), (0.72 * x, -1.60 * k, z + 0.88), (1.38 * x, -0.80 * k, z + 0.70)], (0.22, 0.30, 0.20)), 0.08)
            f.cut(Ball((0.66 * x * k, -1.60 * k, z + 0.36), (0.44, 0.40, 0.30)), 0.05)
            f.add(Ball((0.66 * x * k, -1.30 * k, z + 0.36), (0.29, 0.26, 0.21)), 0.02)
            f.cut(Ball((0.66 * x * k, -1.60 * k, z + 0.36), (0.09, 0.2, 0.09)), 0.02)
            f.add(Tube([(1.22 * x * k, -0.98 * k, z + 0.20), (0.95 * x * k, -1.28 * k, z - 0.10), (0.48 * x * k, -1.48 * k, z - 0.22)], (0.12, 0.24, 0.12)), 0.08)
            for r in (0.46, 0.60):                                         # lines cut under the eye
                t = np.linspace(3.3, 6.1, 24)
                f.cut(Tube(np.stack(((0.66 + r * np.cos(t)) * x * k, (-1.52 + 0.45 * np.clip(r * np.cos(t), 0, 1)) * k, z + 0.34 + 0.8 * r * np.sin(t)), 1), 0.04), 0.03)

    def ring(z, r=1.58, thick=0.10):
        a = np.linspace(0, TWO, 60)
        f.cut(Tube(np.stack((r * np.cos(a), r * np.sin(a), np.full(60, z)), 1), thick), 0.05)

    # THE LOWEST: a wide mouth, teeth above and below, and the bone in it
    face(2.45, 1.06)
    f.add(Tube([(0, -1.50, 3.05), (0, -1.78, 2.55), (0, -2.05, 2.15)], (0.16, 0.24, 0.20)), 0.05)
    for x in (-1, 1):
        f.add(Ball((0.24 * x, -1.86, 2.14), (0.22, 0.24, 0.16)), 0.05)
    f.add(Tube([(-1.25, -1.05, 1.20), (0, -1.90, 0.78), (1.25, -1.05, 1.20)], (0.30, 0.42, 0.30)), 0.1)
    f.cut(Tube([(-1.30, -1.35, 1.40), (0, -2.10, 1.38), (1.30, -1.35, 1.40)], (0.24, 0.42, 0.24)), 0.05)
    for x in (-1, 1):
        for a in (0.18, 0.52, 0.86):
            f.add(Cone((a * x, -1.92 + 0.42 * a * a, 1.86), (a * x, -1.95 + 0.42 * a * a, 1.52), 0.15, 0.09), 0.02)
            f.add(Cone((a * x, -1.90 + 0.42 * a * a, 0.95), (a * x, -1.93 + 0.42 * a * a, 1.24), 0.15, 0.09), 0.02)
    ring(3.55)
    ring(3.75, thick=0.06)
    # THE MIDDLE ONE: a beak and two short wings, and wings are what the post is known by
    face(5.05, 0.98)
    f.add(Tube([(0, -1.40, 5.50), (0, -2.05, 5.15), (0, -2.45, 4.62), (0, -2.38, 4.15)], (0.24, 0.33, 0.22, 0.04)), 0.05)
    f.cut(Tube([(-0.75, -1.35, 4.42), (0, -1.95, 4.35), (0.75, -1.35, 4.42)], (0.08, 0.10, 0.08)), 0.04)
    for x in (-1, 1):
        for k in range(4):
            f.add(Tube([(1.1 * x, 0.25, 5.65 - 0.36 * k), ((2.2 + 0.05 * k) * x, 0.15, 6.05 - 0.50 * k), ((3.35 - 0.36 * k) * x, 0.05, 5.80 - 0.62 * k)], (0.26, 0.26, 0.12)), 0.05)
    ring(6.35)
    ring(6.15, thick=0.06)
    # THE UPPERMOST: a long face, its tongue out, two horns
    face(7.95, 0.92)
    f.add(Tube([(0, -1.40, 8.45), (0, -1.72, 7.85), (0, -1.86, 7.46)], (0.15, 0.20, 0.23)), 0.05)
    for x in (-1, 1):
        f.add(Ball((0.22 * x, -1.62, 7.46), (0.19, 0.22, 0.15)), 0.05)
    f.cut(Ball((0, -1.70, 7.0), (0.72, 0.55, 0.30)), 0.05)
    f.add(Tube([(0, -1.25, 6.95), (0, -1.68, 6.78), (0, -1.66, 6.45)], (0.24, 0.24, 0.20)), 0.05)
    for x in (-1, 1):
        f.add(Cone((0.42 * x, -1.38, 7.28), (0.44 * x, -1.44, 6.92), 0.11, 0.04), 0.02)
        s = np.linspace(0, 1, 9)
        f.add(Tube(np.stack((x * (0.85 + 1.35 * np.sin(s * 1.75)), -0.1 - 0.2 * s, 8.85 + 1.55 * s ** 1.25), 1), 0.42 * (1 - s) ** 0.7 + 0.06), 0.1)
    f.add(Ball((0, 0, 9.05), (1.30, 1.25, 0.55)), 0.15)

    def masks(p, away):
        grain = noise(p * (1, 1, 0.12), 0.22, 5)
        white = np.zeros(len(p))
        for z, k in ((2.45, 1.06), (5.05, 0.98), (7.95, 0.92)):
            for x in (-1, 1):
                white = np.maximum(white, np.clip(1.35 - np.linalg.norm((p - (0.66 * x * k, -1.36 * k, z + 0.36)) / (0.29, 0.26, 0.21), axis=1), 0, 0.1) * 10)
        red = ((np.abs(p[:, 2] - 3.65) < 0.24) | (np.abs(p[:, 2] - 6.25) < 0.20)) & (np.hypot(p[:, 0], p[:, 1]) < 1.70)
        return {"tint": np.clip(0.5 * grain + 1.4 * white, -1, 1.3), "blood": 0.55 * red}

    def checked(p):                                                        # the post has dried and split along its grain
        a = np.arctan2(p[:, 0], -p[:, 1])
        r = np.hypot(p[:, 0], p[:, 1])
        for at, low, high, wide in ((0.95, 0.2, 5.4, 0.045), (-1.05, 3.2, 9.0, 0.04), (0.28, 5.9, 9.2, 0.028), (-0.5, 0.0, 2.6, 0.03)):
            here = np.exp(-((a - at - 0.05 * np.sin(p[:, 2] * 1.7)) / wide) ** 2) * np.clip((p[:, 2] - low) / 0.6, 0, 1) * np.clip((high - p[:, 2]) / 0.6, 0, 1) * (r < 1.9)
            p = p * np.stack((1 - 0.16 * here, 1 - 0.16 * here, np.ones(len(p))), 1)
        return p + 0.028 * noise(p * (1, 1, 0.10), 0.16, 9)[:, None] * np.stack((p[:, 0] / r, p[:, 1] / r, 0 * r), 1)

    carved("post", "wood", f, masks, rough=((1.2, 0.04),), move=checked)
    real_bone("bone", (-3.05, -1.72, 1.52), (3.05, -1.62, 1.28), 1.15, 40, bones=("metacarpal.middle",))
    for x in (-1, 1):
        t = np.linspace(0, TWO * 3, 120)
        sweep(f"string {x}", "cord", np.stack((1.62 * x + 0.10 * t / TWO - 0.15, -1.68 + 0.34 * np.cos(t), 1.41 + 0.36 * np.sin(t)), 1), 0.07, sides=12)
    return 22, 6, 0


def relic_codex():
    """RICH: a thick shut book that stands upright, iron at its corners, two clasps, our beast in gold on its lid."""
    import crests
    from small_kit import grid_faces, lathe, mesh, noise, read, rope, sweep

    wide, tall, thick = 6.9, 9.6, 2.7                                        # the front lies in X and Z and looks at -Y
    face = -thick / 2

    def board(name, y, way):
        step = 0.028
        x, z = np.meshgrid(np.arange(0, wide + step, step), np.arange(0, tall + step, step), indexing="ij")
        edge = np.minimum(np.minimum(x, wide - x), np.minimum(z, tall - z))
        round_off = -0.20 * np.clip(1 - edge / 0.20, 0, 1) ** 2
        frame = 0
        for at, w in ((0.95, 0.055), (1.12, 0.055), (1.72, 0.05)):           # lines pressed into the leather
            frame = np.maximum(frame, notch(edge, at, w))
        lozenge = np.zeros_like(x)
        inside = edge > 1.75
        a, b = (x - wide / 2) / 0.95 + (z - tall / 2) / 0.95, (x - wide / 2) / 0.95 - (z - tall / 2) / 0.95
        lozenge = np.maximum(notch((a + 0.5) % 1.0, 0.5, 0.06), notch((b + 0.5) % 1.0, 0.5, 0.06)) * inside
        beads = np.exp(-((((x + z) % 0.34 - 0.17) ** 2) + (edge - 1.42) ** 2) / 0.09 ** 2) * (edge > 1.2) * (edge < 1.65)
        worn = noise(np.stack((x, z, 0 * x), -1), 1.9, 6)
        high = round_off - 0.055 * np.maximum(frame, 0.8 * lozenge) + 0.05 * beads + 0.035 * worn
        p = np.stack((x - wide / 2, y + way * high, z), -1)
        gone = noise(np.stack((x, z, 0 * x), -1), 0.7, 11) > -0.15
        mesh(name, "leather", p.reshape(-1, 3), grid_faces(*x.shape), {"gold": (0.85 * np.maximum(frame, beads > 0.4) * gone).ravel(), "tint": (0.35 * worn - 0.15 - 0.55 * np.maximum(frame, lozenge)).ravel(), "deep": (0.6 * lozenge).ravel()})

    board("lid", face, -1)
    board("lid behind", -face, 1)
    for y in (face, -face):                                                 # the boards' own thickness
        line = [(-wide / 2, y, 0.06), (wide / 2 - 0.06, y, 0.06), (wide / 2 - 0.06, y, tall - 0.06), (-wide / 2, y, tall - 0.06)]
        sweep(f"board {y}", "leather", line, 0.17, 0.14, power=3, sides=20, up=(0, 1, 0), gap=0.04)
    n, m = 260, 180                                                         # the pages: each a line, some stand out, the block is hollow at the fore edge
    rng = np.random.default_rng(3)
    leaf = np.repeat(rng.normal(size=60), 3)[:m] * 0.035
    y = np.linspace(face + 0.18, -face - 0.18, m)
    z = np.linspace(0.22, tall - 0.22, n)
    hollow = 0.34 * (1 - (y / (thick / 2)) ** 2)
    p = np.stack((np.broadcast_to(wide / 2 - 0.16 - hollow + leaf, (n, m)) + 0.012 * rng.normal(size=(n, m)), np.broadcast_to(y, (n, m)), np.repeat(z[:, None], m, 1)), -1)
    mesh("fore edge", "pages", p.reshape(-1, 3), grid_faces(n, m), {"tint": np.broadcast_to(np.clip(leaf * 18, -1, 0.7), (n, m)).ravel()})
    x = np.linspace(-wide / 2 + 0.1, wide / 2 - 0.2, 120)
    p = np.stack((np.repeat(x[:, None], m, 1), np.broadcast_to(y, (120, m)), np.broadcast_to(tall - 0.24 + leaf, (120, m)) + 0.01 * rng.normal(size=(120, m))), -1)
    mesh("head edge", "pages", p.reshape(-1, 3), grid_faces(120, m), {"tint": np.broadcast_to(np.clip(leaf * 18, -1, 0.7), (120, m)).ravel()})

    def back(q):
        band = np.zeros_like(q["s"])
        for at in (0.14, 0.32, 0.5, 0.68, 0.86):
            band = np.maximum(band, np.sqrt(np.clip(1 - ((q["s"] - at) / 0.022) ** 2, 0, 1)))
        return 0.20 * band + 0.02 * noise(q["p"], 0.8, 5), {"tint": 0.3 * band}

    sweep("spine", "leather", [(-wide / 2, 0, 0.02), (-wide / 2, 0, tall - 0.02)], thick / 2 + 0.06, 0.62, power=2.4, sides=90, up=(0, 1, 0), detail=back)
    # IRON AT THE FOUR CORNERS, each cut out like a leaf, on the lid and round its edge
    for sx in (-1, 1):
        for sz in (-1, 1):
            size, step = 2.35, 0.025
            u, v = np.meshgrid(np.arange(0, size, step), np.arange(0, size, step), indexing="ij")
            shape = np.minimum(size - 0.12 - (u + v) + 0.34 * np.abs(np.sin((u - v) * 2.55)), 9)
            inside = shape > 0
            rim = np.clip((0.17 - shape) / 0.05, 0, 1)
            stem = np.maximum(notch(np.abs(u - v), 0.0, 0.07) * (u + v < 1.75), 0)
            high = 0.13 * np.clip(shape / 0.06, 0, 1) + 0.05 * rim - 0.05 * stem
            q = np.stack((sx * (wide / 2 + 0.07 - u), face - high - 0.02, tall / 2 + sz * (tall / 2 + 0.07 - v)), -1)
            faces = grid_faces(*u.shape)
            mesh(f"corner {sx} {sz}", "iron", q.reshape(-1, 3), faces[inside.ravel()[faces].all(1)], {"gold": (0.9 * rim * (size - 0.12 - (u + v) < 0.6)).ravel()})
            for line in ([(sx * (wide / 2 + 0.04), face + 0.02, tall / 2 + sz * (tall / 2 + 0.04)), (sx * (wide / 2 + 0.04), face + 0.02, tall / 2 + sz * (tall / 2 - size + 0.25))],
                         [(sx * (wide / 2 + 0.04), face + 0.02, tall / 2 + sz * (tall / 2 + 0.04)), (sx * (wide / 2 - size + 0.25), face + 0.02, tall / 2 + sz * (tall / 2 + 0.04))]):
                sweep(f"corner's edge {sx} {sz} {line[1][0]:.1f}", "iron", line, 0.24, 0.15, power=4, sides=24, up=(0, 1, 0))
            lathe(f"boss {sx} {sz}", "iron", [(0.02, -0.02), (0.44, 0.0), (0.42, 0.12), (0.30, 0.18), (0.24, 0.34), (0.02, 0.46)], at=(sx * (wide / 2 - 0.62), face - 0.13, tall / 2 + sz * (tall / 2 - 0.62)), turn=(90, 0, 0), sides=50)
    for z in (2.55, tall - 2.55):                                           # the clasps: a strap from behind, a plate and a hook of bronze on the lid
        sweep(f"strap {z}", "cord", [(wide / 2 - 0.1, -face + 0.12, z), (wide / 2 + 0.16, -face - 0.1, z), (wide / 2 + 0.16, face + 0.35, z), (wide / 2 + 0.12, face - 0.02, z)], 0.07, 0.42, 4, sides=40, up=(1, 0, 0.01))
        sweep(f"clasp {z}", "iron", [(wide / 2 + 0.22, face + 0.75, z), (wide / 2 + 0.22, face - 0.10, z), (wide / 2 - 0.05, face - 0.20, z), (wide / 2 - 1.15, face - 0.16, z)], 0.09, lambda s: 0.50 + 0.14 * np.cos(s * 14), 4, sides=50, up=(0.7, -0.7, 0.01), gap=0.03)
        lathe(f"clasp's knob {z}", "gold", [(0.02, 0.0), (0.26, 0.02), (0.22, 0.18), (0.02, 0.26)], at=(wide / 2 - 0.72, face - 0.24, z), turn=(90, 0, 0), sides=30)
    head = crests.beast(size=5.0, step=0.018)
    rows, cols = np.meshgrid(np.arange(0, head.tall, 0.018), np.arange(0, head.wide, 0.018), indexing="ij")
    high, gold, ground = read(head, cols, rows)
    x, z = cols - head.wide / 2, rows - head.tall / 2 + tall / 2 + 0.05
    faces = grid_faces(*rows.shape)
    keep = (high > 0.02).ravel()[faces].all(1)
    mesh("crest", "gold", np.stack((x, face + 0.02 - 0.62 * high, z), -1).reshape(-1, 3), faces[keep], {"deep": 0.35 * ground.ravel()})
    round_ = np.linspace(0, TWO, 300, endpoint=False)
    rope("crest's ring", "gold", np.stack((2.05 * np.cos(round_), np.full(300, face - 0.05), tall / 2 + 2.05 * np.sin(round_)), 1), 0.065, strands=2, pitch=0.24, closed=True)
    return -24, 7, 0


RECIPES = {"Ring_Band": ring_band, "Ring_Signet": ring_signet, "Ring_Loop": ring_loop, "Ring_Circle": ring_circle, "Ring_Coil": ring_coil, "Ring_Halo": ring_halo,
           "Necklace_Amulet": necklace_amulet, "Necklace_Pendant": necklace_pendant, "Necklace_Torc": necklace_torc, "Necklace_Locket": necklace_locket,
           "Necklace_Talisman": necklace_talisman, "Necklace_Charm": necklace_charm, "Relic_Idol": relic_idol, "Relic_Fetish": relic_fetish,
           "Relic_Reliquary": relic_reliquary, "Relic_Effigy": relic_effigy, "Relic_Totem": relic_totem, "Relic_Codex": relic_codex}


#: The centimetres of one unit of each recipe: a ring is 18 to 20 mm wide inside, a neck ring 15 cm, a pendant 4 to 7 cm high, a relic 15 to 25 cm.
CM = {"Ring": 0.24, "Necklace": 0.60, "Necklace_Torc": 1.75, "Necklace_Talisman": 1.1, "Relic": 2.0}


# pictures ------------------------------------------------------------------------------------------------------------


def take(folder, names, size=1024):
    import small_kit

    for name in names or RECIPES:
        small_kit.fresh()
        small_kit.SCALE[0] = CM.get(name, CM[name.split("_")[0]])
        try:
            view = RECIPES[name]()
        except Exception:                                                # the others are still taken
            traceback.print_exc()
            continue
        small_kit.shot(folder / f"{name}.png", *view, size=size)
        print("TAKEN", name, flush=True)


def shrink(folder, out, names):
    from PIL import Image

    out.mkdir(parents=True, exist_ok=True)
    for name in names or RECIPES:
        Image.open(folder / f"{name}.png").convert("RGBA").resize((256, 256), Image.LANCZOS).save(out / f"T_Item_{name}.png")


def sheet(out, file, others):
    """Every piece at 256, 96 and 48 dots in a cell of the inventory (`CellInteriorColour`), then the `others` in the same way."""
    from PIL import Image, ImageDraw, ImageFont

    font = ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 15)
    paths = [out / f"T_Item_{name}.png" for name in RECIPES if (out / f"T_Item_{name}.png").exists()] + [pathlib.Path(p) for p in others]
    wide, high = 272, 256 + 24 + 104 + 12
    page = Image.new("RGB", (6 * wide + 8, -(-len(paths) // 6) * high + 8), (11, 10, 10))
    for k, path in enumerate(paths):
        x, y = 8 + (k % 6) * wide, 8 + (k // 6) * high
        whole = Image.open(path).convert("RGBA")
        ImageDraw.Draw(page).text((x, y), path.stem.removeprefix("T_Item_").replace("_", " "), font=font, fill=(205, 188, 155))
        for size, left, top in ((256, 0, 22), (96, 0, 282), (48, 110, 306), (48, 172, 306)):
            ground = Image.new("RGB", (size + 4, size + 4), (74, 58, 36))
            ground.paste((20, 19, 18) if left < 172 else (34, 30, 26), (2, 2, size + 2, size + 2))
            item = whole if size == 256 else whole.resize((size, size), Image.LANCZOS)
            ground.paste(item, (2, 2), item)
            page.paste(ground, (x + left, y + top))
    page.save(file)


if __name__ == "__main__":
    words = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
    if words[0] == "take":
        take(pathlib.Path(words[1]), words[2:])
    elif words[0] == "shrink":
        shrink(pathlib.Path(words[1]), pathlib.Path(words[2]), words[3:])
    else:
        sheet(pathlib.Path(words[1]), pathlib.Path(words[2]), words[3:])
