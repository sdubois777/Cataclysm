"""Rough shapes for eight new creatures, so that the owner can decide on pictures: four of Death, four of the Void.

    python blender_slot.py --background --factory-startup -t 4 --python creature_ideas.py -- <folder> <death|void> [near] [game] [names]

THESE ARE NOT MODELS FOR THE GAME: nothing here counts triangles, has a picture of its surface or a bone. What each creature is and does stands in the
shared notes, `new_creatures_death_and_void_page.md`. The front is towards minus y, the creature's left is plus x, the lengths are centimetres.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import skill_models as shared  # noqa: E402
from field import Ball, Cone, Field, Tube, _rotation, noise, ridges, shards, spline, tube_mesh  # noqa: E402
from void_things import Block, Rock  # noqa: E402

bpy = kit.bpy


def v(*p):
    return np.array(p, float)


def unit(p):
    return np.asarray(p, float) / max(np.linalg.norm(p), 1e-9)


class Rough:
    """One creature: a field for each stuff it is made of, and finished pieces that stand on them."""

    def __init__(self, low, high, step, seed):
        self.box, self.fields, self.pieces, self.rng, self.seed = (low, high, step), {}, [], np.random.default_rng(seed), seed
        self.lamps = []  # where, how strong, what colour

    def add(self, stuff, shape, soft=2.0):
        if stuff not in self.fields:
            self.fields[stuff] = Field(*self.box)
        self.fields[stuff].add(shape, soft)

    def cut(self, stuff, shape, soft=1.5):
        self.fields[stuff].cut(shape, soft)

    def tube(self, stuff, row, thick, sides=8, squash=1.0):
        corners, faces, along = tube_mesh(row, thick, sides, squash)
        self.pieces.append((stuff, corners, faces, {"along": along}))

    def ball(self, stuff, place, size):
        t = np.linspace(-1, 1, 9)
        self.tube(stuff, np.asarray(place) + size * t[:, None] * v(0, 0, 1), size * np.sqrt(np.maximum(1 - t**2, 1e-4)), 14)


    def shine(self, place, size, power=1.0, stuff="light"):
        """A place that glows from inside: a soft ball, and a lamp that lights what lies round it."""
        self.ball(stuff, place, size)
        self.lamps.append((np.asarray(place, float), power, (0.36, 0.60, 1.0) if stuff == "light" else (0.42, 0.13, 1.0)))


class Slab:
    """A gravestone: a flat stone whose top is an arch."""

    def __init__(self, centre, half, turn):
        self.c, self.h, self.m = np.asarray(centre, float), np.asarray(half, float), _rotation(turn)

    def box(self):
        reach = np.abs(self.m) @ self.h
        return self.c - reach, self.c + reach

    def __call__(self, p):
        q = (p - self.c) @ self.m
        x, y, z = np.abs(q[..., 0]), np.abs(q[..., 1]), q[..., 2]
        spring = self.h[2] - self.h[0] * 0.8
        arch = np.hypot(x, np.maximum(z - spring, 0) / 0.8) - self.h[0]
        return np.maximum(np.maximum(arch, y - self.h[1]), -z - self.h[2])


def band(r, ring, up, wide, thick=1.1, stuff="iron"):
    """A flat iron band along a closed ring of points."""
    ring = np.asarray(ring, float)[:-1]
    middle, up = ring.mean(0), unit(up)
    out = np.array([unit(p - middle - up * ((p - middle) @ up)) for p in ring])
    n = len(ring)
    corners = np.concatenate([ring + out * o + up * u for o, u in ((thick, wide / 2), (thick, -wide / 2), (-thick, -wide / 2), (-thick, wide / 2))])
    faces = [(a * n + k, a * n + (k + 1) % n, (a + 1) % 4 * n + (k + 1) % n, (a + 1) % 4 * n + k) for a in range(4) for k in range(n)]
    r.pieces.append((stuff, corners, faces, {"along": np.zeros(len(corners))}))


# parts every creature may have --------------------------------------------------------------------------------------------------


def arm(r, stuff, a, b, c, thick, goes, long=15.0, claws="claw", claw=5.0, spread=0.32, curl=0.5, palm=None, fingers=4):
    """A bare arm from shoulder to elbow to wrist, and a hand whose fingers go `goes` and bend down by `curl`."""
    rng = r.rng
    a, b, c, goes = (np.asarray(k, float) for k in (a, b, c, unit(goes)))
    out = unit(np.cross(c - a, b - a)) if np.linalg.norm(np.cross(c - a, b - a)) > 1 else v(1, 0, 0)
    r.add(stuff, Ball(a, thick * 1.45), thick * 0.8)
    r.add(stuff, Tube((a, a * 0.6 + b * 0.4, b), np.array((1.20, 1.10, 0.72)) * thick), thick * 0.7)
    r.add(stuff, Ball(b, thick * 0.98), thick * 0.5)
    for s in (1, -1):
        r.add(stuff, Tube((b + s * out * thick * 0.35, b * 0.65 + c * 0.35 + s * out * thick * 0.52, c + s * out * thick * 0.30), np.array((0.52, 0.55, 0.40)) * thick), thick * 0.35)
    palm = thick * 1.0 if palm is None else palm
    across = np.cross(goes, (0, 0, 1.0))
    across = unit(across) if np.linalg.norm(across) > 0.2 else v(1, 0, 0)
    end = c + goes * palm * 1.7
    r.add(stuff, Tube((c, end), (palm * 0.72, palm * 0.95)), palm * 0.5)
    for k in range(fingers + 1):
        thumb = k == fingers
        share = 0.0 if thumb else (k - (fingers - 1) / 2) / max((fingers - 1) / 2, 1)
        root = end + across * share * palm * 0.95 if not thumb else c + goes * palm * 0.5 - across * palm * 0.8
        way = unit(goes + across * (share * spread if not thumb else -1.1) + rng.normal(size=3) * 0.06)
        far = long * (0.72 if thumb else 1.0 - 0.16 * abs(share)) * rng.uniform(0.9, 1.1)
        one, two = root + way * far * 0.5 + v(0, 0, far * 0.06), root + way * far * 0.92 - v(0, 0, far * curl * 0.45)
        tip = two + unit(way - v(0, 0, 0.6 + curl)) * claw
        fat = palm * 0.34
        for p, least in ((one, fat), (two, fat * 0.8), (tip, 0.4)):
            p[2] = max(p[2], least)
        r.add(stuff, Tube((root, one, two), (fat * 1.1, fat, fat * 0.8)), fat * 0.7)
        r.add(stuff, Ball(one, fat * 1.22), fat * 0.4)
        if claws:
            r.tube(claws, spline((two + (one - two) * 0.15, two * 0.45 + tip * 0.55 + v(0, 0, claw * 0.10), tip), 6), fat * np.array((0.85, 0.80, 0.66, 0.48, 0.28, 0.05)), 7)


def leg(r, stuff, hip, knee, heel, thick, toes=(0, -1, 0), foot=17.0):
    hip, knee, heel, toes = (np.asarray(k, float) for k in (hip, knee, heel, unit(toes)))
    r.add(stuff, Tube((hip, hip * 0.55 + knee * 0.45, knee), np.array((1.35, 1.20, 0.80)) * thick), thick)
    r.add(stuff, Ball(knee + toes * thick * 0.25, thick * 0.95), thick * 0.5)
    r.add(stuff, Tube((knee, knee * 0.65 + heel * 0.35 - toes * thick * 0.3, heel), np.array((0.80, 0.92, 0.52)) * thick), thick * 0.6)
    r.add(stuff, Ball(heel, thick * 0.60), thick * 0.4)
    side = np.cross(toes, (0, 0, 1.0))
    for k in range(4):
        tip = heel + toes * foot * (1 - 0.07 * k) + side * (k - 1.5) * thick * 0.42
        tip[2] = 1.6
        r.add(stuff, Tube((heel - v(0, 0, thick * 0.1), (heel + tip) / 2 + v(0, 0, 1.0), tip), (thick * 0.42, thick * 0.32, thick * 0.20)), thick * 0.3)


def ribs(r, stuff, line, first, last, many, wide, deep, thick=1.5, closed=150, missing=()):
    """Ribs round a spine (`line`, from the hips up): the light of these creatures sits inside them."""
    line = spline(line, 60)
    ahead = np.gradient(line, axis=0)
    ahead /= np.linalg.norm(ahead, axis=1, keepdims=True)
    for k in range(many):
        i = int(round(59 * (first + (last - first) * k / (many - 1))))
        under = unit(np.cross((1.0, 0, 0), ahead[i]))
        under = under if under @ v(0, -1, -0.5) > 0 else -under
        grow = np.interp(k / (many - 1), (0, 0.35, 0.8, 1), (0.78, 1.0, 0.96, 0.66))
        for s in (1, -1):
            if (k, s) in missing:
                continue
            a = np.radians(np.linspace(6, closed * r.rng.uniform(0.9, 1.05), 10))
            rib = line[i] + s * (wide * grow * np.sin(a))[:, None] * v(1, 0, 0) + (deep * grow * 0.55 * (1 - np.cos(a)))[:, None] * under - (deep * 0.22 * np.sin(a / 1.7))[:, None] * ahead[i]
            r.add(stuff, Tube(rib, thick * np.linspace(1.15, 0.7, 10)), thick * 0.6)
    for k in range(int(59 * first) - 6, 60, 4):
        under = unit(np.cross((1.0, 0, 0), ahead[max(k, 0)]))
        under = under if under @ v(0, -1, -0.5) > 0 else -under
        r.add(stuff, Cone(line[max(k, 0)], line[max(k, 0)] - under * thick * 3.0, thick * 1.7, thick * 0.9), thick)
    r.add(stuff, Tube(line, thick * 1.9), thick)
    return line


def cloth(r, top, bottom, folds=5.0, deep=3.0, torn=0.35, out=None, stuff="cloth"):
    """A hanging sheet between two rows of points; its lower edge is torn, its folds are not even."""
    across, down = 90, 26
    a, b = spline(top, across), spline(bottom, across)
    u = np.linspace(0, 1, across)
    rng = r.rng
    phase = rng.uniform(0, 9)
    short = 1 - torn * np.clip(0.45 + 0.9 * noise(np.stack((u * 14, u * 0, u * 0), 1), 1.0, r.seed + int(phase * 10)) + 0.5 * noise(np.stack((u * 45, u * 0, u * 0), 1), 1.0, r.seed + 3), 0, 1)
    out = np.cross(unit(a[-1] - a[0]), unit(b[across // 2] - a[across // 2])) if out is None else np.asarray(out, float)
    rows = []
    for t in np.linspace(0, 1, down):
        s = t * short
        wave = np.sin(u * folds * 2 * np.pi + phase + 1.6 * np.sin(u * 5 + phase)) * (0.25 + 0.75 * t) + 0.5 * np.sin(u * folds * 4.7 + 2 * phase + t * 2)
        p = a * (1 - s)[:, None] + b * s[:, None] + (deep * wave)[:, None] * out + v(0, 0, 1) * (0)
        p[:, 2] = np.maximum(p[:, 2], 0.8 + 0.6 * (1 + wave))
        rows.append(p)
    corners = np.concatenate(rows)
    faces = [(j * across + i, j * across + i + 1, (j + 1) * across + i + 1, (j + 1) * across + i) for j in range(down - 1) for i in range(across - 1)]
    r.pieces.append((stuff, corners, faces, {"along": np.repeat(np.linspace(0, 1, down), across)}))


def chain(r, row, size=5.0, stuff="iron"):
    """Links along a row of points, every second one turned by a quarter."""
    row = np.asarray(row, float)
    fine = spline(row, 40 * len(row))
    gone = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(fine, axis=0), axis=1))))
    spots = np.arange(size * 0.5, gone[-1], size * 1.18)
    for k, s in enumerate(spots):
        p, q = (np.array([np.interp(x, gone, fine[:, n]) for n in range(3)]) for x in (s, min(s + 1, gone[-1])))
        way = unit(q - p) if s + 1 < gone[-1] else unit(fine[-1] - fine[-3])
        side = unit(np.cross(way, (0.31, 0.2, 0.93)))
        side = side if k % 2 else np.cross(way, side)
        t = np.linspace(0, 2 * np.pi, 13)
        r.tube(stuff, p + (size * 0.82 * np.cos(t))[:, None] * way + (size * 0.46 * np.sin(t))[:, None] * side, size * 0.17, 6)


def nail(r, tip, head, thick=1.7, stuff="iron"):
    """A coffin nail as long as a forearm, square and not straight, with a flat head."""
    tip, head = np.asarray(tip, float), np.asarray(head, float)
    way, side = unit(head - tip), r.rng.normal(size=3)
    r.tube(stuff, (tip, tip * 0.5 + head * 0.5 + side * 0.5, head), (0.15, thick * 0.75, thick), 4)
    r.tube(stuff, (head - way * 0.6, head, head + way * 1.3, head + way * 1.9), (thick * 1.3, thick * 2.3, thick * 2.1, 0.3), 7)


class Coffin:
    """Six-sided: narrow at the head (its own plus z), widest at the shoulders, narrower at the feet."""

    def __init__(self, centre, long, wide, thick, turn):
        self.c, self.m, self.l, self.w, self.t = np.asarray(centre, float), _rotation(turn), long / 2, wide / 2, thick / 2
        self.sides = []
        for (x0, z0), (x1, z1) in (((wide / 2, long * 0.20), (wide * 0.27, long / 2)), ((wide / 2, long * 0.20), (wide * 0.29, -long / 2))):
            n = unit((abs(z1 - z0), abs(x1 - x0) * np.sign(z1 - z0)))
            self.sides.append((*n, n @ (x0, z0)))

    def box(self):
        reach = np.abs(self.m) @ v(self.w, self.t, self.l)
        return self.c - reach, self.c + reach

    def __call__(self, p):
        q = (p - self.c) @ self.m
        x, y, z = np.abs(q[..., 0]), q[..., 1], q[..., 2]
        out = np.maximum(np.abs(y) - self.t, np.abs(z) - self.l)
        for a, b, d in self.sides:
            out = np.maximum(out, a * x + b * z - d)
        return out

    def at(self, x, y, z):
        """A place on it: shares of half the width, thickness and length."""
        return self.c + self.m @ v(x * self.w, y * self.t, z * self.l)


def coffin(r, centre, long, wide, thick, turn, bands=True):
    """The box, a lid that overhangs, and three iron bands."""
    one = Coffin(centre, long, wide, thick, turn)
    r.add("wood", one, 0.8)
    lid = Coffin(one.at(0, 1.05, 0), long * 1.05, wide * 1.10, thick * 0.20, turn)
    r.add("wood", lid, 0.3)
    r.add("wood", Coffin(one.at(0, 1.30, 0), long * 0.84, wide * 0.72, thick * 0.16, turn), 0.3)
    for z in (0.62, 0.05, -0.62) if bands else ():
        half = np.interp(z, (-1, 0.4, 1), (0.58, 1.0, 0.54)) * 1.16
        r.tube("iron", [one.at(*p, z) for p in ((-half, -1.12), (-half, 1.32), (half, 1.32), (half, -1.12), (-half, -1.12))], thick * 0.045 + 0.7, 4)
    return one


# Death ----------------------------------------------------------------------------------------------------------------------------


def unburied():
    """The swarm: the upper half of a dried corpse in a torn black burial cloth, a sack tied over its head. It drags itself along on long arms."""
    r = Rough((-90, -100, -2), (90, 110, 105), 0.8, 3)
    line = (v(2, 40, 13), v(1, 24, 22), v(0, 8, 36), v(-1, -8, 48), v(-1, -19, 56))
    whole = ribs(r, "hide", line, 0.38, 0.92, 7, 16, 25, 1.6, 140, missing=((2, 1), (3, 1)))
    r.shine(whole[36] + v(0, 1, -7), 5.0, 0.7)
    # THE SPINE GOES ON behind the last rib and ends in nothing.
    tail = spline((v(2, 40, 13), v(6, 55, 8), v(1, 70, 5), v(5, 84, 3.5)), 24)
    r.add("bone", Tube(tail, np.linspace(2.6, 1.3, 24)), 1.5)
    for k in range(1, 24, 3):
        r.add("bone", Ball(tail[k], (4.2 - 0.09 * k, 2.0, 3.2 - 0.06 * k)), 1.0)
    # SHOULDERS drawn up to the ears; one arm far ahead with its claws in the floor, the other props the body up.
    for a in ((v(-1, -14, 53), v(21, -16, 56)), (v(-1, -14, 53), v(-20, -10, 50))):
        r.add("hide", Tube((a[0], a[0] * 0.5 + a[1] * 0.5 + v(0, 3, 4), a[1]), (4.5, 4.0, 5.0)), 4)
    arm(r, "hide", v(22, -17, 55), v(35, -44, 47), v(27, -76, 12), 4.7, (-0.12, -1, -0.25), 17, "claw", 6, 0.42)
    arm(r, "hide", v(-21, -10, 50), v(-47, 4, 46), v(-45, -20, 9), 4.7, (-0.35, -0.9, -0.2), 16, "claw", 6, 0.40)
    # THE SACK: a knot at the neck, two corners that stand off, sunken where the mouth is.
    neck, head = v(-1, -22, 57), v(-3, -33, 66)
    r.add("hide", Tube((v(-1, -17, 54), neck, head), (5, 4.4, 6)), 3)
    r.add("sack", Ball(head + v(0, -1, 1), (10.5, 12.0, 12.5), (28, 8, -6)), 2)
    # TOO LARGE FOR THE HEAD: its empty end hangs over backwards and to one side.
    r.add("sack", Tube(spline((head + v(-1, 3, 7), head + v(-6, 12, 13), head + v(-13, 20, 8), head + v(-17, 23, -3)), 9), (9, 8.5, 7.4, 6.4, 5.6, 5.0, 4.4, 3.8, 2.6)), 4)
    r.add("sack", Tube((neck + v(0, 2, 1), neck + v(0, 5, -5)), (7.5, 11)), 3)
    r.cut("sack", Ball(head + v(0.5, -12, -4), (4.5, 4.0, 3.0), (30, 0, 0)), 3.5)
    t = np.linspace(0, 2 * np.pi, 15)
    for up in (0.0, 1.9):
        r.tube("rope", neck + v(0, -1, 2 + up) + np.stack((8.2 * np.cos(t), 8.0 * np.sin(t), 2.4 * np.sin(t)), 1), 1.0, 6)
    r.tube("rope", spline((neck + v(5, -7, 1), neck + v(8, -13, -8), neck + v(6, -14, -20)), 10), 0.9, 6)
    # THE BURIAL CLOTH, over one shoulder and the hips, trailing behind.
    cloth(r, (v(-22, -6, 57), v(-8, 0, 55), v(6, 2, 52), v(17, 4, 46)), (v(-62, 48, 3), v(-34, 78, 2), v(-10, 84, 2), v(6, 60, 4)), 4, 2.6, 0.55, (0, -0.3, 1))
    cloth(r, (v(-14, 24, 26), v(0, 28, 27), v(15, 22, 26)), (v(14, 62, 3), v(34, 66, 2), v(52, 38, 2)), 4, 2.4, 0.5, (0, -0.2, 1))
    return r


def mound():
    """The same creature under the ground: a low heap of black earth that runs, with a furrow behind it and the tips of one hand."""
    r = Rough((-75, -70, -2), (75, 150, 60), 1.0, 5)
    r.add("earth", Ball((0, 2, -4), (40, 34, 27)), 6)
    r.add("earth", Tube(spline((v(0, 20, -4), v(6, 70, -9), v(-6, 135, -12)), 12), np.linspace(27, 15, 12)), 12)
    for _ in range(70):
        t = r.rng.uniform(0, 1) ** 1.6
        x, y = r.rng.normal() * (27 - 9 * t), -22 + 150 * t
        r.add("earth", Rock((x, y, r.rng.uniform(1, 9) + 14 * (1 - t) * np.exp(-((x / 26) ** 2))), r.rng.uniform(3, 9, 3) * (1 - 0.45 * t), int(r.rng.integers(999))), 1.2)
    # THE FLOOR'S OWN SLABS are pushed up and lie aslant on both sides.
    for x, y, z, half, turn in ((-37, -10, 11, (15, 12, 2.6), (12, 44, 20)), (38, 4, 11, (17, 13, 2.8), (-8, -38, -12)), (-34, 38, 7, (12, 14, 2.4), (6, 32, 50)), (33, 52, 7, (13, 11, 2.4), (-10, -30, 25)), (4, -33, 9, (16, 11, 2.6), (-46, 6, 8)), (-24, 92, 5, (10, 9, 2.2), (4, 26, 15))):
        r.add("stone", Block((x, y, z), half, turn, 1.0), 1)
    arm(r, "hide", v(8, 2, 8), v(9, -6, 20), v(6, -18, 34), 4.6, (-0.1, -1, 0.3), 16, "claw", 6, 0.45, 0.7)
    return r


def pallbearer(carries=True):
    """The heavy fighter: a broad dead man in rusted iron bands, the face wrapped in black cloth, a coffin taller than himself on chains on his back."""
    r = Rough((-95, -90, -2), (95, 100, 250), 1.25, 7)
    line = (v(0, 12, 92), v(0, 14, 108), v(0, 10, 128), v(0, -3, 148), v(0, -17, 160))
    # A BROAD BODY, bent under the weight: belly gone, chest and shoulders all the more.
    r.add("hide", Ball((0, 8, 93), (21, 15, 13)), 6)
    r.add("hide", Tube(spline(line, 10), (13, 11, 10, 11, 14, 17, 19, 18, 14, 9)), 8)
    whole = ribs(r, "hide", line, 0.38, 0.86, 7, 30, 38, 2.6, 150)
    r.add("hide", Ball(whole[44] + v(0, -9, -6), (27, 17, 18), (25, 0, 0)), 5)
    # THE LIGHT under the ribs: on both flanks and, when the coffin is gone, in the open back.
    r.cut("hide", Ball((0, 6, 124), (24, 12, 13)), 3)
    r.cut("hide", Tube((v(3, 26, 108), v(2, 30, 128), v(-1, 26, 146)), (5, 10, 5)), 3)
    for s in (1, -1):
        r.cut("hide", Ball((s * 26, -2, 120), (13, 12, 12)), 3)
    ribs(r, "hide", line, 0.44, 0.78, 6, 29, 38, 2.2, 150)
    r.shine((0, 0, 122), 9, 1.6)
    for s in (1, -1):
        r.add("hide", Tube((v(s * 6, 2, 156), v(s * 22, 3, 160), v(s * 38, -5, 152)), (13, 13, 12)), 9)
        r.add("hide", Ball((s * 39, -6, 149), (14, 14, 14)), 6)
        leg(r, "hide", v(s * 13, 8, 90), v(s * (20 if s > 0 else 17), -10 if s > 0 else 2, 50), v(s * (19 if s > 0 else 18), -2 if s > 0 else 22, 8), 9.5, (s * 0.25, -1, 0), 21)
    # ONE HAND holds the chains at his breast, the other hangs as a fist.
    arm(r, "hide", v(40, -6, 148), v(53, -20, 116), v(24, -40, 118), 8.6, (-1, -0.15, 0.25), 13, None, 0, 0.12, 1.6, 8.5)
    arm(r, "hide", v(-40, -6, 148), v(-58, -1, 112), v(-50, -26, 80), 9.4, (0.1, -0.45, -1), 13, None, 0, 0.14, 1.2, 9.5)
    # THE HEAD hangs low before the chest, wrapped so tightly that it has no face.
    head = v(2, -36, 158)
    r.add("cloth", Tube((v(0, -14, 160), v(1, -26, 160), head), (11, 9.5, 10)), 5)
    r.add("cloth", Ball(head + v(0, -2, 1), (10.5, 12.5, 13.5), (24, 4, 5)), 3)
    for k in range(6):
        t = np.linspace(0, 2 * np.pi, 17)
        ring = np.stack((11.2 * np.cos(t), 13.2 * np.sin(t), (3.4 * np.sin(t + k) + 1.5 * np.cos(2 * t + k))), 1) * (1 - 0.018 * (k - 2.5) ** 2)
        r.tube("cloth", head + v(0, -2, -10 + 4.2 * k) + ring @ _rotation((24, (-1) ** k * 9, 0)).T, 1.7, 5, 0.6)
    cloth(r, (v(-9, -24, 164), v(0, -21, 169), v(9, -24, 164)), (v(-17, 14, 122), v(0, 22, 116), v(17, 14, 122)) if not carries else (v(-14, -2, 146), v(0, 2, 142), v(14, -2, 146)), 3, 1.6, 0.4, (0, 0.6, 0.6))
    # IRON BANDS round belly, chest, arms and shins, each with its rivets: they hold him together.
    for centre, size, tilt, thick in ((v(0, 8, 101), (21, 17), 6, 5.5), (v(0, -4, 141), (35, 27), 28, 6.0), (v(47, -13, 131), (12, 12), 30, 5), (v(-49, -3, 130), (12.5, 12.5), -8, 5), (v(-54, -13, 96), (10, 10), -40, 5),
                                      (v(19, -6, 30), (9.5, 10), 10, 5), (v(-18, 12, 28), (9.5, 10), -20, 5)):
        t = np.linspace(0, 2 * np.pi, 29)
        flat = abs(centre[0]) < 5 or centre[2] < 60
        m = _rotation((tilt if flat else 0, 0 if flat else tilt, 0))
        ring = centre + np.stack((size[0] * np.cos(t), size[1] * np.sin(t), 0 * t), 1) @ m.T
        band(r, ring, m @ v(0, 0, 1), thick * 1.7)
        for q in ring[::4]:
            r.ball("iron", q + unit(q - centre) * 1.6, 1.5)
    cloth(r, (v(-20, -3, 92), v(0, -9, 90), v(20, -3, 92)), (v(-24, -9, 40), v(0, -20, 34), v(23, -8, 44)), 4, 2.6, 0.5, (0, -1, 0))
    cloth(r, (v(-19, 18, 94), v(0, 24, 92), v(19, 18, 94)), (v(-24, 32, 34), v(0, 40, 26), v(24, 30, 38)), 4, 2.6, 0.5, (0, 1, 0))
    # THE YOKE: a beam across the shoulders with a hook at each end; it stays on his back when the coffin is gone.
    r.add("wood", Tube((v(-52, 10, 165), v(0, 15, 172), v(52, 10, 165)), (5.0, 6.2, 5.0)), 2)
    for x in (-30, 30):
        r.tube("iron", [v(x, 14, 168) + 7.4 * v(0, np.cos(a), np.sin(a)) for a in np.linspace(0, 2 * np.pi, 13)], 1.9, 5)
    for s in (1, -1):
        r.tube("iron", spline((v(s * 50, 10, 165), v(s * 54, 20, 163), v(s * 54, 26, 170), v(s * 52, 21, 176)), 12), np.linspace(2.6, 1.0, 12), 6)
    if carries:
        box = coffin(r, v(4, 52, 142), 212, 74, 38, (-17, 5, 4))
        hand = v(18, -44, 120)
        for x, z in ((-1.0, 0.62), (1.0, 0.62)):
            top = box.at(x * 0.8, -1.1, z)
            chain(r, (top, v(x * 24, 2, 178), v(x * 20, -20, 163), v(x * 6 + 8, -40, 138), hand), 6.2)
        chain(r, (box.at(1.0, 0, -0.25), v(37, 12, 112), v(24, -14, 112), v(0, -21, 109), v(-24, -13, 110), v(-37, 14, 106), box.at(-1.0, 0, -0.25)), 6.0)
        chain(r, (hand + v(2, 0, -6), hand + v(3, 0, -26), hand + v(1, 2, -44)), 5.6)
    else:
        for s, end in ((1, 60), (-1, 38)):
            chain(r, (v(s * 53, 24, 164), v(s * 55, 28, 140), v(s * 52, 26, 164 - end)), 5.8)
    return r


def nailer():
    """The far shooter: a tall, thin corpse wrapped in rusted chain, long coffin nails through its arms and shoulders."""
    r = Rough((-110, -90, -2), (110, 70, 262), 1.0, 11)
    line = (v(0, 4, 116), v(1, 6, 134), v(1, 3, 156), v(-1, -4, 178), v(-2, -10, 192))
    r.add("hide", Ball((0, 4, 114), (13, 9, 9)), 4)
    whole = ribs(r, "hide", line, 0.36, 0.94, 8, 17, 24, 1.7, 145)
    r.shine(whole[36] + v(0, -4, -3), 5.5, 1.0)
    leg(r, "hide", v(9, 4, 112), v(12, -7, 60), v(12, 2, 7), 5.4, (0.2, -1, 0), 18)
    leg(r, "hide", v(-9, 4, 112), v(-14, 0, 61), v(-15, 17, 7), 5.4, (-0.3, -1, 0), 18)
    for s in (1, -1):
        r.add("hide", Tube((v(-1, -4, 184), v(s * 14, -1, 189), v(s * 24, -5, 184)), (5, 4.4, 5)), 4)
    # THE THROWING ARM is bent back over its head, a nail in the fist; the other one points at where it will land.
    arm(r, "hide", v(-25, -5, 184), v(-55, 6, 206), v(-38, 16, 240), 5.2, (0.55, 0.05, 0.9), 14, "claw", 4, 0.12, 0.9)
    nail(r, v(-4, -38, 256), v(-54, 50, 250), 3.2)
    arm(r, "hide", v(25, -5, 184), v(43, -30, 160), v(38, -66, 148), 5.0, (-0.08, -1, -0.12), 20, "claw", 6, 0.42, 0.5)
    # THE FACE IS GONE: an empty dark hollow, held open by a ring of nails.
    head = v(-4, -22, 206)
    r.add("hide", Tube((v(-2, -9, 190), v(-3, -15, 198), head), (4.6, 4.2, 6)), 3)
    r.add("hide", Ball(head + v(0, 1, 3), (9.4, 11.5, 13), (16, -9, 4)), 3)
    r.cut("hide", Ball(head + v(1, -10, 0), (6.4, 9.0, 9.4), (16, -9, 4)), 1.5)
    for a in np.linspace(0.5, 0.5 + 2 * np.pi, 8)[:-1]:
        root = head + v(1, -8, 0) + v(6.0 * np.cos(a), 0, 8.6 * np.sin(a))
        nail(r, root + v(-np.cos(a) * 3.5, -2, -np.sin(a) * 4), root + v(np.cos(a) * 9, -5, np.sin(a) * 11), 0.9)
    # NAILS THROUGH shoulders and arms: they make its outline.
    for place, way, long in ((v(23, -2, 188), v(0.5, 0.35, 1), 48), (v(14, 3, 186), v(0.1, 0.55, 1), 40), (v(-15, 3, 187), v(-0.2, 0.6, 0.9), 44), (v(-27, 0, 188), v(-0.4, 0.8, 0.45), 40),
                             (v(34, -17, 171), v(1, 0.2, 0.55), 38), (v(41, -34, 158), v(1, 0.35, 0.1), 34), (v(41, -50, 153), v(0.75, 0.1, 0.8), 32), (v(-42, 1, 197), v(-0.5, 0.4, -0.75), 36), (v(-50, 9, 217), v(-1, 0.1, 0.35), 34),
                             (v(1, 7, 160), v(0.25, 1, 0.35), 34), (v(2, 9, 142), v(-0.3, 1, 0.1), 30), (v(11, -3, 82), v(0.9, -0.2, 0.2), 28)):
        way = unit(way)
        nail(r, place - way * long * 0.38, place + way * long * 0.62, 1.7)
    # THE CHAIN, round and round, never at even distances, and an end that drags on the floor.
    t = np.linspace(0, 1, 40)
    turns = 2 * np.pi * (4.3 * t + 0.10 * np.sin(9 * t))
    middle = np.stack([np.interp(t, (0, 1), (whole[2][n], whole[52][n])) for n in range(3)], 1)
    around = middle + np.stack((np.interp(t, (0, 0.4, 0.8, 1), (14, 18, 21, 17)) * np.cos(turns), np.interp(t, (0, 0.5, 1), (11, 15, 14)) * np.sin(turns) - 5, 3.5 * np.sin(turns * 0.5)), 1)
    chain(r, around[::2], 5.2)
    chain(r, (around[0], v(16, -8, 96), v(21, 2, 66), v(24, 12, 30), v(27, 26, 3), v(38, 46, 3), v(30, 62, 3)), 5.2)
    chain(r, (v(24, -9, 180), v(40, -20, 158), v(36, -36, 166), v(46, -48, 146), v(34, -60, 154)), 4.4)
    cloth(r, (v(-13, -5, 117), v(0, -9, 115), v(13, -5, 117)), (v(-17, -9, 52), v(0, -18, 44), v(15, -7, 58)), 3, 2.0, 0.6, (0, -1, 0))
    cloth(r, (v(-13, 11, 117), v(0, 14, 115), v(13, 11, 117)), (v(-18, 24, 50), v(0, 32, 40), v(18, 22, 54)), 3, 2.2, 0.6, (0, 1, 0))
    return r


def walking_grave():
    """The large one: a hill of black earth twice as tall as the player, gravestones on its back, coffins in its sides, carried by many dead arms."""
    r = Rough((-215, -215, -2), (215, 225, 372), 2.4, 13)
    rng = r.rng
    # A HILL AND NOT A BALL: broad below, a long slope in front, a high shoulder behind, and one side has slipped away.
    for place, size, turn in ((v(0, 15, 120), (138, 150, 46), (3, 0, 0)), (v(-6, 40, 160), (118, 122, 66), (0, 0, 0)), (v(-24, 72, 220), (84, 78, 84), (0, -6, 0)), (v(20, -40, 150), (104, 92, 58), (20, 0, 0)), (v(74, 34, 160), (62, 90, 56), (0, 14, 0)), (v(-86, -20, 140), (54, 78, 44), (0, -10, 0))):
        r.add("earth", Ball(place, size, turn), 22)
    r.cut("earth", Ball((104, -50, 236), (70, 80, 46), (0, 26, 0)), 14)
    # THE OPEN GRAVE lies on the front slope, long and four-cornered; a cold light comes up out of it.
    hole = (44, 0, 6)
    r.cut("earth", Block((4, -62, 206), (27, 58, 50), hole, 3), 3)
    m = _rotation(hole)
    r.lamps.append((v(4, -62, 206) + m @ v(0, 0, -28), 7.0, (0.36, 0.60, 1.0)))
    r.add("wood", Coffin(v(4, -62, 206) + m @ v(3, -6, -44), 104, 40, 16, (134, 0, 6)), 1)
    for _ in range(90):
        a, far = rng.uniform(0, 2 * np.pi), rng.uniform(0.35, 1.0)
        spot = v(142 * far * np.cos(a), 20 + 150 * far * np.sin(a), 330)
        gap = r.fields["earth"].at(np.stack([np.full(120, spot[0]), np.full(120, spot[1]), np.linspace(330, 60, 120)], 1))
        if gap.min() < 0:
            spot[2] = np.linspace(330, 60, 120)[int(np.argmax(gap < 0))]
            r.add("earth", Rock(spot, rng.uniform(5, 15, 3) * rng.uniform(0.5, 1.1), int(rng.integers(9999))), 2)
    # GRAVESTONES, each leaning its own way, and a cross with one arm broken off.
    for place, half, turn in ((v(-44, 66, 322), (30, 7, 46), (-12, -20, 12)), (v(18, 104, 292), (31, 8, 44), (-26, 14, -14)), (v(-98, 60, 238), (24, 7, 40), (-8, -36, 20)), (v(84, 40, 226), (25, 7, 38), (4, 32, -8)), (v(-62, -44, 214), (22, 6, 32), (16, -24, 14)), (v(62, -88, 184), (19, 6, 27), (28, 30, -10))):
        r.add("stone", Slab(place, half, turn), 2)
    turn, foot = (-4, 12, -10), v(40, 62, 272)
    m = _rotation(turn)
    r.add("stone", Block(foot + m @ v(0, 0, 14), (9, 8, 56), turn, 2.0), 2)
    r.add("stone", Block(foot + m @ v(-12, 0, 40), (26, 7, 9), turn, 2.0), 2)
    # ROOTS hang out of its underside all round.
    for a in np.linspace(0, 2 * np.pi, 44)[:-1] + rng.uniform(-0.06, 0.06, 43):
        out, long = v(np.cos(a), np.sin(a), 0), rng.uniform(22, 62)
        root = v(0, 15, 0) + out * (v(130, 142, 0) * np.abs(out)).sum() * 0.86 + v(0, 0, 104)
        r.tube("rope" if rng.random() < 0.3 else "wood", spline((root, root + out * 6 - v(0, 0, long * 0.5) + rng.normal(size=3) * 5, root + out * 2 - v(0, 0, long) + rng.normal(size=3) * 7), 8), np.linspace(2.4, 0.3, 8), 5)
    # COFFINS stick out of the sides; one has lost its lid's end, and an arm hangs out.
    coffin(r, v(134, -34, 160), 172, 58, 38, (102, 0, 66))
    coffin(r, v(-124, 22, 190), 172, 58, 38, (62, 14, -74))
    coffin(r, v(40, 150, 196), 165, 56, 36, (122, 0, 160))
    arm(r, "hide", v(-104, -84, 222), v(-132, -108, 214), v(-134, -128, 184), 6.0, (0.1, -0.3, -1), 17, None, 0, 0.3, 0.3)
    # THE ARMS THAT CARRY IT: no two alike, bent like a spider's legs, and hands that lie flat.
    for k, a in enumerate(np.radians((-118, -97, -74, -52, -30, -6, 20, 44, 70, 96, 122, 150, 176, 200, 222))):
        out = v(np.cos(a), np.sin(a), 0)
        reach = (v(134, 146, 0) * np.abs(out)).sum() / max(np.abs(out).sum(), 1)
        far, thick = reach + rng.uniform(8, 58), (6.5, 10.5, 8.0, 12.0)[k % 4]
        root = v(0, 15, 0) + out * reach * 0.72 + v(0, 0, 112)
        hand = v(0, 15, 0) + out * far + v(rng.uniform(-14, 14), rng.uniform(-14, 14), thick * 1.1)
        elbow = v(0, 15, 0) + out * (far * 0.93) + v(rng.uniform(-10, 10), rng.uniform(-10, 10), rng.uniform(84, 132))
        arm(r, "hide", root, elbow, hand, thick, out + v(0, -0.35, -0.1), thick * 2.4, "claw", 7, 0.5, 0.35, thick * 1.1)
    for k in range(5):  # hands that reach out of the earth on the front
        x = (-70, -34, 44, 76, 6)[k]
        a = v(x, -112 + abs(x) * 0.3, 138 - 4 * k)
        b = a + v(rng.uniform(-10, 10), -26, 8)
        arm(r, "hide", a, b, b + v(rng.uniform(-12, 12), -16, rng.uniform(-26, 10)), 6.2, v(rng.uniform(-0.3, 0.3), -1, -0.3), 16, None, 0, 0.45, 0.5)
    return r


# the Void --------------------------------------------------------------------------------------------------------------------------


def fang(r, root, tip, thick, bend=(0, 0, 0)):
    root, tip = np.asarray(root, float), np.asarray(tip, float)
    way = tip - root
    r.tube("tooth", spline((root - way * 0.15, root + way * 0.45 + np.asarray(bend, float), tip), 8), thick * np.array((1.0, 1.05, 1.0, 0.88, 0.70, 0.48, 0.24, 0.03)), 8)


def eye(r, at, size, looks, lid=1.0, slit=0.0):
    """A violet eye with an upright slit, in a rim of black flesh. `lid`: how much of the ball is free, 0 is shut."""
    at, looks = np.asarray(at, float), unit(looks)
    side = unit(np.cross(looks, (0, 0, 1.0)))
    up = np.cross(side, looks)
    turn, down = np.linspace(0, 2 * np.pi, 97)[:-1], np.linspace(0.004, 1.35, 70)
    a, d = np.meshgrid(turn, down)
    x, y = np.sin(d) * np.cos(a), np.sin(d) * np.sin(a)
    corners = at + size * (x[..., None] * side + y[..., None] * up + np.cos(d)[..., None] * looks)
    p = np.stack((x, y, np.cos(d)), -1).reshape(-1, 3)
    share = (d / (np.pi / 2)).ravel()
    iris = 0.52
    rays = 0.5 + 0.5 * noise(np.stack((np.cos(a) * 9, np.sin(a) * 9, share.reshape(a.shape) * 2.2), -1).reshape(-1, 3), 0.45, r.seed)
    veins = np.clip((ridges(p * (1, 1, 1), 0.30, r.seed + 3) - 0.80) * 6, 0, 1) * np.clip((share - iris) * 4, 0, 1)
    wide = 0.075 + slit
    long = np.sqrt((x.ravel() / wide) ** 2 + (y.ravel() / 0.47) ** 2)
    n = len(turn)
    faces = [(j * n + k, j * n + (k + 1) % n, (j + 1) * n + (k + 1) % n, (j + 1) * n + k) for j in range(len(down) - 1) for k in range(n)]
    # THE EYE'S MATERIAL measures the iris at IRIS / 90 of the way down.
    scale = shared.shapes.IRIS / 90 / iris
    r.pieces.append(("eye", corners.reshape(-1, 3), faces, {"along": share * scale, "slit": long, "fibre": rays, "vein": veins}))
    if lid:
        t = np.linspace(0, 2 * np.pi, 25)
        for k, (far, thick) in enumerate(((0.98, 0.20), (1.20, 0.26))):
            opens = 0.30 + 0.70 * lid
            ring = at + size * ((np.sin(far) * np.cos(t))[:, None] * side + (np.sin(far) * np.sin(t) * (opens if k == 0 else 0.5 + 0.5 * opens))[:, None] * up + np.cos(far) * looks)
            r.add("black", Tube(ring, size * thick * (1 + 0.15 * np.sin(3 * t + k))), size * 0.18)


def surface(r, start, towards):
    """Where a line meets the black skin, and the direction away from it there."""
    return r.fields["black"].hit(start, towards, 600)


def feeler(r, at, out, long, thick, droop=0.6):
    """A tentacle that hangs from the skin."""
    way = unit(out)
    t = np.linspace(0, 1, 12)[:, None]
    wave = np.cross(way, (0.3, 0.2, 1.0)) * r.rng.choice((-1, 1))
    path = at + long * (t * way * (1 - 0.35 * t) + 0.16 * np.sin(t * 5 + r.rng.uniform(0, 6)) * wave * t) - v(0, 0, 1) * long * droop * t**2
    path[:, 2] = np.maximum(path[:, 2], 1.5)
    r.add("black", Tube(path, thick * np.linspace(1.2, 0.18, 12)), thick)


def gorge():
    """The heavy fighter: as wide as a cart, no head, four thick arms, and one seam from the neck to the belly that is all teeth when it opens."""
    r = Rough((-150, -135, -2), (150, 130, 225), 1.7, 17)
    rng = r.rng
    for at, size, turn in ((v(0, 6, 128), (74, 62, 54), (14, 0, 0)), (v(0, -12, 150), (66, 48, 40), (20, 0, 0)), (v(0, 34, 112), (56, 50, 42), (0, 0, 0)), (v(48, -14, 154), (36, 34, 32), (0, 0, 0)), (v(-50, -10, 158), (40, 36, 35), (0, 0, 0))):
        r.add("black", Ball(at, size, turn), 16)
    # THE ARMS: it walks on its knuckles; the front ones are the heavier, and its left one stands ahead.
    arm(r, "black", v(66, -18, 152), v(106, -30, 92), v(92, -74, 34), 21, (-0.05, -0.35, -1), 24, None, 0, 0.2, 1.6, 21)
    arm(r, "black", v(-68, -14, 156), v(-112, -16, 98), v(-98, -44, 34), 23, (0.05, -0.3, -1), 25, None, 0, 0.2, 1.6, 23)
    arm(r, "black", v(50, 46, 116), v(86, 66, 76), v(76, 54, 26), 16, (-0.05, -0.3, -1), 19, None, 0, 0.2, 1.6, 16)
    arm(r, "black", v(-50, 48, 116), v(-84, 76, 74), v(-74, 78, 26), 16, (0.05, -0.3, -1), 19, None, 0, 0.2, 1.6, 16)
    # THE SEAM, found on the skin itself from the nape over the front to the belly.
    middle, angles = v(0, 4, 134), np.radians(np.linspace(68, 205, 34))  # 90 is straight up, 180 straight ahead
    spots = [surface(r, middle + 190 * v(0, np.cos(a), np.sin(a)), -v(0, np.cos(a), np.sin(a))) for a in angles]
    line = np.array([p for p, _ in spots]) + v(1, 0, 0) * (5 * np.sin(np.linspace(0, 7, 34)))[:, None]
    away = np.array([u for _, u in spots]) * (0, 1, 1)
    away /= np.linalg.norm(away, axis=1, keepdims=True)
    share = np.linspace(0, 1, 34)
    gape = 3 + 15 * np.sin(np.pi * np.clip((share - 0.10) / 0.86, 0, 1)) ** 0.8
    for s in (1, -1):  # swollen lips on both sides
        r.add("black", Tube(line + s * (gape + 5)[:, None] * v(1, 0, 0) + away * 1.0, 8.5 + 2 * np.sin(share * 21 + s)), 7)
    for deep in (0, 10, 22, 34):
        r.cut("black", Tube(line - away * deep, gape * (1.0 - 0.006 * deep)), 3)
    r.tube("violet", (line - away * 36)[3:-3], gape[3:-3] * 0.45, 8)
    for k in (8, 16, 24):
        r.lamps.append((line[k] - away[k] * 20, 2.0, (0.42, 0.13, 1.0)))
    for deep, many, long in ((0.5, 33, 1.0), (10, 27, 0.8), (20, 21, 0.6)):
        for s in (1, -1):
            for k in range(many):
                t = 0.05 + 0.90 * (k + rng.uniform(0.2, 0.8) + 0.25 * (s > 0)) / many
                p, u, g = (np.array([np.interp(t, share, x[:, n]) for n in range(3)]) for x in (line, away, np.repeat(gape[:, None], 3, 1)))
                far = long * (7 + 1.05 * g[0]) * rng.uniform(0.7, 1.25)
                root = p + s * v(g[0] + 1.5, 0, 0) - u * deep
                fang(r, root, root - s * v(far, 0, 0) + u * far * rng.uniform(0.05, 0.45), 2.7 * long * rng.uniform(0.8, 1.2))
    # EYES where a head would be, on both sides of the seam: no two of one size.
    for x, up, size in ((34, 60, 8.5), (-38, 62, 10.5), (52, 48, 5.5), (-58, 44, 6.5), (24, 84, 5.0), (-22, 88, 4.5), (62, 66, 4.5), (-66, 72, 5.0), (-46, 28, 4.5), (44, 26, 5.0)):
        a = np.radians(180 - up)
        way = unit(v(0, np.cos(a), np.sin(a)) * 60 + v(x, 0, 0))
        p, u = surface(r, middle + 190 * way, -way)
        eye(r, p - u * size * 0.35, size, u + v(0, -0.5, 0.2), rng.uniform(0.5, 1.0))
    for _ in range(16):
        a, x = np.radians(rng.uniform(5, 78)), rng.uniform(-60, 60)
        way = unit(v(0, np.cos(a), np.sin(a)) * 60 + v(x, 0, 0))
        p, u = surface(r, middle + 190 * way, -way)
        feeler(r, p, u, rng.uniform(22, 48), rng.uniform(2.6, 4.6))
    return r


def splinterer():
    """The far shooter: a thin, tall spine without a head, small arms along it like ribs; two long arms hold a tear open, and an eye looks through."""
    r = Rough((-85, -110, 0), (85, 60, 268), 1.0, 19)
    rng = r.rng
    line = spline((v(4, 26, 16), v(-3, 14, 48), v(-1, 10, 92), v(2, 16, 140), v(0, 14, 186), v(0, 2, 226), v(1, -8, 240)), 70)
    ahead = np.gradient(line, axis=0)
    ahead /= np.linalg.norm(ahead, axis=1, keepdims=True)
    r.add("black", Tube(line, np.interp(np.linspace(0, 1, 70), (0, 0.15, 0.5, 0.8, 0.95, 1), (1.0, 3.6, 5.4, 7.2, 6.4, 3.0))), 3)
    for k in range(5, 68, 3):
        back = unit(np.cross(ahead[k], (1.0, 0, 0)))
        back = back if back[1] > 0 else -back
        big = np.interp(k, (5, 40, 60, 68), (0.5, 1.0, 1.25, 0.8))
        r.add("black", Ball(line[k] + back * 2, (7.5 * big, 5.5 * big, 2.7 * big)), 2)
        r.tube("tooth", spline((line[k] + back * 4 * big, line[k] + back * 11 * big + ahead[k] * 2, line[k] + back * 19 * big - ahead[k] * 3), 7), big * np.array((2.0, 1.9, 1.6, 1.2, 0.8, 0.4, 0.05)), 7)
    # SMALL ARMS LIKE RIBS, eight pairs; each hand does something else.
    for k in range(8):
        i = 18 + 5 * k
        size = np.interp(k, (0, 4, 7), (0.62, 1.0, 1.12))
        for s in (1, -1):
            root = line[i] + v(s * 5, -2, 0)
            elbow = root + size * v(s * rng.uniform(17, 25), rng.uniform(-4, 6), rng.uniform(-13, 1))
            hand = elbow + size * v(-s * rng.uniform(4, 17), -rng.uniform(16, 24), rng.uniform(-8, 12))
            arm(r, "black", root, elbow, hand, 2.7 * size, v(-s * rng.uniform(0, 0.9), -1, rng.uniform(-0.8, 0.5)), 9 * size, "tooth", 3.5 * size, 0.6, rng.uniform(0.1, 0.8), 2.7 * size, 3)
    # THE TEAR: a ragged almond in the air; long hands have hooked into its two edges and pull.
    middle, tilt = v(0, -66, 186), unit(v(0, -1, 0.50))
    up = unit(np.cross((1.0, 0, 0), tilt))
    up = up if up[2] > 0 else -up
    t = np.linspace(0, 2 * np.pi, 73)[:-1]
    edge = np.stack((25 * np.sign(np.cos(t)) * np.abs(np.cos(t)) ** 1.0, 47 * np.sin(t)), 1) * (1 + 0.10 * np.sin(5 * t + 1) + 0.09 * rng.normal(size=72))[:, None]
    edge[:, 0] *= np.sqrt(np.maximum(1 - (np.abs(edge[:, 1]) / 58) ** 2, 0.02))
    rings = np.linspace(0.02, 1, 9)
    corners = np.concatenate([middle + g * (edge[:, :1] * v(1, 0, 0) + edge[:, 1:] * up) - tilt * 7 * (1 - g**2) for g in rings])
    faces = [(j * 72 + k, j * 72 + (k + 1) % 72, (j + 1) * 72 + (k + 1) % 72, (j + 1) * 72 + k) for j in range(8) for k in range(72)]
    r.pieces.append(("tear", corners, faces, {"along": np.repeat(rings, 72)}))
    for k in range(0, 72, 2):  # the broken edge: black splinters that stand off
        root = middle + edge[k, 0] * 0.97 * v(1, 0, 0) + edge[k, 1] * 0.97 * up
        out = unit(edge[k, 0] * v(1.5, 0, 0) + edge[k, 1] * 0.6 * up)
        far = rng.uniform(5, 19)
        r.tube("shard", (root - out * 3, root + out * far * 0.4 + tilt * rng.uniform(-3, 5), root + out * far + tilt * rng.uniform(-6, 9)), (1.2, 2.6, 0.05), 4)
    eye(r, middle - tilt * 5, 15, tilt + v(0.05, 0, 0.1), 0, 0.03)
    r.lamps.append((middle + tilt * 14, 1.6, (0.42, 0.13, 1.0)))
    top = line[62]
    for s in (1, -1):
        hand = middle + v(s * 33, 0, 0) + up * (6 if s > 0 else -4) - tilt * 7
        arm(r, "black", top + v(s * 7, 0, -4), v(s * 58, 6, 214 if s > 0 else 204), hand, 5.2, v(-s, -0.25, 0.1), 19, "tooth", 6, 0.7, 0.25, 4.6)
    r.tube("tooth", spline((line[-1], line[-1] + v(0, -4, 9), line[-1] + v(1, 2, 22)), 7), (2.6, 2.5, 2.1, 1.6, 1.0, 0.5, 0.05), 7)
    for _ in range(6):
        feeler(r, line[int(rng.integers(2, 14))], v(rng.uniform(-1, 1), rng.uniform(-0.5, 1), -0.7), rng.uniform(16, 30), 1.5, 0.3)
    return r


def watcher():
    """The floor's boss: one wet violet eye, taller than the player, rings of bone teeth where the lids should be, on six thick black arms."""
    r = Rough((-245, -245, -2), (245, 245, 312), 2.6, 23)
    rng = r.rng
    at, size, looks = v(0, -8, 192), 92.0, unit(v(0.06, -1, 0.62))
    side = unit(np.cross(looks, (0, 0, 1.0)))
    up = np.cross(side, looks)
    r.add("black", Ball(at - looks * 12, 100), 8)
    r.add("black", Ball(at - looks * 60 - v(0, 0, 22), (78, 74, 66)), 24)
    r.cut("black", Ball(at + looks * 84, 88), 8)
    eye(r, at, size, looks, 0, 0.045)
    r.lamps.append((at + looks * 128, 10.0, (0.42, 0.13, 1.0)))
    # NO LIDS: three rings of teeth stand round the ball, the outer ones long and bent over it.
    for ring, (down, many, long, lean) in enumerate(((54, 34, 25, 0.60), (64, 30, 38, 0.36), (75, 25, 47, 0.12))):
        a0 = rng.uniform(0, 1)
        r.add("black", Tube([at + (size + 5) * (np.sin(np.radians(down)) * (np.cos(a) * side + np.sin(a) * up) + np.cos(np.radians(down)) * looks) for a in np.linspace(0, 2 * np.pi, 41)], 7.5 - ring), 7)
        for k in range(many):
            a = 2 * np.pi * (k + a0 + rng.uniform(-0.25, 0.25)) / many
            d = np.radians(down + rng.uniform(-2, 2))
            radial = np.cos(a) * side + np.sin(a) * up
            out = np.sin(d) * radial + np.cos(d) * looks
            root = at + out * (size + 4)
            far = long * rng.uniform(0.6, 1.25)
            fang(r, root, root + unit(out * 1.0 + looks * 0.65 - radial * lean * 1.3) * far, 5.4 * rng.uniform(0.75, 1.2) * (0.8 + 0.12 * ring), out * far * 0.12)
    # SIX ARMS, each as thick as a man, elbows high; no two stand alike.
    for k, a in enumerate(np.radians((-128, -52, -2, 48, 128, 182))):
        out = v(np.cos(a), np.sin(a), 0)
        far, thick = rng.uniform(168, 200), (22, 24, 19, 21, 20, 18)[k]
        root = at + v(0, 26, -52) + out * 58
        elbow = v(0, 10, 0) + out * far * 0.80 + v(0, 0, rng.uniform(148, 186))
        hand = v(0, 10, 0) + out * far + v(rng.uniform(-14, 14), rng.uniform(-14, 14), thick * 0.9)
        arm(r, "black", root, elbow, hand, thick, out + v(0, -0.45, -0.1), thick * 2.0, "tooth", 15, 0.55, 0.45, thick * 0.95)
    for a, h, s in ((60, 40, 9), (96, 62, 12), (130, 30, 8), (84, 14, 7), (30, 20, 7), (150, 58, 6)):  # smaller ones look out behind
        a, h = np.radians(a), np.radians(h)
        way = v(np.cos(a) * np.cos(h), np.sin(a) * np.cos(h), np.sin(h))
        p, u = surface(r, at + v(0, 30, -10) + way * 200, -way)
        eye(r, p - u * s * 0.3, s, u, rng.uniform(0.5, 1))
    for _ in range(26):
        a, h = rng.uniform(0.2, 2.9), rng.uniform(-0.9, 1.2)
        way = v(np.cos(a) * np.cos(h), np.sin(a) * np.cos(h), np.sin(h))
        p, u = surface(r, at + v(0, 30, -10) + way * 200, -way)
        feeler(r, p, u, rng.uniform(35, 90), rng.uniform(3.5, 7))
    return r


