"""Things that stand in the Void's dungeons, made from nothing: stone that the Void's flesh has grown through.

    blender --background --factory-startup --python void_things.py -- <folder> <thing> ...

For each thing it writes the light body as `<thing>.fbx`, its three pictures and two views of it. The things:

`column`   a broken column, pulled over by tentacles that hold it
`eyestone` a split boulder with eyes in the crack
`maw`      a ring of torn-up paving with a mouth in the middle
`arch`     a broken arch, flesh and teeth on its inner side
`cocoon`   an egg of flesh hung on strands between three stones

NOTHING HERE USES AN ART PACK, so unlike the Voidling's body these may go into git.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import numpy as np  # noqa: E402
import pieces  # noqa: E402
import voidling_game as game  # noqa: E402
from field import Ball, Cone, Field, Tube, _rotation, noise, ridges, shards, spline  # noqa: E402
from voidling import Piece  # noqa: E402

bpy = kit.bpy
FACES = 5200


class Rock:
    """A stone with flat broken sides: an egg cut by planes."""

    def __init__(self, centre, radii, seed, turn=(0, 0, 0), cuts=15, deep=0.60):
        self.ball = Ball(centre, radii, turn)
        ways = np.random.default_rng(seed).normal(size=(cuts, 3))
        ways /= np.linalg.norm(ways, axis=1, keepdims=True)
        self.ways = ways @ self.ball.m.T
        self.far = np.linalg.norm(ways * self.ball.r, axis=1) * np.random.default_rng(seed + 1).uniform(deep, 0.95, cuts)

    def box(self):
        return self.ball.box()

    def __call__(self, p):
        flat = (p - self.ball.c) @ self.ways.T - self.far
        return np.maximum(self.ball(p), flat.max(-1))


class Block:
    """A box with rounded edges."""

    def __init__(self, centre, half, turn=(0, 0, 0), edge=1.5):
        self.c, self.h, self.m, self.edge = np.array(centre, float), np.array(half, float) - edge, _rotation(turn), edge

    def box(self):
        reach = np.abs(self.m) @ (self.h + self.edge)
        return self.c - reach, self.c + reach

    def __call__(self, p):
        q = np.abs((p - self.c) @ self.m) - self.h
        return np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(q.max(-1), 0) - self.edge


class Drum:
    """A piece of a column with hollows down its sides, from one broken end to the other."""

    def __init__(self, a, b, thick, seed, flutes=12, broken=5.0):
        self.a, self.b, self.thick, self.seed, self.flutes, self.broken = np.array(a, float), np.array(b, float), thick, seed, flutes, broken

    def box(self):
        return np.minimum(self.a, self.b) - self.thick - self.broken, np.maximum(self.a, self.b) + self.thick + self.broken

    def __call__(self, p):
        way = self.b - self.a
        long = np.linalg.norm(way)
        way = way / long
        side = np.cross(way, (0.0, 1.0, 0.0) if abs(way[1]) < 0.9 else (1.0, 0.0, 0.0))
        side /= np.linalg.norm(side)
        q = p - self.a
        along = q @ way
        x, y = q @ side, q @ np.cross(way, side)
        far = np.hypot(x, y)
        round_ = far - self.thick + 0.055 * self.thick * (1 - np.abs(np.sin(np.arctan2(y, x) * self.flutes / 2)))
        ends = np.abs(along - long / 2) - long / 2 + self.broken * (0.5 + 0.5 * noise(p, self.thick * 0.7, self.seed))
        return np.maximum(round_, ends) * 0.85


class Thing:
    """Stone and flesh kept apart until the end, so that each point knows which of the two it is."""

    def __init__(self, low, high, step=1.7):
        self.stone, self.flesh = Field(low, high, step), Field(low, high, step)
        self.pieces: list[Piece] = []
        #: Where no light comes from: a shape, and how many centimetres it takes to go dark.
        self.dark: list[tuple[object, float]] = []

    def whole(self, soft=5.0):
        f = Field(self.stone.low, self.stone.low + (self.stone.size - 1) * self.stone.step, self.stone.step)
        a, b = self.stone.d, self.flesh.d
        h = np.maximum(soft - np.abs(a - b), 0) / soft
        f.d = (np.minimum(a, b) - h * h * soft * 0.25).astype(np.float32)
        return f

    def limb(self, points, radii, soft=6.0):
        """A thick tentacle that is part of the body itself."""
        line = spline(points, 26)
        thick = np.interp(np.linspace(0, 1, 26), np.linspace(0, 1, len(radii)), radii)
        self.flesh.add(Tube(line, thick), soft)
        return line, thick


def on_skin(rng, f, thing, want, apart, flesh=True, up=-0.2, box=None):
    """Points on the surface where the flesh (or the stone) is outermost, none closer together than `apart`."""
    corners, faces = kit.quads_of(f)
    at = corners[faces].mean(1)
    away = f.slope(at)
    is_flesh = thing.flesh.at(at) < thing.stone.at(at)
    good = (is_flesh == flesh) & (away[:, 2] > up) & (at[:, 2] > 8)
    if box is not None:
        good &= np.all((at > box[0]) & (at < box[1]), axis=1)
    found = []
    for k in rng.permutation(np.nonzero(good)[0]):
        if all(np.linalg.norm(at[k] - p) > gap for p, _, gap in found):
            found.append((at[k], away[k], apart * rng.uniform(0.7, 1.5)))
        if len(found) == want:
            break
    return [(p, u) for p, u, _ in found]


def eyes(rng, f, thing, want, sizes=(2.6, 4.6, 8.5), apart=13.0, box=None):
    for k, (p, u) in enumerate(on_skin(rng, f, thing, want, apart, up=0.0, box=box)):
        size = sizes[2] if k < max(1, want // 7) else sizes[1] if k < want // 2 else sizes[0]
        kind = ("eye_open", "eye_half", "eye_open", "eye_slit")[int(rng.integers(4))]
        thing.pieces.append(Piece(kind, p - u * size * 0.55, u, size * rng.uniform(0.85, 1.15), rng.uniform(-0.6, 0.6)))


def tentacles(rng, f, thing, want, long, box=None, kind="tentacle", droop=1.0, thick=0.04):
    for p, u in on_skin(rng, f, thing, want, 13, up=-0.5, box=box):
        far = long * rng.uniform(0.6, 1.3)
        side = rng.normal(size=3) * 0.5
        way = u + side - u * (side @ u)
        t = np.linspace(0, 1, 13)[:, None]
        wave = np.cross(way, (0.3, 0.2, 1.0))
        path = p - u * 1.5 + far * (t * way * (1 - 0.3 * t) + 0.12 * np.sin(t * 5 + rng.uniform(0, 6)) * wave * t) - np.array((0, 0, 1.0)) * far * droop * 0.55 * t**2
        path[:, 2] = np.maximum(path[:, 2], 2.0)
        thing.pieces.append(Piece(kind, p, u, far * thick, path=path, sway=1.0))


def teeth(rng, thing, places, inward, size):
    for p, way in zip(places, inward, strict=True):
        if rng.random() < 0.12:
            continue
        kind = "tooth_broken" if rng.random() < 0.2 else "tooth"
        way = way + rng.normal(size=3) * 0.22
        thing.pieces.append(Piece(kind, p, way, size * rng.uniform(0.6, 1.35), rng.uniform(-0.5, 0.5)))


# the things -------------------------------------------------------------------------------------------------------------


def column(seed=3):
    rng = np.random.default_rng(seed)
    t = Thing((-125, -115, -6), (125, 115, 285))
    t.stone.add(Block((0, 0, 9), (52, 52, 11), (2, -1, 8), 2.5), 0.5)
    t.stone.add(Block((2, 1, 25), (43, 43, 7), (1, -2, 8), 2.5), 0.5)
    t.stone.add(Drum((2, 0, 30), (9, -4, 124), 31, 1), 0.5)
    t.stone.add(Drum((13, -7, 122), (34, -13, 212), 29, 2, broken=9), 0.5)
    t.stone.add(Drum((31, -12, 205), (55, -21, 262), 28, 3, broken=24), 0.5)
    for k in range(9):
        turn = rng.uniform(0, 6.28)
        t.stone.add(Rock((np.cos(turn) * rng.uniform(62, 98), np.sin(turn) * rng.uniform(62, 95), 5), rng.uniform(8, 19, 3), 20 + k), 0.5)
    for start, turns, thick, climb in ((0.4, 1.5, 11, 215), (2.5, -1.2, 9, 165), (4.4, 0.9, 12.5, 118), (5.4, 1.6, 7, 252)):
        s = np.linspace(0, 1, 11)
        middle = np.stack((np.interp(s * climb, (30, 124, 212, 262), (2, 11, 34, 64)), np.interp(s * climb, (30, 124, 212, 262), (0, -5, -13, -21))), 1)
        out = np.interp(s, (0, 0.16, 0.3, 1), (104, 62, 35, 31))
        turn = start + turns * 2 * np.pi * np.clip(s - 0.12, 0, 1)
        line = np.c_[middle[:, 0] + np.cos(turn) * out, middle[:, 1] + np.sin(turn) * out, 4 + s**1.15 * climb]
        t.limb(line, (thick * 0.75, thick * 1.25, thick, thick * 0.75, thick * 0.25))
    f = t.whole()
    eyes(rng, f, t, 20)
    tentacles(rng, f, t, 15, 48)
    return t, f


def eyestone(seed=5):
    rng = np.random.default_rng(seed)
    t = Thing((-115, -100, -6), (115, 100, 155))
    t.stone.add(Rock((-42, 0, 48), (62, 74, 88), 4, (0, -10, 10), 14), 1)
    t.stone.add(Rock((48, 6, 40), (52, 66, 72), 9, (0, 17, -14), 14), 1)
    for k in range(8):
        turn = rng.uniform(0, 6.28)
        t.stone.add(Rock((np.cos(turn) * 92, np.sin(turn) * 80, 4), rng.uniform(7, 17, 3), 40 + k), 0.5)
    t.stone.cut(Tube(spline([(-2, -110, 60), (9, -45, 70), (-3, 8, 80), (8, 60, 72), (2, 110, 60)], 14), 27), 3)
    t.stone.cut(Tube(spline([(4, -30, 100), (-34, -22, 104), (-72, -40, 84), (-110, -34, 60)], 10), (13, 11, 8, 6, 5, 5, 4, 4, 3, 3)), 2)
    for p, r in (((4, -44, 36), (24, 34, 42)), ((0, 8, 44), (26, 36, 55)), ((5, 46, 34), (24, 30, 38)), ((-30, -26, 84), (30, 12, 14))):
        t.flesh.add(Ball(p, r), 10)
    for p in ((2, -58, 58), (8, -26, 84), (-6, 6, 95), (6, 34, 78), (-34, -26, 96), (10, -74, 34), (4, 62, 52)):
        t.flesh.add(Ball(p, rng.uniform(9, 16)), 6)
    f = t.whole(3.5)
    eyes(rng, f, t, 40, (3.2, 6.5, 13.0), 10)
    tentacles(rng, f, t, 14, 46)
    return t, f


def maw(seed=7):
    rng = np.random.default_rng(seed)
    t = Thing((-165, -150, -6), (165, 150, 92), 1.8)
    around = np.linspace(0, 2 * np.pi, 40, endpoint=False)
    for k, turn in enumerate(np.linspace(0, 2 * np.pi, 13, endpoint=False) + 0.1):
        far = rng.uniform(98, 122)
        tilt = rng.uniform(24, 50)
        t.stone.add(Block((far * np.cos(turn), far * 0.9 * np.sin(turn), rng.uniform(16, 27)), (rng.uniform(20, 31), rng.uniform(19, 29), 6),
                          (0, -tilt, np.degrees(turn) + rng.uniform(-14, 14)), 1.6), 0.5)
        if k % 2:
            t.stone.add(Rock((far * 1.2 * np.cos(turn + 0.2), far * 1.08 * np.sin(turn + 0.2), 4), rng.uniform(7, 14, 3), 60 + k), 0.5)
    ring = np.c_[72 * np.cos(around), 60 * np.sin(around), 33 + 9 * np.sin(2 * around + 1) + 5 * np.sin(5 * around)]
    t.flesh.add(Tube(np.vstack((ring, ring[:1])), 17), 6)
    t.flesh.add(Tube(np.vstack((ring, ring[:1])) * (1.3, 1.3, 0.35), 16), 14)
    t.flesh.add(Ball((0, 0, 2), (80, 68, 13)), 10)
    t.flesh.cut(Cone((0, 0, 70), (0, 0, 30), 58, 24), 9)
    t.dark.append((Ball((0, 0, 14), (34, 27, 20)), 13.0))
    f = t.whole(4)
    for share, high, size, lean, count in ((0.95, 16, 30, 0.35, 23), (0.80, 4, 22, 0.8, 21), (0.60, -9, 15, 1.1, 17)):
        turn = np.linspace(0, 2 * np.pi, count, endpoint=False) + rng.normal(0, 0.06, count)
        places = np.c_[72 * share * np.cos(turn), 60 * share * np.sin(turn), 33 + high + 9 * np.sin(2 * turn + 1)]
        teeth(rng, t, places - (0, 0, 4), np.c_[-np.cos(turn) * lean, -np.sin(turn) * lean, np.ones(count)], size)
    eyes(rng, f, t, 26, (3.0, 5.4, 10.0), 15, ((-150, -140, 14), (150, 140, 90)))
    tentacles(rng, f, t, 16, 55, droop=0.6)
    return t, f


def arch(seed=9):
    rng = np.random.default_rng(seed)
    t = Thing((-215, -65, -6), (215, 65, 345), 1.9)
    for side in (-1, 1):
        t.stone.add(Block((side * 150, 0, 14), (43, 42, 15), (0, 0, 3 * side), 2.5), 0.5)
        for k in range(4 if side < 0 else 3):
            t.stone.add(Block((side * (150 + rng.uniform(-3, 3)), rng.uniform(-3, 3), 50 + 46 * k), (33, 32, 22), tuple(rng.uniform(-3, 3, 3)), 3), 0.5)
    for k, turn in enumerate(np.linspace(172, 8, 10)):
        if k in (7,):
            continue
        a = np.radians(turn)
        t.stone.add(Block((150 * np.cos(a), rng.uniform(-3, 3), 196 + 110 * np.sin(a) - (14 if k > 7 else 0)), (27, 31, 25),
                          (rng.uniform(-4, 4), -turn + 90 + rng.uniform(-6, 6), 0), 3), 0.5)
    for k in range(7):
        t.stone.add(Rock((rng.uniform(40, 190), rng.uniform(-55, 55), 5), rng.uniform(9, 22, 3), 80 + k), 0.5)
    a = np.radians(np.linspace(196, 28, 15))
    inner = np.c_[116 * np.cos(a), 6 * np.sin(3 * a), np.where(a > np.pi, 120, 196 + 80 * np.sin(a))]
    inner[0] = (-120, 0, 60)
    t.limb(inner, (11, 17, 19, 16, 18, 12, 6), 10)
    t.limb([(-120, -26, 4), (-118, -36, 90), (-140, -34, 170), (-120, -30, 262), (-50, -34, 316), (20, -28, 326)], (15, 12, 10, 9, 5))
    t.limb([(-190, 20, 4), (-176, 34, 100), (-170, 22, 190), (-120, 34, 280), (-20, 26, 330)], (12, 10, 8, 7, 3))
    t.limb([(110, 40, 4), (126, 36, 60), (188, 8, 110), (140, -36, 150), (112, -8, 200)], (13, 11, 9, 8, 3))
    f = t.whole()
    for row, size in ((-10, 17), (3, 22), (13, 13)):
        turn = np.radians(np.linspace(174, 40, 19) + rng.normal(0, 2, 19))
        places = np.c_[(103 + abs(row) * 0.3) * np.cos(turn), np.full(19, row), 196 + (66 + abs(row) * 0.3) * np.sin(turn)]
        teeth(rng, t, places, np.c_[-np.cos(turn), np.full(19, row * 0.02), -np.sin(turn) - 0.25], size)
    eyes(rng, f, t, 30, (3.2, 5.8, 11.0), 17)
    tentacles(rng, f, t, 13, 62, ((-140, -60, 170), (110, 60, 330)), "strand", 1.6, 0.03)
    tentacles(rng, f, t, 9, 55)
    return t, f


def cocoon(seed=11):
    rng = np.random.default_rng(seed)
    t = Thing((-135, -125, -6), (135, 125, 235))
    for k, (x, y, h) in enumerate(((-88, 30, 105), (74, 62, 128), (40, -84, 72))):
        t.stone.add(Rock((x, y, h * 0.36), (31, 28, h * 0.72), 70 + k, (rng.uniform(-9, 9), rng.uniform(-9, 9), 0), 13), 0.5)
    egg = Ball((0, 0, 104), (45, 42, 78), (6, -7, 0))
    t.flesh.add(egg, 2)
    t.flesh.add(Ball((-6, -20, 128), (24, 22, 26)), 16)
    t.flesh.add(Ball((8, -24, 88), (22, 18, 30)), 16)
    for start in np.arange(5) * 1.26:
        s = np.linspace(0, 1, 12)
        turn, high = start + s * 3.4, 34 + 140 * s
        out = 43 * np.sqrt(np.clip(1 - ((high - 104) / 80) ** 2, 0.02, 1)) + 1
        t.limb(np.c_[out * np.cos(turn) - 0.12 * (high - 104), out * np.sin(turn) - 0.1 * (high - 104), high], (6, 5, 5, 4), 5)
    for a, b in (((-20, 6, 150), (-86, 30, 72)), ((16, 14, 160), (72, 60, 92)), ((8, -20, 120), (40, -80, 52)), ((-24, 10, 86), (-84, 32, 34)), ((26, 20, 92), (72, 58, 44))):
        a, b = np.array(a, float), np.array(b, float)
        t.limb([a, (2 * a + b) / 3 - (0, 0, 9), (a + 2 * b) / 3 - (0, 0, 11), b], (13, 7, 6, 11), 9)
    for turn in np.arange(6) * 1.05 + 0.3:
        c, s = np.cos(turn), np.sin(turn)
        t.limb([(18 * c, 18 * s, 38), (34 * c, 34 * s, 17), (64 * c, 60 * s, 6), (94 * c, 88 * s, 3)], (11, 8, 6, 2), 8)
    f = t.whole()
    eyes(rng, f, t, 26, (2.8, 5.2, 13.0), 14, ((-60, -60, 40), (60, 60, 190)))
    tentacles(rng, f, t, 12, 44)
    return t, f


THINGS = {"column": column, "eyestone": eyestone, "maw": maw, "arch": arch, "cocoon": cocoon}


# from the shape to the game's body --------------------------------------------------------------------------------------


def fine_thing(t: Thing, f: Field) -> pieces.Fine:
    corners, faces = kit.quads_of(f)
    away = f.slope(corners)
    flesh = np.clip(0.5 + (t.stone.at(corners) - t.flesh.at(corners)) / 5, 0, 1)
    # BROKEN STONE: flat faces in two sizes, and straight cracks between only some of the large ones.
    large, from_crack = shards(corners, 34, 3)
    small, from_edge = shards(corners, 11, 6)
    cracks = np.clip(1.4 - from_crack / 1.0, 0, 1) * np.clip(noise(corners, 40, 9) * 4 + 0.6, 0, 1)
    chipped = np.clip(noise(corners, 22, 5) * 3 + 0.3, 0, 1)
    grain = noise(corners, 3.2, 7) * 0.25
    sinew = ridges(corners * (1, 1, 0.45) + 3 * np.sin(corners[:, ::-1] / 9), 8.0, 1, 2)
    lift = (1 - flesh) * (3.6 * large + 1.7 * small * chipped + grain - 3.0 * cracks) + flesh * 2.0 * (sinew - 0.62)
    shade = f.shade(corners, away, (3, 7, 15))
    for shape, over in t.dark:
        shade = shade * np.clip(shape(corners) / over + 0.15, 0.0, 1)
    corners = corners + away * lift[:, None]
    # NOTHING BELOW THE FLOOR, which is drawn there already.
    corners[:, 2] = np.maximum(corners[:, 2], -3)
    layers = {"open": np.clip(shade - 0.8 * cracks * (1 - flesh), 0, 1), "flesh": flesh, "tip": np.clip(away[:, 2], 0, 1),
              "pale": np.clip(noise(corners, 34, 8) * 0.8 + 0.35, 0, 1),
              "edge": (np.clip(1 - from_crack / 1.6, 0, 1) * (1 - cracks) + 0.6 * np.clip(1 - from_edge / 0.8, 0, 1) * chipped) * (1 - flesh)}
    return pieces.Fine(corners, faces, layers, "skin")


def thing_material():
    n = kit.Nodes("stone_and_flesh")
    open_, flesh, pale, up, edge = (n.layer(k) for k in ("open", "flesh", "pale", "tip", "edge"))
    fine, wide = n.noise(3, 6, 0.65), n.noise(26, 4, 0.55)
    stone = n.mix((0.026, 0.024, 0.026), (0.068, 0.061, 0.060), n.fit(wide, 0.36, 0.66))
    stone = n.mix(stone, (0.014, 0.012, 0.014), n.fit(fine, 0.52, 0.72, 0, 0.7))
    stone = n.mix(stone, (0.13, 0.12, 0.112), n.math("MULTIPLY", n.fit(open_, 0.93, 1.0), n.fit(fine, 0.42, 0.66, 0, 0.75)))
    stone = n.mix(stone, (0.135, 0.124, 0.115), n.math("MULTIPLY", edge, n.fit(fine, 0.35, 0.6, 0.1, 0.8)))
    # DUST LIES where little light comes and the stone is level enough to hold it.
    dust = n.math("MULTIPLY", n.fit(up, 0.45, 0.9), n.fit(open_, 0.97, 0.70, 0.15, 0.85))
    stone = n.mix(stone, (0.088, 0.080, 0.074), dust)
    # THE FLESH STAINS THE STONE BESIDE IT.
    stone = n.mix(stone, (0.030, 0.012, 0.024), n.fit(flesh, 0.0, 0.35))
    dark = n.mix((0.008, 0.006, 0.008), (0.032, 0.019, 0.026), n.fit(wide, 0.38, 0.66))
    sick = n.mix((0.24, 0.165, 0.155), (0.12, 0.045, 0.070), n.fit(n.noise(14, 4), 0.40, 0.64))
    veins = n.math("MULTIPLY", n.fit(n.cells(11), 0.055, 0.0), n.fit(n.noise(17, 2), 0.42, 0.58))
    sick = n.mix(sick, (0.08, 0.015, 0.08), n.math("MULTIPLY", veins, 0.85))
    meat = n.mix(dark, sick, n.fit(n.math("ADD", pale, n.fit(fine, 0.3, 0.7, -0.38, 0.22)), 0.35, 0.85))
    share = n.fit(flesh, 0.42, 0.58)
    colour = n.mix(n.mix(stone, meat, share), (0.005, 0.003, 0.006), n.fit(open_, 0.52, 0.10))
    n.set(Base_Color=colour, Emission_Strength=0.0, Specular_IOR_Level=0.5)
    wet, dry = n.fit(fine, 0.3, 0.7, 0.18, 0.46), n.fit(fine, 0.3, 0.7, 0.68, 0.95)
    n.set(Roughness=n.math("ADD", n.math("MULTIPLY", wet, share), n.math("MULTIPLY", dry, n.math("SUBTRACT", 1.0, share))))
    n.set(Normal=n.bump(veins, 0.2, n.bump(n.noise(2.4, 6, 0.7), 0.35)))
    return n.material


def put_together(name, t: Thing, light):
    corners, faces, places, sway, first = [], [], [], [], 0
    rng = np.random.default_rng(1)
    for piece in (None, *t.pieces):
        one = light[piece.kind if piece else "skin"]
        if piece is None:
            at, far = one.corners, 0.0
        elif piece.path is not None:
            at, far = pieces.bent(one, piece.path, piece.size), piece.sway
        else:
            at, far = pieces.set_down(one, piece.place, piece.out, piece.size / (1 if piece.kind.startswith("eye") else pieces.TOOTH_LONG), piece.turn), 0.0
        corners.append(at)
        faces += [tuple(k + first for k in face) for face in one.faces]
        places += one.places
        sway.append(np.stack((far * one.along**1.4, np.full(len(at), rng.random())), 1))
        first += len(at)
    thing = game.light_object(name, pieces.Light(np.vstack(corners), faces, places, None))
    colour, sway = thing.data.color_attributes.new("Col", "BYTE_COLOR", "CORNER"), np.vstack(sway)
    which = np.empty(len(thing.data.loops), int)
    thing.data.loops.foreach_get("vertex_index", which)
    colour.data.foreach_set("color", np.c_[sway[which], np.zeros(len(which)), np.ones(len(which))].astype(np.float32).ravel())
    print("OM1", name, "triangles", sum(len(x) - 2 for x in faces), "pieces", len(t.pieces), "size", np.ptp(np.vstack(corners), 0).round())
    return thing


def main():
    folder, *names = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    for name in names or THINGS:
        t, f = THINGS[name]()
        game.bake(folder, lambda t=t, f=f: fine_thing(t, f), thing_material, name, FACES, 2048)
        light = game.light_parts(folder)
        kit.fresh_scene()
        kit.use_graphics_card(48)
        thing = put_together(name, t, light)
        thing.data.materials.append(game.game_material(folder, name))
        bpy.ops.object.select_all(action="DESELECT")
        thing.select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False,
                                 mesh_smooth_type="FACE", axis_forward="-Z", axis_up="Y", colors_type="LINEAR")
        game.void_light()
        kit.person(place=(-190, -120, 0))
        kit.game_camera(800, (0, 0, 60))
        kit.picture(folder / f"{name}_game8m.png", (1920, 1080), (0.28, 0.12, 0.72, 0.92))
        kit.camera((130, -470, 330), (0, 0, 85), 42)
        kit.picture(folder / f"{name}_near.png", (900, 900))


if __name__ == "__main__":
    main()