def angler():
    """The one that drags: tall, thin and bent, one closed eye for a face; one arm is far too long, and black threads hang from its fingers."""
    r = Rough((-120, -190, -2), (110, 80, 235), 1.15, 29)
    rng = r.rng
    line = (v(0, 22, 104), v(1, 30, 126), v(2, 26, 152), v(1, 8, 174), v(-2, -16, 184))
    whole = ribs(r, "black", line, 0.30, 0.86, 8, 14, 21, 1.7, 145)
    r.add("black", Tube(spline(line, 12), np.interp(np.arange(12), (0, 3, 8, 11), (7, 6, 9, 6))), 5)
    r.add("black", Ball(whole[36] + v(0, -6, -6), (11, 9, 14), (40, 0, 0)), 5)
    r.add("black", Ball((0, 22, 104), (12, 9, 9)), 5)
    for k in range(4, 58, 5):
        p = whole[k]
        r.tube("tooth", (p + v(0, 3, 2), p + v(0, 9, 7), p + v(0, 13, 17)), (1.8, 1.3, 0.05), 6)
    leg(r, "black", v(9, 22, 102), v(14, -6, 60), v(12, 18, 12), 6.0, (0.2, -1, 0), 26)
    leg(r, "black", v(-9, 22, 102), v(-17, 12, 58), v(-15, 42, 12), 6.0, (-0.2, -1, 0), 26)
    # THE HEAD is nothing but an eye behind one heavy lid; it opens for the pull. A line of violet shows where.
    looks = unit(v(-0.10, -1, 0.30))
    head = v(-5, -40, 184)
    r.add("black", Tube((v(-2, -14, 184), v(-3, -26, 186), head - looks * 6), (7, 6.5, 11)), 6)
    r.add("black", Ball(head, (20, 19, 19)), 4)
    side = unit(np.cross(looks, (0, 0, 1.0)))
    up = np.cross(side, looks)
    a = np.linspace(-1.15, 1.15, 24)
    seam = np.array([head + 19.0 * (np.sin(x) * side * 1.04 + np.cos(x) * (looks * np.cos(0.24 * np.cos(x * 1.3)) - up * np.sin(0.24 * np.cos(x * 1.3)))) for x in a])
    r.cut("black", Tube(seam, 2.6 * np.cos(a * 1.25) + 0.3), 1.5)
    r.tube("violet", seam * 0.93 + head * 0.07, 1.7 * np.cos(a * 1.25) + 0.15, 8)
    r.lamps.append((head + looks * 27, 0.5, (0.42, 0.13, 1.0)))
    for s, far in ((1, 3.4), (-1, 3.2)):
        r.add("black", Tube(seam + s * far * up + looks * 0.6, 2.4 * np.cos(a * 1.1) + 0.5), 2.5)
    for k in range(1, 23, 2):  # lashes of bone
        fang(r, seam[k] + up * 4.0 + looks, seam[k] + up * (4 - rng.uniform(0, 5)) + looks * rng.uniform(6, 11) + side * rng.uniform(-2, 2), 0.9)
    # ONE ARM FAR TOO LONG, two elbows; the other is withered and lies folded at the breast.
    r.add("black", Tube((v(0, 2, 176), v(-14, 4, 178), v(-24, -2, 172)), (6, 6, 7)), 4)
    r.add("black", Tube((v(0, 2, 176), v(12, 4, 176), v(20, -1, 170)), (5, 4.5, 4.5)), 4)
    r.add("black", Tube((v(-24, -2, 172), v(-44, 6, 146), v(-62, 14, 124)), (6.4, 6.0, 4.4)), 4)
    arm(r, "black", v(-62, 14, 124), v(-84, -46, 150), v(-66, -118, 122), 5.4, (0.22, -1, -0.15), 34, "tooth", 7, 0.85, 0.25, 6.0)
    arm(r, "black", v(20, -1, 170), v(33, 4, 144), v(14, -18, 142), 3.4, (-0.5, -0.8, 0.5), 11, "tooth", 4, 0.4, 0.7)
    # THE THREADS run from the long fingers down and over the floor, each ending in a small hook.
    for k in range(11):
        root = v(-66, -118, 122) + v(-19 + 4.2 * k, -26 - 12 * np.sin(k / 10 * np.pi), -5 + rng.uniform(-3, 2))
        far = v(rng.uniform(-22, 30), rng.uniform(-22, 20), 0)
        low = v(root[0], root[1], 0) + far * 0.5 + v(0, 0, 1.0)
        r.tube("thread", spline((root, root * (1, 1, 0.62) + far * 0.12, root * (1, 1, 0.22) + far * 0.22, low, low + far * 0.9 + v(rng.uniform(-9, 9), rng.uniform(-9, 9), 0)), 26), np.linspace(0.85, 0.45, 26), 5)
    cloth(r, (v(-12, 12, 106), v(0, 9, 104), v(12, 12, 106)), (v(-15, 4, 52), v(0, -2, 44), v(13, 6, 58)), 4, 1.6, 0.7, (0, -1, 0), "film")
    for _ in range(9):
        feeler(r, whole[int(rng.integers(8, 50))] + v(rng.uniform(-7, 7), 3, 0), v(rng.uniform(-1, 1), 1, -0.2), rng.uniform(22, 48), 2.0, 0.7)
    return r


DEATH = {"unburied": unburied, "pallbearer": pallbearer, "nailer": nailer, "walking_grave": walking_grave}
EXTRA = {"mound": mound, "pallbearer_without": lambda: pallbearer(False)}
VOID = {"gorge": gorge, "splinterer": splinterer, "watcher": watcher, "angler": angler}


# what they are made of --------------------------------------------------------------------------------------------------------------


def ground(stuff, corners, away, seed):
    """How far each place of the surface stands out, by what it is made of."""
    if stuff in ("hide", "bone"):
        return 1.3 * (ridges(corners * (1, 1, 0.45), 6, seed) - 0.62) + 0.5 * noise(corners, 2.4, seed + 1)
    if stuff in ("cloth", "sack"):
        return 1.5 * (ridges(corners * (1, 1, 0.35), 7, seed) - 0.6)
    if stuff == "earth":
        return 9 * noise(corners, 34, seed) + 4.5 * noise(corners, 12, seed + 1) + 2.2 * (ridges(corners, 7, seed + 2) - 0.5)
    if stuff == "stone":
        face, gap = shards(corners, 16, seed)
        return 0.9 * face - 1.2 * np.exp(-gap / 0.6) * (noise(corners, 30, seed) > 0.2) + 0.5 * noise(corners, 3, seed)
    if stuff == "wood":
        return 0.35 * noise(corners, 3.5, seed) + 0.5 * (ridges(corners, 14, seed + 1) - 0.6)
    if stuff == "black":
        return 2.6 * (ridges(corners * (1, 1, 0.6), 13, seed) - 0.6) + 0.9 * (ridges(corners, 4, seed + 1) - 0.6)
    return 0.2 * noise(corners, 2, seed)


def dull(name, low, high, dust, size=7.0, rough=0.85, streak=(1, 1, 1), dusty=0.7, metal=0.0):
    """A dry surface: two tones in blots, pale dust on what looks up, black in what is deep."""
    n = kit.Nodes(name)
    fine, wide = n.noise(size * 0.34, 6, 0.62, streak), n.noise(size, 5, 0.6, streak)
    colour = n.mix(low, high, n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.55), n.math("MULTIPLY", fine, 0.45)), 0.38, 0.62))
    colour = n.mix(colour, dust, n.math("MULTIPLY", n.math("MULTIPLY", n.layer("up"), n.fit(fine, 0.30, 0.74)), dusty))
    n.set(Base_Color=n.mix((0.005, 0.004, 0.003), colour, n.fit(n.layer("open"), 0.12, 0.85)), Roughness=rough, Metallic=metal, Specular_IOR_Level=0.3, Normal=n.bump(fine, 0.12 * size / 5))
    return n.material


def tear_skin():
    """What one sees through a tear: black, with violet running in from its edge."""
    n = kit.Nodes("tear")
    clouds = n.noise(16, 6, 0.6, (1, 1, 1), 1.2)
    glow = n.math("MULTIPLY", n.fit(n.layer("tip"), 0.35, 1.0), n.fit(clouds, 0.36, 0.66, 0.15, 1.0))
    n.set(Base_Color=(0.002, 0.001, 0.004), Roughness=0.4, Emission_Color=(0.26, 0.06, 0.85), Emission_Strength=n.math("MULTIPLY", glow, 1.5))
    return n.material


def light_of(name, colour, strength):
    n = kit.Nodes(name)
    facing = n.tree.nodes.new("ShaderNodeLayerWeight").outputs["Facing"]
    n.set(Base_Color=(0.005, 0.005, 0.01), Emission_Color=colour, Emission_Strength=n.fit(facing, 0.95, 0.10, 0.0, strength))
    return n.material


def materials():
    return {
        "hide": dull("hide", (0.040, 0.029, 0.021), (0.150, 0.116, 0.081), (0.250, 0.212, 0.158), 7, dusty=0.55),
        "bone": dull("bone", (0.14, 0.11, 0.07), (0.33, 0.28, 0.20), (0.42, 0.38, 0.29), 5),
        "cloth": dull("cloth", (0.010, 0.0095, 0.010), (0.038, 0.036, 0.037), (0.115, 0.108, 0.100), 6, 0.95, (1, 1, 0.35)),
        "sack": dull("sack", (0.125, 0.115, 0.098), (0.300, 0.283, 0.245), (0.38, 0.36, 0.32), 6, 0.95),
        "rope": dull("rope", (0.09, 0.07, 0.045), (0.21, 0.17, 0.115), (0.3, 0.26, 0.2), 2),
        "iron": dull("iron", (0.040, 0.030, 0.026), (0.125, 0.062, 0.036), (0.19, 0.15, 0.125), 4, 0.68, dusty=0.5, metal=0.25),
        "wood": dull("wood", (0.028, 0.020, 0.014), (0.095, 0.070, 0.050), (0.200, 0.178, 0.150), 5, 0.88, (1, 1, 0.12)),
        "stone": dull("stone", (0.095, 0.092, 0.086), (0.225, 0.217, 0.200), (0.33, 0.325, 0.28), 9),
        "earth": dull("earth", (0.012, 0.009, 0.007), (0.048, 0.037, 0.028), (0.105, 0.088, 0.070), 9, 0.97, dusty=0.55),
        "claw": dull("claw", (0.05, 0.036, 0.024), (0.20, 0.16, 0.11), (0.26, 0.22, 0.16), 2, 0.6),
        "light": light_of("light", (0.20, 0.44, 1.0), 2.2),
        "black": shared.black_skin(),
        "tooth": shared.bone(),
        "violet": light_of("violet", (0.24, 0.05, 0.85), 1.8),
        "eye": shared.eyeball(),
        "tear": tear_skin(),
        "shard": dull("shard", (0.010, 0.006, 0.018), (0.050, 0.030, 0.090), (0.12, 0.09, 0.19), 5, 0.25),
        "thread": dull("thread", (0.006, 0.006, 0.008), (0.022, 0.021, 0.026), (0.05, 0.05, 0.06), 3, 0.3),
        "film": dull("film", (0.006, 0.006, 0.007), (0.020, 0.019, 0.022), (0.04, 0.04, 0.05), 5, 0.35),
    }


def build(name, r: Rough):
    """The surfaces of one creature, worked out once: stuff, corners, faces, layers."""
    made = []
    for k, (stuff, f) in enumerate(r.fields.items()):
        corners, faces = kit.quads_of(f)
        away = f.slope(corners)
        size = f.step
        open_ = f.shade(corners, away, (3 * size, 6 * size, 9.0 if size < 1.5 else 12 * size))
        corners = corners + away * ground(stuff, corners, away, r.seed + 31 * k)[:, None]
        made.append((stuff, corners, faces, {"open": open_, "up": np.clip(away[:, 2], 0, 1), "rim": np.clip((open_ - 0.85) * 5, 0, 1), "wet": np.clip(away[:, 2], 0, 1)}))
    for stuff, corners, faces, layers in r.pieces:
        ones = np.ones(len(corners))
        made.append((stuff, corners, faces, {"open": ones, "up": 0.5 * ones, "tip": layers["along"], **layers}))
    low = min(m[1][:, 2].min() for m in made)
    every = np.concatenate([m[1] for m in made])
    print(f"SM1 creature {name}: height {every[:, 2].max():.0f}, wide {np.ptp(every[:, 0]):.0f}, long {np.ptp(every[:, 1]):.0f}, lowest {low:.1f}", flush=True)
    return made, r.lamps


def put(one, wears, place=(0, 0), turn=0.0, size=1.0):
    made, lamps = one
    m = _rotation((0, 0, turn))
    for k, (where, power, colour) in enumerate(lamps):
        light = bpy.data.lights.new(f"inner_{k}", "POINT")
        light.energy, light.color, light.shadow_soft_size = power * 2.2e4, colour, 4
        lamp = bpy.data.objects.new(f"inner_{k}", light)
        lamp.location = m @ where + (*place, 0)
        bpy.context.scene.collection.objects.link(lamp)
    for stuff, corners, faces, layers in made:
        thing = kit.new_mesh(stuff, corners, faces, stuff not in ("wood", "stone", "iron") or len(corners) < 200)
        for name, values in layers.items():
            kit.paint(thing, name, values)
        thing.data.materials.append(wears[stuff])
        thing.location, thing.rotation_euler, thing.scale = (*place, 0), (0, 0, np.radians(turn)), (size,) * 3


# the pictures -----------------------------------------------------------------------------------------------------------------------

#: Where each stands before the game's camera, and how it is turned.
PLACES = {"unburied": ((-330, -110), 24), "pallbearer": ((-150, 10), 26), "nailer": ((60, 40), 22), "walking_grave": ((420, 160), 24),
          "splinterer": ((-330, -30), 24), "gorge": ((-90, -20), 22), "angler": ((110, -20), 14), "watcher": ((440, 130), 22)}
MANNEQUIN, SERVANTS = "C:/sg2_shots/mannequin/SKM_Manny_Simple.fbx", "C:/sm1_shots/hand_servants_2"


def near(folder, name, made):
    every = np.concatenate([m[1] for m in made[0]])
    tall, wide = every[:, 2].max(), max(np.ptp(every[:, 0]), np.ptp(every[:, 1]))
    size = max(tall, 0.8 * wide)
    for view, way in (("front", (0.62, -1.75, 1.05)), ("back", (-0.95, 1.55, 1.20))):
        shared.stage(False)
        put(made, materials())
        kit.camera(np.array(way) * size * 0.74 + (0, 0, 0.1 * size), (0, 0, 0.42 * tall), 46)
        kit.picture(folder / f"{name}_{view}.png", (1000, 1000))


def game(folder, world, made):
    import death_models
    import death_servant_models as servants

    for floor in ("dark", "light"):
        shared.stage(floor == "light")
        wears = materials()
        for name, one in made.items():
            if name in PLACES:
                put(one, wears, *PLACES[name])
        kit.person(place=(-15, -190, 0))
        if world == "death":
            bone = death_models.worn(pathlib.Path(SERVANTS), "servant")
            servants.stand("Husk", MANNEQUIN, bone, (-190, -230), 20)
            servants.stand("BoneReaper", MANNEQUIN, bone, (180, -190), 20)
        kit.game_camera(800, (40, 0, 60))
        kit.picture(folder / f"{world}_game_{floor}.png", (2560, 1440))


def main():
    folder, world, *rest = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    mine = DEATH | EXTRA if world == "death" else VOID
    names = [k for k in rest if k in mine] or list(mine)
    made = {name: build(name, mine[name]()) for name in names}
    if "near" in rest or not {"near", "game"} & set(rest):
        for name, one in made.items():
            near(folder, name, one)
    if "game" in rest or not {"near", "game"} & set(rest):
        game(folder, world, made)


if __name__ == "__main__":
    main()
