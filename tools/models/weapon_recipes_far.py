"""The recipes of staffs, wands, shields and crossbows. `RECIPES` here holds those of the two other files too.

A staff's and a wand's far end look to +Z. A shield's outer face looks to -Y while it is drawn here and to +Y in its file (`shown` turns it), which
the engine reads as -Y: the sideways axis is mirrored on the way. Its row in the table of weapon meshes lays it on the arm from there. A crossbow shoots along +Z, its upper side looks to -Y, and the hand is at its trigger.
"""

from __future__ import annotations

import math

import crests
import numpy as np
import ornament as orn
from weapon_kit import bar, board, cloud, grip, ring, smooth, stamp, turned
from weapon_recipes import collar, filigree, fluted, grip_cord, grip_strap, rings_cut, signs
from weapon_recipes_hafted import RECIPES as HELD_CLOSE
from weapon_recipes_hafted import butt, dented, facing, horn_rings, skull, spike

# staffs: the head 68 above the grip, the foot 38 below it ------------------------------------------------------------


def gnarled(s, a, xyz):
    """A branch as it grew, its bark gone and its skin smoothed by hands: knots where twigs were, the grain flowing round them, a few long cracks where it dried."""
    s, a = np.broadcast_arrays(np.asarray(s, float), np.asarray(a, float))
    rng = np.random.default_rng(61)
    h, dark, way = 0.05 * cloud(s + 2.3 * a, 4, 5.0) + 0.03 * cloud(1.7 * s - 3 * a, 9, 2.0), np.zeros(s.shape), a.copy()
    for k, at in enumerate(np.arange(6.0, 110.0, 9.5)):
        at, side, big = at + rng.uniform(-3, 3), 2.2 * math.sin(2.3 * k), rng.uniform(0.6, 1.15)
        along, across = (s - at) / 1.5, a - side
        d = np.hypot(along, across) / big
        h = h + 0.30 * big * np.exp(-((d / 1.1) ** 2)) - 0.15 * big * np.exp(-((d / 0.45) ** 2))
        dark = np.maximum(dark, 0.85 * (1 - smooth(0.25, 0.6, d)))
        way = way - 0.42 * big * np.tanh(across / 0.7) * np.exp(-((d / 1.3) ** 2))      # never so much that the photo turns back on itself
    for _ in range(11):                                   # where it dried: a hair at its ends, a millimetre in its middle
        start, long, side = rng.uniform(0, 88), rng.uniform(5, 19), rng.uniform(-4.6, 4.6)
        t = np.clip((s - start) / long, 0, 1)
        wide = 0.075 * np.sin(np.pi * t) ** 0.6 + 1e-4
        line = np.clip(1 - np.abs(a - side - 0.16 * cloud(s, int(rng.integers(1000)), 2.6)) / wide, 0, 1) * (t > 0) * (t < 1)
        h, dark = h - 0.05 * line, np.maximum(dark, line)
    return {"h": h, "deep": dark, "tint": 0.5 * cloud(s, 6, 7.0), "round": way}


def rooty(s, a, xyz):
    """A root: a soft ridge or two along it, nothing regular."""
    line = 1 - np.abs(np.sin(0.9 * a + 0.5 * cloud(s, 21, 5.0)))
    return {"h": -0.07 * line**6 + 0.05 * cloud(s + 1.5 * a, 5, 2.2), "deep": 0.45 * line**14, "tint": 0.4 * cloud(s, 15, 4.0)}


def staff_shaft(top, look="wood", radius=1.65, line=None, detail=None, skin="leather", wound="leather", foot="iron", **more):
    """The pole with its two grips and its shoe."""
    line = line or [(0, 0, -36), (0, 0, top)]
    return [bar("shaft", look, line, [(0, radius * 0.86), (0.3, radius), (1, radius * 0.98)], [(0, radius * 0.84), (0.3, radius * 0.97), (1, radius * 0.95)], sides=14, every=3.4, ends=(0.5, 0.5), detail=detail, curve=len(line) > 2, follow=0.6 if detail is gnarled else 0.0),
            grip("grip", skin, -9, 9, radius + 0.22, radius + 0.18, wound=wound, **({"pitch": 2.0, "seed": 101, "every": 2.0} | more)),
            turned("foot", foot, [(1.75, 6.4), (1.9, 5.8), (1.8, 1.4), (1.35, -0.4), (0.7, -1.7), (0.001, -2.2)], at=(0, 0, -36), sides=14, detail=rings_cut((0.9, 4.9)))]


def stone(at, r, tall=1.25, look="black"):
    """A dark stone, broken in long faces."""
    x, y, z = at

    def faces(s, a, xyz):
        q = ((np.arctan2(xyz[..., 1] - y, xyz[..., 0] - x) * 3 / np.pi + 0.35 * np.floor(s / (0.9 * r))) % 1.0) - 0.5
        return {"h": 0.6 * r * (0.866 / np.cos(np.pi * q / 3) - 0.95), "deep": 0.3 * smooth(0.42, 0.5, np.abs(q)), "tint": 0.4 * cloud(s + a, 7, 1.5)}
    return bar("stone", look, [(x, y, z - r * tall), (x, y, z), (x, y, z + r * tall * 1.25)], [(0, 0.3 * r), (0.34, r), (0.62, 0.86 * r), (1, 0.05)], [(0, 0.3 * r), (0.34, 0.95 * r), (0.62, 0.8 * r), (1, 0.05)], power=1.7, sides=10, every=1.6, ends=(0.3, 0.2),
               curve=False, detail=faces, follow=0.8)


def staff():
    out = staff_shaft(50.0, detail=gnarled, line=[(0.5, 0, -36), (0, 0, -9), (0, 0, 9), (0.9, 0.2, 28), (0, 0, 50)])
    # ROOTS THAT HOLD A STONE: the branch opens into five fingers, no two alike
    for k, (turn, wide, top) in enumerate(((0, 4.7, 66.5), (68, 4.2, 63.5), (140, 4.8, 68.0), (212, 4.3, 64.5), (286, 4.6, 65.5))):
        a = math.radians(turn)
        c, s = math.cos(a), math.sin(a)
        out.append(bar(f"root {k}", "wood", [(0.5 * c, 0.5 * s, 44), (1.7 * c, 1.7 * s, 50), (wide * c, wide * s, 56.5), (wide * 0.92 * c, wide * 0.92 * s, 62), (0.38 * wide * c, 0.38 * wide * s, top)], [(0, 1.25), (0.3, 1.2), (0.7, 0.85), (1, 0.14)],
                       [(0, 1.25), (0.3, 1.2), (0.7, 0.85), (1, 0.14)], sides=8, every=2.0, ends=(0.4, 0.3), detail=rooty))
    return [*out, stone((0, 0, 58.4), 3.3, look="stone"), bar("band", "iron", [(0, 0, 40.5), (0, 0, 44.6)], 2.35, 2.3, ends=(0.3, 0.3), curve=False, sides=16, every=2.0, detail=rings_cut((0.8, 3.3)))]


def crook():
    a = np.radians(np.linspace(180, -105, 12))
    hook = [(9.4 + 9.4 * math.cos(t), 0, 58.4 + 9.2 * math.sin(t)) for t in a]
    line = [(0, 0, -36), (0, 0, -9), (0, 0, 9), (0.4, 0, 30), (0, 0, 48), *hook[0:]]
    thick = [(0, 1.45), (0.3, 1.62), (0.62, 1.7), (0.85, 1.45), (0.96, 1.25), (1, 1.0)]
    out = [bar("crook", "black wood", line, thick, thick, sides=14, every=2.2, ends=(0.5, 0.4), detail=gnarled, follow=0.5), *staff_shaft(12, look="black wood", skin="linen", wound="cord", pitch=0.55, foot="bone")[1:]]
    # KNUCKLE BONES THREADED ON THE BEND, a skull that hangs in it, and grave linen under it
    for k, t in enumerate((158, 122, 86, 50, 14)):
        q = math.radians(t)
        way = np.array((-math.sin(q), 0, math.cos(q)))
        out.append(turned(f"bone {k}", "bone", [(1.55, -1.5), (2.35, -1.2), (2.2, -0.5), (1.85, 0), (2.2, 0.5), (2.35, 1.2), (1.55, 1.5)], sides=8, soft=True, detail=lambda s, a_, xyz: {"h": 0.05 * cloud(s + 2 * a_, 9, 0.7), "deep": 0.3 * smooth(0.2, 0.9, cloud(s + a_, 11, 1.0))}).moved(by=(9.4 + 9.4 * math.cos(q), 0, 58.4 + 9.2 * math.sin(q)), turn=facing(way)))
    out += [part.moved(by=(0, 1.0, 0)) for part in skull(10.4, 57.6, 0.0, 2.35)]
    out += [bar("cord", "linen", [(9.6, 0, 66.3), (10.0, 0.2, 62.5), (10.4, 0.4, 58.6)], 0.32, 0.32, sides=6, every=1.6, ends=(0.1, 0.1), detail=grip_cord(0.5)),
            bar("wrapping", "linen", [(0.2, 0, 38.0), (0, 0, 48.0)], [(0, 1.95), (0.5, 2.15), (1, 1.95)], [(0, 1.95), (0.5, 2.15), (1, 1.95)], ends=(0.3, 0.3), curve=False, sides=14, every=2.0, detail=grip_strap(1.5, 34), follow=0.6)]
    out += [bar(f"rag {k}", "linen", points, [(0, 0.7), (0.6, 1.15), (1, 0.6)], 0.15, power=4, sides=8, every=1.6, ends=(0, 0.2), detail=lambda s, a_, xyz: {"h": 0.05 * cloud(s, 3, 1.2), "tint": 0.6 * cloud(s, 4, 3.0)})
            for k, points in enumerate(([(-1.6, -1.2, 40), (-3.2, -1.5, 34), (-2.6, -1.6, 28), (-3.9, -1.5, 22)], [(1.2, -1.6, 39.5), (2.3, -1.9, 35), (1.7, -1.9, 30.5)]))]
    return out


def links(name, look, start, end, sag=0.0, size=1.5, thick=0.3):
    """A chain between two places: links that stand across each other."""
    start, end = np.asarray(start, float), np.asarray(end, float)
    long = np.linalg.norm(end - start)
    count = max(2, round(long / (size * 1.25)))
    share = np.linspace(0, 1, 60)
    line = start + (end - start) * share[:, None] - np.array((0, 0, sag)) * (4 * share * (1 - share))[:, None]
    run = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))))
    out = []
    for k in range(count):
        s = (k + 0.5) / count * run[-1]
        at = np.array([np.interp(s, run, line[:, j]) for j in range(3)])
        way = np.array([np.interp(min(s + 0.3, run[-1]), run, line[:, j]) - np.interp(max(s - 0.3, 0), run, line[:, j]) for j in range(3)])
        half = 0.5 * run[-1] / count + thick
        out.append(ring(f"{name} {k}", look, (0, 0, 0), (size * 0.52, half), thick, axis="y" if k % 2 else "x", sides=4, count=9).moved(by=at, turn=facing(way)))
    return out


def censer_staff():
    def pierced(s, a, xyz):
        """The censer's shell: openings like leaves, a band of beads between them, soot round each."""
        turn, z = np.arctan2(xyz[..., 1], xyz[..., 0]), xyz[..., 2] - 47.6
        q = np.abs(((turn * 6 / (2 * np.pi)) % 1.0) - 0.5) * 2
        hole = np.minimum(np.hypot(q / 0.55, (z - 2.6) / 1.5), np.hypot((1 - q) / 0.42, (z + 2.5) / 1.35))
        band = np.exp(-((z / 0.5) ** 2))
        return {"h": -0.35 * smooth(1.05, 0.85, hole) + 0.10 * smooth(0.3, 0.0, np.abs(hole - 1.2)) + 0.14 * band * (0.6 + 0.4 * np.cos(28 * turn)), "deep": np.maximum(smooth(1.1, 0.9, hole), 0.5 * smooth(1.9, 1.0, hole)), "tint": -0.5 * smooth(2.2, 1.0, hole)}

    out = staff_shaft(57, look="black wood", skin="red leather")
    # AN ARM LIKE A LAMP'S: the pole ends in a finial, the arm swings out from it and carries the censer on three chains
    arm = [(0, 0, 55.0), (3.0, 0, 61.5), (8.4, 0, 64.6), (13.2, 0, 62.4), (13.8, 0, 58.4), (11.6, 0, 57.4)]
    out += [bar("arm", "iron", arm, [(0, 1.5), (0.4, 1.15), (0.85, 0.85), (1, 0.4)], [(0, 1.3), (0.4, 1.0), (0.85, 0.8), (1, 0.4)], power=3.2, sides=12, every=1.5, ends=(0, 0.4)),
            bar("brace", "iron", [(1.2, 0, 47.5), (5.6, 0, 50.0), (7.4, 0, 55.5), (6.4, 0, 60.6)], [(0, 0.9), (0.5, 0.7), (1, 0.6)], [(0, 0.9), (0.5, 0.7), (1, 0.6)], power=3.2, sides=10, every=1.8, ends=(0, 0)),
            bar("socket", "iron", [(0, 0, 44.6), (0, 0, 57.6)], 2.15, 2.1, power=2.6, sides=16, every=2.2, ends=(0.3, 0.3), curve=False, detail=rings_cut((1.4, 11.6), gold=(2.6, 10.4))),
            turned("finial", "iron", [(1.9, 0), (1.3, 1.0), (1.9, 2.4), (2.2, 3.6), (1.5, 5.4), (0.7, 8.4), (0.001, 10.6)], at=(0, 0, 57.3), sides=14, soft=True, detail=fluted(6, 0.15))]
    x, z = 13.0, 47.6
    shell = [(0.001, -5.4), (1.0, -5.2), (1.3, -4.6), (2.6, -4.2), (4.2, -2.8), (4.9, -0.6), (4.9, 0.6), (4.2, 2.8), (2.8, 4.2), (1.5, 5.0), (1.0, 6.0), (0.001, 6.3)]
    out += [turned("censer", "bronze", shell, at=(x, 0, z), sides=22, soft=True, detail=pierced), ring("eye", "iron", (x, 0, z + 9.4), 0.9, 0.26, axis="y", sides=6, count=12)]
    for k in range(3):
        a = math.radians(90 + 120 * k)
        out += links(f"chain {k}", "iron", (x + 4.4 * math.cos(a), 4.4 * math.sin(a), z + 1.8), (x + 0.3 * math.cos(a), 0.3 * math.sin(a), z + 8.8), size=1.0, thick=0.2)
    return [*out, ring("hanger", "iron", (x, 0, 57.7), 0.95, 0.26, axis="x", sides=6, count=12), collar(9.4, 2.05, 2.0, 0.8, look="bronze"), collar(-9.4, 2.05, 2.0, 0.8, look="bronze")]


def crosier():
    # A FERN'S HEAD OF GOLD that rolls in one and three quarter turns, leaves along its back, a star of eight in its middle
    t = np.linspace(0, 1, 26)
    turn, r = np.radians(180 - 560 * t), 10.6 * (1 - 0.72 * t)
    middle = np.stack((8.4 - 0.6 * t, 0 * t, 57.0 + 0.4 * t), 1)
    volute = middle + np.stack((r * np.cos(turn), 0 * t, r * np.sin(turn) * (10.6 / 10.6)), 1)
    line = np.vstack((((0, 0, 40.0), (-0.9, 0, 48.0)), volute))
    out = [*staff_shaft(42, look="black wood", skin="red leather", foot="gold"),
           bar("volute", "black", line, [(0, 1.8), (0.25, 1.75), (0.7, 1.2), (1, 0.7)], [(0, 1.7), (0.25, 1.6), (0.7, 1.1), (1, 0.7)], power=3.0, sides=14, every=1.35, ends=(0, 0.5), detail=filigree(74, 2.5, 121, size=0.85))]
    for k in range(2, 17, 2):                                          # the leaves
        at, away = volute[k], volute[k] - middle[k]
        away /= np.linalg.norm(away)
        on = np.array((away[2], 0, -away[0]))
        big = 1.0 - 0.045 * k
        out.append(bar(f"leaf {k}", "gold", [at + away * 1.0, at + away * 2.6 * big + on * 0.5, at + away * 3.3 * big + on * 2.4 * big], [(0, 0.5), (0.4, 1.05 * big), (1, 0.06)], [(0, 0.45), (0.4, 0.35), (1, 0.06)], sides=8, every=0.9, ends=(0, 0.2)))
    core = volute[-1] - np.array((0.0, 0, 0))
    star = [(5 + 2.6 * (k % 2 == 0), 0) for k in range(16)]
    out.append(turned("star", "gold", [(0.001, -1.7), (0.7, -1.6), (1.7, -1.0), (3.4, -0.35), (3.6, 0.0), (3.4, 0.35), (1.7, 1.0), (0.7, 1.6), (0.001, 1.7)], at=(core[0], 0, core[2]), axis="y", sides=32, lobes=lambda a, z: 0.72 + 0.28 * np.abs(np.cos(4 * a)) ** 1.5 * 1.35 / 1.0 if len(star) else 1.0))
    out += [turned("knop", "gold", [(1.75, -3.4), (2.3, -3.0), (2.0, -2.2), (3.1, -1.0), (3.5, 0.0), (3.1, 1.0), (2.0, 2.2), (2.3, 3.0), (1.75, 3.4)], at=(0, 0, 37.0), sides=20, soft=True, detail=fluted(10, 0.2)),
            bar("sleeve", "black", [(0, 0, 20.0), (0, 0, 33.6)], 2.0, 1.95, sides=16, every=2.6, ends=(0.3, 0.3), curve=False, detail=filigree(13.6, 3.0, 123, size=0.9)), collar(19.8, 2.15, 2.1, 0.9, look="gold"), collar(9.4, 2.05, 2.0, 0.8, look="gold"), collar(-9.4, 2.05, 2.0, 0.8, look="gold")]
    return out


def runestaff():
    row = signs(44.0, 1.7, 41, tall=2.6, gap=1.0, stroke=0.15)

    def cut_in(s, a, xyz):
        """Signs down all four sides of the squared pole."""
        side = np.arctan2(xyz[..., 1], xyz[..., 0])
        quarter = (np.round(side / (np.pi / 2)) % 2).astype(bool)
        across = np.where(quarter, xyz[..., 0], xyz[..., 1])
        h, gold, ground = stamp(row, across, np.broadcast_to(s, across.shape), start=1.4)
        return {"h": h, "gold": gold, "deep": ground}

    out = [*staff_shaft(14, look="black wood", skin="linen", wound="cord", pitch=0.5)[1:], bar("lower pole", "black wood", [(0, 0, -36), (0, 0, 10.4)], 1.6, 1.55, power=5, sides=16, every=4, ends=(0.4, 0.2), curve=False),
           bar("pole", "black:silver", [(0, 0, 9.6), (0, 0, 49.0)], 1.62, 1.62, power=7, sides=16, every=3.0, ends=(0.2, 0.2), curve=False, detail=cut_in)]
    # A HEAD LIKE A STANDING STONE between two horns of iron, the same signs in it
    big = signs(14.0, 3.0, 43, tall=4.6, gap=1.2, stroke=0.26)

    def face(s, a, xyz):
        x = np.where(xyz[..., 1] < 0, xyz[..., 0], -xyz[..., 0])
        h, gold, ground = stamp(big, x, xyz[..., 2], start=51.6)
        return {"h": h + 0.12 * np.minimum(0, cloud(s + 1.3 * a, 12, 1.7)), "gold": gold, "deep": ground}
    out += [bar("stone", "black:silver", [(0, 0, 48.4), (0, 0, 58), (0.3, 0, 66.4)], [(0, 2.5), (0.5, 2.9), (0.85, 2.2), (1, 0.8)], [(0, 1.7), (0.5, 1.9), (0.85, 1.4), (1, 0.6)], power=4, sides=16, every=1.8, ends=(0.4, 0.6), curve=False, detail=face)]
    for side in (-1, 1):
        out += [bar(f"horn {side}", "iron", [(side * 1.4, 0, 45.0), (side * 5.0, 0, 48.6), (side * 6.7, 0, 55.5), (side * 5.6, 0, 62.4), (side * 3.4, 0, 68.0)], [(0, 1.3), (0.3, 1.25), (0.7, 0.85), (1, 0.08)], [(0, 1.5), (0.3, 1.2), (0.7, 0.8), (1, 0.08)], power=3.4, sides=12, every=1.7, ends=(0, 0.3)),
                bar(f"clasp {side}", "iron", [(side * 6.2, 0, 57.6), (side * 2.6, 0, 57.2)], [(0, 0.6), (1, 0.75)], [(0, 0.6), (1, 0.9)], power=4, sides=8, every=1.5, ends=(0, 0), curve=False)]
    return [*out, bar("collar", "iron:silver", [(0, 0, 43.0), (0, 0, 49.6)], [(0, 2.0), (0.6, 2.4), (1, 3.0)], [(0, 2.0), (0.6, 2.2), (1, 2.2)], power=5, sides=16, every=2.0, ends=(0.3, 0.3), curve=False, detail=rings_cut((), gold=(0.8, 5.8))), collar(10.2, 2.0, 2.0, 1.2, look="iron")]


# wands: the tip 31 above the grip, the end 9 below it ----------------------------------------------------------------


def handle(look="leather", wound="leather", radius=1.15, knob="iron", **more):
    return [grip("grip", look, -5.4, 5.4, [(-5.4, radius * 0.94), (0, radius * 1.1), (5.4, radius * 0.9)], [(-5.4, radius * 0.9), (0, radius * 1.05), (5.4, radius * 0.87)], wound=wound, **({"pitch": 1.4, "seed": 111, "bumps": 0.03} | more)),
            turned("knob", knob, [(1.0, 0.2), (1.45, -0.4), (1.65, -1.4), (1.35, -2.4), (0.8, -3.0), (0.001, -3.3)], at=(0, 0, -5.7), sides=16, soft=True, detail=fluted(8, 0.07) if knob in ("gold", "silver") else rings_cut((0.9,)))]


def rod(look="wood", low=4.8, high=26.0, radius=0.98, top=0.62, detail=None, bend=0.0):
    return bar("rod", look, [(0, 0, low), (bend, 0, (low + high) / 2), (0, 0, high)], [(0, radius), (1, top)], [(0, radius), (1, top)], sides=12, every=1.8, ends=(0.2, 0.2), detail=detail or (lambda s, a, xyz: {"h": 0.05 * np.minimum(0, cloud(s + 3 * a, 5, 1.6)), "tint": 0.4 * cloud(s, 8, 6.0)}))


def wand():
    out = [*handle(), rod(detail=lambda s, a, xyz: {"h": 0.45 * gnarled(1.7 * s, 1.5 * a, xyz)["h"], "deep": gnarled(1.7 * s, 1.5 * a, xyz)["deep"]}, bend=0.5), collar(5.7, 1.2, 1.16, 0.8), collar(14.0, 1.08, 1.05, 0.5).moved((0.48, 0, 0)), collar(23.2, 0.95, 0.92, 0.7)]
    for k in range(3):                                                 # iron claws round a splinter of dark stone
        a = math.radians(90 + 120 * k)
        c, s = math.cos(a), math.sin(a)
        out.append(bar(f"claw {k}", "iron", [(0.7 * c, 0.7 * s, 22.8), (1.5 * c, 1.5 * s, 25.4), (1.65 * c, 1.65 * s, 27.2), (0.75 * c, 0.75 * s, 29.4)], [(0, 0.42), (0.5, 0.4), (1, 0.1)], [(0, 0.42), (0.5, 0.36), (1, 0.1)], sides=8, every=1.0, ends=(0, 0.2)))
    return [*out, stone((0, 0, 27.2), 1.25, tall=1.6)]


def bone_wand():
    shin = [(0, 1.25), (0.08, 1.05), (0.3, 0.78), (0.65, 0.72), (0.9, 0.98), (1, 1.2)]
    out = [grip("grip", "linen", -5.4, 5.4, 1.22, 1.15, wound="cord", pitch=0.42, seed=113, every=1.2),
           bar("bone", "bone", [(0.2, 0, -8.0), (0, 0, 0), (0.3, 0, 12.0), (0, 0, 24.6)], shin, shin, sides=14, every=1.3, ends=(0.5, 0.5), detail=lambda s, a, xyz: {"h": 0.06 * cloud(s + 2 * a, 9, 0.8) - 0.07 * np.abs(np.sin(1.3 * a + 0.1 * s)) ** 6, "deep": 0.5 * smooth(0.3, 0.9, cloud(0.3 * s + 2 * a, 12, 0.8))}, follow=0.4)]
    out += [turned(f"knuckle {k}", "bone", [(0.001, -1.0), (0.8, -0.85), (1.15, 0), (0.8, 0.85), (0.001, 1.0)], at=(x, 0, z), sides=12, soft=True) for k, (x, z) in enumerate(((-0.75, -8.0), (0.85, -7.9)))]
    # A HAND'S FINGERS at its far end, closed on nothing
    for k, (turn, wide, top) in enumerate(((200, 2.2, 29.4), (262, 2.3, 31.0), (322, 2.2, 30.2), (80, 2.0, 28.2))):
        a = math.radians(turn)
        c, s = math.cos(a), math.sin(a)
        points = [(0.6 * c, 0.6 * s, 23.6), (1.9 * c, 1.9 * s, 26.0), (wide * c, wide * s, 28.2), (0.5 * wide * c, 0.5 * wide * s, top)]
        out.append(bar(f"finger {k}", "bone", points, [(0, 0.5), (0.3, 0.38), (0.38, 0.52), (0.55, 0.32), (0.66, 0.44), (0.85, 0.26), (1, 0.05)], [(0, 0.5), (0.3, 0.38), (0.38, 0.52), (0.55, 0.32), (0.66, 0.44), (0.85, 0.26), (1, 0.05)], sides=8, every=0.7, ends=(0.2, 0.15)))
    out += [bar("wrapping", "linen", [(0.1, 0, 19.0), (0, 0, 24.4)], [(0, 1.05), (0.5, 1.3), (1, 1.2)], [(0, 1.05), (0.5, 1.3), (1, 1.2)], ends=(0.2, 0.2), curve=False, sides=12, every=1.4, detail=grip_strap(0.9, 44), follow=0.6),
            bar("rag", "linen", [(-0.9, -0.7, 20.5), (-1.9, -0.9, 16.5), (-1.5, -1.0, 12.5), (-2.3, -0.9, 9.0)], [(0, 0.4), (0.6, 0.7), (1, 0.35)], 0.12, power=4, sides=8, every=1.2, ends=(0, 0.2), detail=lambda s, a, xyz: {"tint": 0.6 * cloud(s, 4, 2.0)})]
    return out


def focus_wand():
    out = [*handle("strap", knob="silver", radius=1.1), rod("black wood", radius=0.86, top=0.55, high=23.4), collar(5.7, 1.18, 1.14, 0.7, look="silver"),
           *[collar(z, w, w, 0.34, look="silver", name=f"ring {z}") for z, w in ((10.0, 0.92), (11.0, 0.92), (17.0, 0.82))],
           # A LENS IN A RING OF SILVER, four arms that aim at its middle
           ring("frame", "silver", (0, 0, 26.6), 3.6, 0.42, axis="y", squash=1.5, sides=10, count=30, detail=rings_cut(tuple(np.arange(0.9, 22.6, 1.88)))),
           turned("lens", "black", [(0.001, -0.75), (1.0, -0.66), (1.9, -0.36), (2.3, 0), (1.9, 0.36), (1.0, 0.66), (0.001, 0.75)], at=(0, 0, 26.6), axis="y", sides=22, soft=True),
           ring("inner frame", "silver", (0, 0, 26.6), 2.3, 0.26, axis="y", squash=1.6, sides=8, count=24)]
    for k in range(4):
        a = math.radians(90 * k)
        d = np.array((math.cos(a), 0, math.sin(a)))
        at = np.array((0, 0, 26.6))
        out.append(bar(f"arm {k}", "silver", [at + d * 2.2, at + d * 3.4], 0.24, 0.3, sides=8, every=0.7, ends=(0, 0), curve=False))
        if k != 3:
            out.append(spike(f"point {k}", "silver", [at + d * 3.8, at + d * 4.4, at + d * (4.9 if k != 1 else 4.4)], 0.42, flat=0.8, sides=8, every=0.6))
    return [*out, turned("neck", "silver", [(0.62, -2.0), (0.8, -1.6), (0.7, -0.8), (1.0, 0), (0.6, 0.7)], at=(0, 0, 22.8), sides=12, soft=True)]


def ember_wand():
    def charred(s, a, xyz):
        x, y = s / 1.05, a / 0.62
        cell = np.minimum(np.abs(np.sin(np.pi * (x + 0.25 * cloud(s + a, 3, 1.2)))), np.abs(np.sin(np.pi * (y + 0.5 * (np.floor(x) % 2) + 0.2 * cloud(s, 4, 1.0)))))
        return {"h": 0.13 * (cell**0.5 - 1), "deep": 0.9 * (1 - smooth(0.05, 0.4, cell)), "tint": -0.4 * smooth(6, 18, s)}

    out = [*handle("red leather", radius=1.12), rod("black wood", radius=1.0, top=0.95, high=24.4, detail=charred, bend=-0.5), collar(5.7, 1.2, 1.16, 0.8), collar(23.4, 1.3, 1.26, 0.9),
           bar("ember", "ember", [(0, 0, 24.0), (0, 0, 26.6), (0, 0, 29.2)], [(0, 0.8), (0.4, 1.35), (0.75, 1.1), (1, 0.4)], [(0, 0.8), (0.4, 1.3), (0.75, 1.0), (1, 0.4)], power=2.6, sides=12, every=0.8, ends=(0.2, 0.4), curve=False, detail=lambda s, a, xyz: {**charred(s * 1.1, a * 0.8, xyz), "tint": 0.0})]
    for k in range(5):                                                 # the iron basket round it
        a = math.radians(72 * k + 18)
        c, s = math.cos(a), math.sin(a)
        out.append(bar(f"rib {k}", "iron", [(1.1 * c, 1.1 * s, 23.4), (2.15 * c, 2.15 * s, 25.4), (2.1 * c, 2.1 * s, 27.6), (0.25 * c, 0.25 * s, 30.6)], 0.27, 0.27, power=3.4, sides=8, every=0.9, ends=(0, 0.1)))
    return [*out, ring("hoop", "iron", (0, 0, 26.6), 2.2, 0.24, axis="z", sides=8, count=20), spike("tip", "iron", [(0, 0, 29.8), (0, 0, 30.4), (0, 0, 31.2)], 0.5, flat=1.0, every=0.5)]


def siphon_wand():
    out = [*handle("red leather", radius=1.1, knob="gold"), rod("black", radius=0.95, top=0.7, high=20.0, detail=filigree(15.2, 1.7, 131, size=0.62)), collar(5.7, 1.22, 1.18, 0.8, look="gold")]
    # A PHIAL of black glass that still holds a little, in the coils of two golden serpents whose heads meet over its mouth
    out += [turned("phial", "glass", [(0.001, 0), (0.9, 0.1), (1.5, 1.2), (1.6, 3.0), (1.25, 5.2), (0.62, 6.6), (0.6, 7.6), (0.95, 8.0), (0.6, 8.3), (0.001, 8.3)], at=(0, 0, 20.4), sides=18, soft=True, detail=lambda s, a, xyz: {"blood": 0.8 * smooth(23.4, 22.6, xyz[..., 2] + 0.25 * cloud(a, 4, 1.0))})]
    for side in (0, math.pi):
        t = np.linspace(0, 1, 22)
        r = np.interp(t, (0, 0.2, 0.5, 0.75, 0.9, 1), (1.0, 1.15, 1.95, 1.75, 1.15, 0.9))
        turn, z = side + 2 * math.pi * 1.55 * t, 12.0 + 17.4 * t
        body = np.stack((r * np.cos(turn), r * np.sin(turn), z), 1)
        thick = [(0, 0.08), (0.2, 0.3), (0.85, 0.36), (0.92, 0.5), (0.97, 0.42), (1, 0.16)]
        out.append(bar(f"serpent {side:.0f}", "gold", body, thick, thick, sides=8, every=0.9, ends=(0.1, 0.1), detail=lambda s, a, xyz: {"h": 0.03 * np.sin(5.4 * s + 3 * a) * np.sin(5.4 * s - 3 * a), "deep": 0.5 * smooth(0.5, 0.0, np.abs(np.sin(5.4 * s + 3 * a) * np.sin(5.4 * s - 3 * a)) * 4)}))
    return [*out, turned("needle", "silver", [(0.5, 0), (0.62, 0.4), (0.34, 0.8), (0.2, 1.4), (0.001, 2.6)], at=(0, 0, 28.5), sides=10)]


# shields -------------------------------------------------------------------------------------------------------------


def planks(wide, seed, along="z", rust=0.0):
    """Boards side by side, their grain and their nails under a worn coat."""
    def detail(x, z, edge, front):
        across, long = (x, z) if along == "z" else (z, x)
        q = np.abs(((across / wide) % 1.0) - 0.5) * 2
        gap = smooth(0.94, 0.985, q)
        which = np.floor(across / wide)
        grain = 0.05 * np.sin(9 * across + 1.6 * cloud(long * 0.12 + 7 * which, seed, 1.0)) + 0.05 * cloud(long * 0.2 + 13 * across, seed + 1, 1.2)
        scar = np.exp(-(((x * 0.8 + z * 0.55 - 4 * math.sin(seed)) / 0.16) ** 2)) * smooth(7, 5, np.abs(z - 3)) if front else 0.0
        return {"h": grain - 0.22 * gap - 0.16 * scar, "deep": np.maximum(gap, 0.7 * scar), "tint": 0.6 * np.sin(5.3 * which + seed) + 0.3 * cloud(long, seed + 3, 9.0)}
    return detail


def together(*details):
    def detail(x, z, edge, front):
        out = {}
        for one in details:
            for key, value in one(x, z, edge, front).items():
                out[key] = out.get(key, 0.0) + value if key in ("h", "tint") else np.maximum(out.get(key, 0.0), value)
        return out
    return detail


def rim(outline, out, thick, wide=0.95, deep=1.25, look="iron", detail=None):
    """The iron bent over the edge."""
    outline = np.asarray(outline, float)
    line = np.stack((outline[:, 0], out(outline[:, 0], outline[:, 1]) + thick / 2, outline[:, 1]), 1)
    line = np.vstack((line, line[:1]))
    run = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))))
    s = np.linspace(0, run[-1], 401)
    line = np.stack([np.interp(s, run, line[:, k]) for k in range(3)], 1)
    return bar("rim", look, line, wide, deep, power=3.0, sides=8, every=5.0, ends=(0, 0), curve=False, detail=detail or (lambda s, a, xyz: {"h": 0.06 * cloud(s, 5, 3.0) + 0.16 * smooth(0.55, 0.4, np.hypot(((s % 9.0) - 4.5), a)), "tint": 0.3 * cloud(s, 6, 6.0)}))


def holds(x=8.0, z=-8.0, y=4.0, back=0.0, wide=11.0):
    """What the hand and the arm go through, on the inner side."""
    return [bar("hand bar", "leather", [(x - 0.2, back, z - 6.6), (x, y - 0.6, z - 5.0), (x, y, z), (x, y - 0.6, z + 5.0), (x - 0.2, back, z + 6.6)], 1.15, 0.95, sides=12, every=2.0, ends=(0.2, 0.2), detail=lambda s, a, xyz: grip_strap(1.6, 51)(s, a, xyz)),
            bar("arm strap", "strap", [(x - wide - 7.5, back, z + 13), (x - wide - 7.0, y + 1.6, z + 12.6), (x - wide, y + 3.4, z + 11.0), (x - wide + 5.4, y + 1.6, z + 9.4), (x - wide + 6.4, back, z + 9.0)], [(0, 2.4), (1, 2.4)], 0.34, power=4, sides=8, every=1.8, ends=(0.2, 0.2), flat=(0, 1, 0))]


def raised(name, look, profile, at, **more):
    """A turned piece that stands out of a shield's face, which looks to -Y: its profile's places are counted as Y is, so that its top has the lowest."""
    profile = sorted(((r, -y) for r, y in profile), key=lambda pair: pair[1])
    return turned(name, look, profile, at=at, axis="y", **more)


def rivets(places, out, r=0.95, look="iron", high=0.75, name="rivet"):
    return [raised(f"{name} {k}", look, [(0.001, -high), (0.5 * r, -0.86 * high), (0.9 * r, -0.4 * high), (r, 0), (r, 0.3)], at=(x, float(out(np.array(x), np.array(z))), z), sides=8) for k, (x, z) in enumerate(places)]


def shown(parts):
    """A shield as its file has it: its outer face to +Y, which the engine reads as -Y."""
    return [part.moved(turn=((-1, 0, 0), (0, -1, 0), (0, 0, 1))) for part in parts]


def oval(rx, rz, count=96, power=2.0):
    a = np.linspace(0, 2 * np.pi, count, endpoint=False)
    c, s = np.cos(a), np.sin(a)
    return np.stack((rx * np.sign(c) * np.abs(c) ** (2 / power), rz * np.sign(s) * np.abs(s) ** (2 / power)), 1)


def heater(wide, top, low, count=26, belly=0.42, arch=1.6):
    """A shield's outline with a straight top and a point below."""
    t = np.linspace(0, 1, count)
    right = np.stack((wide * np.clip(1 - np.clip((t - belly) / (1 - belly), 0, 1) ** 1.9, 0, 1), top + (low - top) * t), 1)
    up = np.stack((np.linspace(-wide, wide, 13)[1:-1], top + arch * (1 - np.linspace(-1, 1, 13)[1:-1] ** 2)), 1)
    return np.vstack((right[:-1], [(0, low)], (right[:-1] * (-1, 1))[::-1], up))


def dome(rx, rz, deep, lift=-4.4):
    return lambda x, z: lift + deep * ((x / rx) ** 2 + 0.55 * (z / rz) ** 2)


def plain_boss(r=8.5, high=5.0, at=(0, 0), out=None, look="iron", detail=None):
    y = float(out(np.array(at[0]), np.array(at[1])))
    return raised("boss", look, [(0.001, -high), (0.35 * r, -0.94 * high), (0.62 * r, -0.68 * high), (0.74 * r, -0.28 * high), (0.78 * r, -0.12 * high), (r, -0.06 * high), (1.02 * r, 0.02), (r, 0.5)], at=(at[0], y - 0.1, at[1]), sides=24, detail=detail or dented)


def shield():
    outline, out = heater(29, 34, -41), dome(29, 40, 5.6)
    band = lambda name, points: bar(name, "iron", [(x, float(out(np.array(x), np.array(z))) - 0.25, z) for x, z in points], 2.0, 0.42, power=4, sides=8, every=3.0, ends=(0.2, 0.2), detail=dented)  # noqa: E731
    return shown([board("body", "wood", outline, out, every=4.5, around=48, detail=planks(9.7, 5), middle=(0, 2)), rim(outline, out, 1.4), plain_boss(out=out, at=(0, 6)),
                  band("cross", [(x, 6.0) for x in np.linspace(-28, 28, 13)]), band("post", [(0, z) for z in np.linspace(33.6, -38, 13)]),
                  *rivets([(x, z) for x, z in ((-24, 6), (-15, 6), (15, 6), (24, 6), (0, 29), (0, 20), (0, -9), (0, -20), (0, -31), (-23, 28), (23, 28), (-21, -8), (21, -8))], out), *holds(back=0.4)])


def tower_shield():
    outline = oval(31, 50, power=7.0)
    out = lambda x, z: -5.4 + 9.0 * (np.abs(x) / 31) ** 2.2  # noqa: E731
    bar_at = lambda name, points, wide: bar(name, "iron", [(x, float(out(np.array(x), np.array(z))) - 0.3, z) for x, z in points], wide, 0.6, power=5, sides=8, every=3.4, ends=(0.2, 0.2), detail=dented)  # noqa: E731
    row = [*[(x, z) for z in (-34, 0, 34) for x in (-26, -17, 17, 26)], *[(0, z) for z in (-44, -24, -13, 13, 24, 44)]]
    return shown([board("body", "black wood", outline, out, thick=1.8, detail=planks(10.4, 9), every=5.0, around=44), rim(outline, out, 1.8, wide=1.3, deep=1.5), *[bar_at(f"band {z}", [(x, z) for x in np.linspace(-30, 30, 13)], 2.9) for z in (-34, 0, 34)],
                  bar_at("spine", [(0, z) for z in np.linspace(-48, 48, 11)], 3.2), bar("ridge", "iron", [(0, -6.2, -47), (0, -6.6, 0), (0, -6.2, 47)], [(0, 0.8), (0.5, 1.4), (1, 0.8)], 1.2, power=1.4, sides=8, every=5, ends=(1, 1)),
                  *rivets(row, out, r=1.25, high=1.5), *holds(back=0.8)])


def buckler():
    outline, out = oval(21, 21), lambda x, z: -3.6 + 5.0 * (np.hypot(x, z) / 21) ** 3
    chased = orn.band(80.0, 3.4, 141, fill=0.55)

    def drawn(x, z, edge, front):
        r, turn = np.hypot(x, z), (np.arctan2(z, x) + np.pi)
        h, gold, ground = stamp(chased, turn * 12.6 - 39.6, 17.4 - r)
        lines = sum(np.exp(-(((r - at) / 0.16) ** 2)) for at in (10.2, 11.4, 18.6))
        if not front:
            return {"h": 0.05 * cloud(x + 2 * z, 7, 2.0)}
        return {"h": h * 1.4 + 0.12 * lines + 0.05 * np.minimum(0, cloud(x + 0.4 * z, 7, 2.2)) * np.maximum(0, cloud(z - 0.4 * x, 47, 2.2)), "gold": gold, "deep": np.maximum(ground, 0.0), "tint": 0.3 * cloud(x - z, 8, 6.0)}
    return shown([board("body", "iron:silver", outline, out, thick=0.8, detail=drawn), rim(outline, out, 0.8, wide=0.75, deep=0.85), plain_boss(r=9.0, high=6.4, out=out, look="iron", detail=rings_cut((11.4, 14.0))),
                  raised("stud", "silver", [(1.9, 0.4), (1.7, -0.4), (0.9, -1.0), (0.8, -2.2), (0.001, -3.6)], at=(0, -9.6, 0), sides=12), *rivets([(8.2 * math.cos(a), 8.2 * math.sin(a)) for a in np.radians(np.arange(22.5, 360, 45))], out, r=0.6),
                  bar("hand bar", "leather", [(0, -0.6, -8.6), (0, 3.4, -6.4), (0, 4.2, 0), (0, 3.4, 6.4), (0, -0.6, 8.6)], 1.3, 1.05, sides=12, every=2.0, ends=(0.2, 0.2), detail=grip_strap(1.6, 53))])


def spiked_shield():
    outline = oval(33, 36, power=2.4)
    out = dome(33, 36, 6.0, lift=-4.6)

    def plates(x, z, edge, front):
        """Four plates beaten over the wood, their borders turned up, old blood under the spikes."""
        seam = np.minimum(np.abs(x + 0.06 * z), np.abs(z - 0.05 * x))
        q = smooth(1.5, 1.1, seam)
        blood = smooth(0.35, 0.8, cloud(0.7 * x + 0.1 * z, 5, 3.0)) * smooth(26, 8, np.hypot(x, z)) if front else 0.0
        return {"h": 0.2 * q - 0.25 * np.exp(-(((seam - 1.7) / 0.16) ** 2)) + 0.12 * np.minimum(0, cloud(x + 0.4 * z, 7, 3.0)) * np.maximum(0, cloud(z - 0.4 * x, 47, 3.0)), "deep": np.exp(-(((seam - 1.7) / 0.2) ** 2)), "blood": 0.7 * blood, "tint": 0.4 * cloud(x - z, 8, 8.0)}
    parts = [board("body", "iron", outline, out, thick=1.6, detail=plates, every=4.5, around=48), rim(outline, out, 1.6, wide=1.2, deep=1.35), plain_boss(r=9.5, high=4.6, out=out),
             raised("great spike", "blade", [(2.9, 0.6), (2.9, -0.6), (2.2, -1.2), (1.7, -5.5), (0.9, -11.0), (0.001, -15.0)], at=(0, -8.6, 0), sides=12, lobes=lambda a, z: 1 - 0.12 * np.abs(np.sin(2 * a)))]
    for k in range(8):
        a = math.radians(45 * k + 22.5)
        x, z = 21.5 * math.cos(a), 23.5 * math.sin(a)
        parts.append(raised(f"spike {k}", "blade", [(2.4, 0.5), (2.4, -0.3), (1.6, -0.7), (1.15, -3.0), (0.001, -8.0)], at=(x, float(out(np.array(x), np.array(z))), z), sides=10))
    for k in range(12):                                                # and teeth all round the edge
        a = math.radians(30 * k + 15)
        n = np.array((math.cos(a) / 33, 0, math.sin(a) / 36))
        n /= np.linalg.norm(n)
        at = np.array((33 * math.cos(a), float(out(np.array(33 * math.cos(a)), np.array(36 * math.sin(a)))) + 0.8, 36 * math.sin(a))) * (1.03, 1, 1.03)
        parts.append(spike(f"tooth {k}", "blade", [at - n * 0.6, at + n * 2.4, at + n * 5.4], 1.35, sides=8, curve=False))
    return shown([*parts, *holds(back=0.4)])


def corded(s, a, xyz):
    """A gilt rim filed like a fine cord, its strands 4 mm wide."""
    q = np.sin(2 * np.pi * (s / 0.85 + a / 2.6))
    return {"h": 0.05 * q, "deep": 0.75 * smooth(-0.45, -0.9, q)}


def kite_shield():
    outline = np.asarray([(x, z) for x, z in heater(27, 38, -52, belly=0.16, count=34, arch=5.0)])
    out = dome(27, 46, 6.4, lift=-4.8)
    sheet = orn.Field(56.0, 100.0, 0.05)
    closed = np.vstack((outline, outline[:1]))
    run = np.concatenate(([0.0], np.cumsum(np.hypot(*np.diff(closed, axis=0).T))))
    dense = np.stack([np.interp(np.arange(0, run[-1], 0.4), run, closed[:, k]) for k in range(2)], 1)
    beast = crests.beast(30.0, 0.05)
    orn.set_in(sheet, beast, (28.0 - beast.wide / 2, 53.0 - 9.0))

    def bordered(x, z, edge):
        """A flat gilt border 17 mm wide and a millimetre high: a line cut along either side, a row of lozenges between. Vines so narrow are lost in a picture
        of 5 dots a centimetre."""
        high, gold, dark = np.zeros(edge.shape), np.zeros(edge.shape), np.zeros(edge.shape)
        on = (edge > 1.2) & (edge < 3.4)
        at = np.stack((x[on], z[on]), 1)
        near = np.concatenate([((at[k:k + 20000, None] - dense[None]) ** 2).sum(-1).argmin(1) for k in range(0, len(at), 20000)]) if len(at) else np.zeros(0, int)
        along, d = near * 0.4 + 0.0, edge[on] - 2.3
        back = np.roll(dense, -1, 0) - dense                                        # finer than the outline's points: how far along the last step
        along = along + ((at - dense[near]) * back[near]).sum(1) / np.maximum(np.hypot(*back[near].T), 1e-6)
        inside = smooth(0.85, 0.79, np.abs(d))
        lozenge = np.abs(((along / 2.1) % 1.0) - 0.5) * 2.1 / 0.62 + np.abs(d) / 0.34
        line = np.maximum(smooth(0.11, 0.05, np.abs(np.abs(d) - 0.58)), smooth(0.30, 0.14, np.abs(lozenge - 0.95)))
        high[on], gold[on], dark[on] = inside * (0.10 - 0.05 * line), inside, inside * line * 0.95 + (1 - inside) * 0.5 * smooth(1.05, 0.85, np.abs(d))
        return high, gold, dark

    def drawn(x, z, edge, front):
        if not front:
            return planks(9.0, 13)(x, z, edge, front)
        # its heights are millimetres of a crest twice as large as the armour's
        rows, cols = np.clip((z + 53.0) / sheet.step - 0.5, 0, sheet.h.shape[0] - 1.01), np.clip((x + 28.0) / sheet.step - 0.5, 0, sheet.h.shape[1] - 1.01)
        h, gold, ground = (orn.sample(a, rows, cols) for a in (sheet.h, sheet.gold, sheet.ground))
        high, leaf, dark = bordered(x, z, edge)
        gold, ground, h = np.maximum(gold, leaf), np.maximum(ground, dark), h + high / 0.13
        # HIDE drawn wet over boards: their joints show through it, blows have dented it, and it is scuffed where it stands out
        patch = cloud(x + 2.0 * np.sin(z / 5.0), 17, 6.0) * cloud(z + 2.5 * np.sin(x / 6.0), 23, 7.0)       # patches: a sum of x and z gives stripes across the shield
        joint = np.exp(-((((x / 9.0) % 1.0) - 0.5) / 0.045) ** 2)
        return {"h": 0.13 * h - 0.02 * joint + 0.10 * np.minimum(0, cloud(x + np.sin(z / 3.0), 7, 3.4) * cloud(z, 27, 3.8)) + 0.05 * patch, "gold": gold, "deep": ground,
                "high": 0.55 * (np.abs(gold) < 0.1) * smooth(0.15, 0.6, patch), "tint": 0.3 * patch - 0.1 * joint}
    return shown([board("body", "hide|wood", outline, out, detail=drawn, every=3.4, around=58, follow=0.8, middle=(0, 2), step=0.09), rim(outline, out, 1.4, look="gold", wide=0.8, deep=1.15, detail=corded), *holds(back=0.4)])


# crossbows: the hand at the trigger, the bow before it, 53 wide with one hand and 125 with two -----------------------


def stock(front, back, look="wood", wide=1.7, deep=1.9, drop=1.4, detail=None, groove=True):
    """The tiller, from the bow to the shoulder: a groove for the bolt above (-Y), its end bent down and thickened."""
    long = front - back
    share = lambda z: (z - back) / long  # noqa: E731

    def cut_in(s, a, xyz):
        z = xyz[..., 2]
        base = (detail(s, a, xyz) if detail else {"h": 0.05 * np.minimum(0, cloud(s + 3 * a, 5, 2.0)), "tint": 0.35 * cloud(s, 8, 8.0)})
        if groove:
            q = smooth(0.55, 0.35, np.abs(xyz[..., 0])) * (xyz[..., 1] < 0) * (z > 4.0)
            base["h"], base["deep"] = base["h"] - 0.22 * q, np.maximum(base.get("deep", 0.0), 0.8 * q)
        return base
    return bar("stock", look, [(0, drop + 1.2, back), (0, drop, back * 0.55), (0, 0.2, 0), (0, 0, front * 0.5), (0, 0, front)], [(0, wide * 1.15), (0.12, wide * 1.05), (share(0), wide * 0.92), (share(front * 0.6), wide), (1, wide * 1.2)],
               [(0, deep * 1.6), (0.12, deep * 1.35), (share(0), deep * 0.95), (share(front * 0.6), deep), (1, deep * 1.05)], power=3.8, sides=16, every=2.4 if long < 70 else 4.0, ends=(0.7, 0.3), detail=cut_in)


def prod(half, z, look="blade", bend=9.0, wide=1.5, deep=0.9, tip=0.6, recurve=0.0, y=-0.4, detail=None):
    """The bow, bent back by its string. It answers the bow and where its two ends are."""
    x = np.linspace(-1, 1, 25)
    line = np.stack((half * np.sign(x) * np.abs(x) ** 0.97, 0 * x + y, z - bend * np.abs(x) ** 1.9 + recurve * smooth(0.72, 1.0, np.abs(x)) * 1.0), 1)
    even = [(0, tip), (0.2, wide * 0.78), (0.42, wide), (0.58, wide), (0.8, wide * 0.78), (1, tip)]
    return bar("bow", look, line, [(p, v * deep) for p, v in even], even, power=3.0, sides=12, every=2.6, ends=(0.4, 0.4), detail=detail), line[0], line[-1]


def string(a, b, nock, thick=0.32, look="linen", y=-1.9):
    """Drawn or resting: from one end of the bow to where the nut holds it, and back."""
    a, b = np.asarray(a) + (1.0, 0, -0.2), np.asarray(b) + (-1.0, 0, -0.2)
    return [bar("string", look, [a, (a + np.array((0, y, nock))) / 2 + (0, 0, 0) if False else (a * 0.5 + np.array((-0.3, y, nock)) * 0.5), (-0.6, y, nock), (0.6, y, nock), (b * 0.5 + np.array((0.3, y, nock)) * 0.5), b], thick, thick, sides=6, every=4.0, ends=(0.1, 0.1), curve=False, detail=grip_cord(0.5)),
            *[bar(f"loop {k}", look, [end + np.array((0.9 * s, 0, 0.9)), end + np.array((1.1 * s, 0, -0.4))], 0.95, 0.95, sides=8, every=1.0, ends=(0.2, 0.2), curve=False, detail=grip_cord(0.5)) for k, (end, s) in enumerate(((a - (1.0, 0, -0.2), 1), (b + (1.0, 0, 0.2), -1)))]]


def lock(size=1.0, look="iron", nock=6.0):
    """The nut that holds the string, its plates, and the trigger under it."""
    k = size
    return [bar("lock plate", look, [(0, 0.2 * k, nock - 7.0 * k), (0, 0.1 * k, nock + 2.6 * k)], 2.15 * k, 1.5 * k, power=6, sides=16, every=2.4, ends=(0.4, 0.4), curve=False, detail=rings_cut((1.0, 8.4 * k))),
            turned("nut", "bone" if look == "iron" else look, [(1.25 * k, -1.0 * k), (1.35 * k, -0.8 * k), (1.35 * k, 0.8 * k), (1.25 * k, 1.0 * k)], at=(0, -1.35 * k, nock - 1.2 * k), axis="x", sides=16),
            bar("trigger", look, [(0, 1.6 * k, nock - 2.0 * k), (0, 4.0 * k, nock - 3.4 * k), (0, 4.6 * k, nock - 7.4 * k), (0, 3.6 * k, nock - 14.0 * k)], [(0, 0.55 * k), (1, 0.4 * k)], [(0, 0.7 * k), (0.4, 0.5 * k), (1, 0.3 * k)], power=3, sides=8, every=1.8, ends=(0, 0.3))]


def stirrup(z, size=3.6, look="iron", thick=0.5):
    a = np.radians(np.linspace(-20, 200, 13))
    return bar("stirrup", look, [(size * math.cos(t), 0, z + size * 0.35 + size * 1.05 * math.sin(t)) for t in a], thick, thick * 1.3, power=3, sides=8, every=1.4, ends=(0, 0))


def bolt(low, high, y=-1.75, r=0.42, head="blade", wing=1.2, look="wood", name="bolt", x=0.0):
    long = high - low
    fins = [bar(f"{name} fin {k}", "strap", [(x + s * 0.3, y, low + 0.6), (x + s * (0.4 + wing), y, low + 1.0), (x + s * 0.3, y, low + 0.24 * long)], 0.12, 0.12, sides=6, every=2.0, ends=(0, 0)) for k, s in enumerate((-1, 1))] if wing else []
    return [bar(name, look, [(x, y, low), (x, y, high - 3.0 * r / 0.42)], r, r, sides=8, every=6.0, ends=(0.1, 0), curve=False), *fins,
            bar(f"{name} head", head, [(x, y, high - 4.2 * r / 0.42), (x, y, high - 2.6 * r / 0.42), (x, y, high)], [(0, r * 1.2), (0.38, r * 2.6), (1, 0.05)], [(0, r * 1.2), (0.38, r * 1.6), (1, 0.05)], power=1.5, sides=8, every=1.4, ends=(0, 0.1), curve=False)]


def lashing(z, high, wide, deep, look="strap", name="lashing", pitch=0.8):
    """What ties the bow to the stock."""
    return bar(name, look, [(0, -0.3, z - high), (0, -0.3, z + high)], wide, deep, power=3.4, sides=16, every=1.4, ends=(0.3, 0.3), curve=False, detail=grip_strap(pitch, 57), follow=0.6)


def crossbow():
    bow, a, b = prod(26.5, 31.0, look="wood", bend=8.0, wide=1.9, deep=0.72)
    return [stock(33.5, -15.0), bow, *string(a, b, 6.6), *lock(0.86, nock=6.6), lashing(31.0, 2.6, 2.35, 2.5), stirrup(34.0), *bolt(7.4, 35.6), butt(-14.4, 2.1, 3.1, long=2.2).moved(by=(0, 2.3, 0))]


def repeater():
    bow, a, b = prod(26.5, 30.0, look="blade", bend=9.0, wide=1.5, deep=0.5)
    case = lambda s, a_, xyz: {**(d := planks(3.4, 21, along="x")(xyz[..., 0], xyz[..., 2], 9.0, True)), "tint": 0.5 * d["tint"]}  # noqa: E731
    out = [stock(33.0, -15.0, look="black wood"), bow, *string(a, b, 10.0, y=-2.2), lashing(30.0, 2.3, 2.3, 2.4), *lock(0.8, nock=5.0), stirrup(33.4, 3.0),
           # THE CASE that lets one bolt after the other fall into the groove, and the lever that draws
           bar("case", "wood", [(0, -5.6, 8.6), (0, -5.6, 26.6)], 2.0, 3.9, power=9, sides=16, every=4.0, ends=(0.25, 0.25), curve=False, detail=case)]
    out += [bar(f"hoop {z}", "iron", [(0, -5.6, z - 0.9), (0, -5.6, z + 0.9)], 2.25, 4.15, power=9, sides=16, every=2.0, ends=(0.2, 0.2), curve=False, detail=dented) for z in (10.6, 17.6, 24.6)]
    out += [bar(f"lever {s}", "iron", [(s * 2.6, 0.2, 13.0), (s * 3.0, -2.5, 6.0), (s * 2.9, -8.4, -1.6), (s * 1.6, -10.0, -5.6)], 0.55, 0.85, power=4, sides=8, every=2.4, ends=(0.3, 0.3)) for s in (-1, 1)]
    out += [bar("handle", "leather", [(-2.6, -9.9, -5.6), (2.6, -9.9, -5.6)], 0.95, 0.95, sides=12, every=1.2, ends=(0.3, 0.3), curve=False, flat=(0, 1, 0)), *[turned(f"axle {s}", "iron", [(1.2, -0.5), (1.3, 0), (0.8, 0.5)], at=(s * 2.9, 0.2, 13.0), axis="x", sides=10) for s in (-1, 1)]]
    out += [part for k, x in enumerate((-0.95, 0.95)) for part in bolt(9.4, 28.8, y=-9.2, r=0.34, wing=0, name=f"spare {k}", x=x)]
    return out


def arbalest():
    f = filigree(60, 2.2, 161, size=0.8)
    bow, a, b = prod(26.5, 32.0, look="black", bend=7.0, wide=2.3, deep=0.62, tip=0.9, detail=lambda s, a_, xyz: f(s, a_, xyz) if False else {"h": 0.05 * cloud(s, 5, 3.0)})
    plate = lambda name, z0, z1, seed: bar(name, "black", [(0, 0.1, z0), (0, 0.1, z1)], 2.05, 2.15, power=5, sides=16, every=2.6, ends=(0.3, 0.3), curve=False, detail=filigree(z1 - z0, 3.0, seed, size=0.85))  # noqa: E731
    out = [stock(35.0, -15.0, look="black wood", wide=1.85, deep=2.05), bow, *string(a, b, 6.6, thick=0.42), *lock(0.92, nock=6.6), plate("fore plate", 13.0, 27.0, 163), plate("rear plate", -13.6, -7.0, 165),
           bar("bridle", "gold", [(0, -0.3, 29.4), (0, -0.3, 34.8)], 2.7, 2.7, power=5, sides=16, every=1.8, ends=(0.4, 0.4), curve=False, detail=fluted(14, 0.12)), stirrup(35.6, 3.8, look="iron", thick=0.62),
           *bolt(7.4, 38.0, y=-2.3, r=0.5, head="blade"), collar(27.4, 2.3, 2.4, 0.8, look="gold"), collar(12.6, 2.3, 2.4, 0.8, look="gold")]
    out += [turned(f"end {k}", "gold", [(1.0, -1.2), (1.35, -0.8), (1.2, 0.2), (0.7, 1.0), (0.001, 1.5)], at=tuple(end), sides=10) for k, end in enumerate((a, b))]
    # the rack on its side, with which such a bow is drawn
    return [*out, bar("rack", "iron", [(2.6, 0.4, -9.0), (2.6, 0.4, 14.0)], 0.6, 0.9, power=6, sides=8, every=3.0, ends=(0.2, 0.2), curve=False, detail=lambda s, a_, xyz: {"h": 0.2 * np.sign(np.sin(2 * np.pi * s / 1.2)) * (xyz[..., 0] > 2.7), "deep": 0.5 * (np.sin(2 * np.pi * s / 1.2) < 0)}),
            turned("wheel", "iron", [(2.4, -0.5), (2.5, 0), (2.4, 0.5)], at=(3.3, 0.4, -1.5), axis="x", sides=20, detail=rings_cut((1.0,)))]


def barbed_crossbow():
    bow, a, b = prod(24.6, 30.5, look="blade", bend=9.6, wide=1.7, deep=0.62)
    line = np.linspace(a, b, 2)
    out = [stock(33.0, -15.0), bow, *string(a, b, 6.6), *lock(0.86, nock=6.6), lashing(30.5, 2.4, 2.35, 2.5), *bolt(7.4, 36.4, r=0.5, wing=1.3)]
    for s in (-1, 1):                                                 # the bow's back grows thorns, and its ends are hooks
        for k, x in enumerate((6.0, 10.0, 14.0, 18.0)):
            z = 30.5 - 9.6 * (x / 24.6) ** 1.9
            out.append(spike(f"thorn {k}{s}", "blade", [(s * x, -0.4, z + 0.3), (s * (x + 0.8), -0.4, z + 2.4), (s * (x + 2.6), -0.4, z + 4.2 - 0.25 * k)], 0.75, flat=0.7, sides=8))
        end = line[0] if s < 0 else line[1]
        out.append(spike(f"hook {s}", "blade", [tuple(end), tuple(end + np.array((s * 1.6, 0, 1.4))), tuple(end + np.array((s * 1.7, 0, 5.4)))], 0.95, flat=0.7, sides=10))
        out += [spike(f"barb {k}{s}", "blade", [(s * 0.4, -1.75, z), (s * 1.6, -1.75, z - 1.0), (s * 2.3, -1.75, z - 3.0)], 0.42, flat=0.6, sides=8, every=0.8) for k, z in enumerate((34.6, 32.0))]
        out.append(spike(f"tusk {s}", "iron", [(s * 1.2, 0.2, 32.6), (s * 3.4, 0.2, 34.6), (s * 3.0, 0.2, 39.0)], 0.9, flat=0.8, sides=10))
    return [*out, *langs(17.0, 28.0)]


def langs(low, high, wide=0.9, x=1.75, look="iron"):
    """Straps of iron along both sides of a stock."""
    return [bar(f"side strap {s}", look, [(s * x, 0.1, low), (s * x, 0.1, high)], 0.32, wide, power=4, sides=8, every=3.0, ends=(0.4, 0.2), curve=False, detail=lambda s_, a_, xyz: {"h": 0.2 * smooth(0.5, 0.35, np.hypot(((s_ % 5.0) - 2.5), a_))}) for s in (-1, 1)]


def trappers_crossbow():
    row = signs(20, 1.5, 47, tall=2.3, gap=0.8, stroke=0.13)
    # THE BOW IS TWO HORNS bound to an iron middle; the signs are let into the stock's upper side beside the groove
    def cut_in(s, a_, xyz):
        x, z = xyz[..., 0], xyz[..., 2]
        side = np.abs(x) > 1.2
        h, gold, ground = stamp(row, xyz[..., 1], z, 0.1, 10.0)
        return {"h": h * side + 0.05 * np.minimum(0, cloud(s + 3 * a_, 5, 2.0)), "gold": gold * side, "deep": ground * side, "tint": 0.3 * cloud(s, 8, 8.0)}
    bow, a, b = prod(26.5, 30.0, look="horn", bend=11.0, wide=1.9, deep=0.95, tip=0.5, recurve=3.0, detail=horn_rings)
    out = [stock(33.0, -15.0, look="black wood:silver", wide=1.8, detail=cut_in), bow, *string(a, b, 6.6), *lock(0.86, nock=6.6), lashing(30.0, 3.2, 2.5, 2.6, look="linen", pitch=0.7), *bolt(7.4, 35.4)]
    out += [lashing(0, 0, 1, 1).moved() for _ in ()]
    # a trap's jaw before the bow in place of a stirrup, half open
    t = np.radians(np.linspace(-8, 188, 13))
    jaw = [(5.4 * math.cos(q), 0, 34.2 + 5.0 * math.sin(q)) for q in t]
    out.append(bar("jaw", "iron", jaw, 0.55, 0.9, power=4, sides=8, every=1.4, ends=(0.2, 0.2)))
    for k, q in enumerate(np.radians((14, 40, 65, 90, 115, 140, 166))):
        at, inward = np.array((5.4 * math.cos(q), 0, 34.2 + 5.0 * math.sin(q))), np.array((-math.cos(q), 0, -math.sin(q)))
        out.append(spike(f"tooth {k}", "iron", [at, at + inward * 1.0, at + inward * 2.2], 0.6, flat=0.8, sides=8, every=0.8))
    return [*out, bar("pouch", "leather", [(0.2, 4.4, 9.0), (0.2, 4.8, 13.0), (0.2, 4.4, 17.0)], [(0, 1.2), (0.4, 2.0), (1, 1.3)], [(0, 1.0), (0.4, 1.8), (1, 1.1)], sides=12, every=1.6, ends=(0.6, 0.6), detail=lambda s, a_, xyz: {"h": 0.14 * cloud(s + a_, 4, 1.6)}), collar(-12.4, 1.9, 2.8, 1.2, look="silver").moved(by=(0, 2.0, 0))]


def great_stock(front=78.0, back=-34.0, **more):
    return stock(front, back, wide=3.0, deep=3.4, drop=2.2, **more)


def second_grip(z=30.0, look="leather", wide=3.35, deep=3.75):
    """Where the left hand lies, under the stock."""
    return grip("fore grip", look, z - 9, z + 9, wide, deep, pitch=2.6, seed=121, power=3.6, every=2.4)


def two_handed_crossbow():
    bow, a, b = prod(62.5, 74.0, look="wood", bend=19.0, wide=3.6, deep=0.75, tip=1.2)
    return [great_stock(), bow, *string(a, b, 13.0, thick=0.62, y=-3.6), *lock(1.55, nock=13.0), lashing(74.0, 5.2, 4.3, 4.6, pitch=1.4), stirrup(80.0, 6.4, thick=0.85), second_grip(), *bolt(14.4, 82.0, y=-3.3, r=0.85, wing=2.2), *langs(46, 68, wide=1.7, x=3.1),
            butt(-33.0, 3.5, 5.4, long=4.4).moved(by=(0, 3.4, 0))]


def windlass_crossbow():
    bow, a, b = prod(62.5, 74.0, look="blade", bend=17.0, wide=2.9, deep=0.7, tip=1.1)
    out = [great_stock(), bow, *string(a, b, 13.0, thick=0.62, y=-3.6), *lock(1.55, nock=13.0), lashing(74.0, 4.6, 4.2, 4.4, pitch=1.4), stirrup(79.6, 6.0, thick=0.85), second_grip(), *bolt(14.4, 82.0, y=-3.3, r=0.85, wing=2.2)]
    # THE WINDLASS at the shoulder: a drum across the stock, two cranks that stand opposite each other, ropes over two wheels to the string
    out += [turned("drum", "wood", [(2.0, -7.4), (2.9, -7.0), (2.9, -6.2), (2.0, -5.6), (2.0, 5.6), (2.9, 6.2), (2.9, 7.0), (2.0, 7.4)], at=(0, -1.0, -28.0), axis="x", sides=18, detail=lambda s, a_, xyz: grip_cord(0.9)(s, a_, xyz) if False else {"h": 0.14 * np.abs(np.sin(np.pi * xyz[..., 0] / 0.9)) * (np.abs(xyz[..., 0]) < 5.4), "deep": 0.6 * (np.abs(np.sin(np.pi * xyz[..., 0] / 0.9)) < 0.3) * (np.abs(xyz[..., 0]) < 5.4)}),
            bar("cheeks", "iron", [(0, 0.4, -32.5), (0, 0.4, -23.5)], 4.6, 4.6, power=6, sides=16, every=2.4, ends=(0.4, 0.4), curve=False, detail=dented)]
    for s in (-1, 1):
        out += [bar(f"crank {s}", "iron", [(s * 7.0, -1.0, -28.0), (s * 9.4, -1.0, -28.0), (s * 10.0, -1.0 - s * 4.5, -28.0 + s * 8.0), (s * 10.0, -1.0 - s * 5.5, -28.0 + s * 10.0)], 0.75, 0.75, power=4, sides=8, every=2.2, ends=(0.2, 0.3), curve=False),
                bar(f"crank handle {s}", "wood", [(s * 9.4, -1.0 - s * 5.4, -28.0 + s * 9.8), (s * 17.5, -1.0 - s * 5.4, -28.0 + s * 9.8)], [(0, 1.0), (0.3, 1.45), (0.8, 1.3), (1, 1.0)], [(0, 1.0), (0.3, 1.45), (0.8, 1.3), (1, 1.0)], sides=12, every=2.0, ends=(0.4, 0.5), curve=False),
                *[bar(f"rope {s}{k}", "linen", [(s * x0, -3.0, -28.0), (s * 4.6, -4.4, 8.0)], 0.42, 0.42, sides=6, every=8.0, ends=(0.2, 0.2), curve=False, detail=grip_cord(0.6)) for k, x0 in enumerate((3.2, 5.0))],
                turned(f"wheel {s}", "iron", [(2.3, -0.8), (1.8, 0), (2.3, 0.8)], at=(s * 4.6, -4.2, 8.8), axis="y", sides=16)]
    return [*out, bar("hook bar", "iron", [(-5.6, -4.3, 10.6), (5.6, -4.3, 10.6)], 0.8, 0.9, power=4, sides=8, every=2.4, ends=(0.4, 0.4), curve=False, flat=(0, 1, 0))]


def siege_crossbow():
    bow, a, b = prod(62.5, 73.0, look="wood", bend=17.0, wide=4.6, deep=0.95, tip=1.9)
    out = [great_stock(look="black wood"), bow, *string(a, b, 13.0, thick=0.85, y=-4.0), *lock(1.7, nock=13.0), second_grip(z=28), *langs(38, 66, wide=2.4, x=3.2)]
    x = np.linspace(-1, 1, 25)
    for k, share in enumerate((-0.84, -0.62, -0.4, 0.4, 0.62, 0.84)):       # bands of iron round the bow
        at = np.array((62.5 * share, -0.4, 73.0 - 17.0 * abs(share) ** 1.9))
        way = np.array((1.0, 0, -17.0 * 1.9 * abs(share) ** 0.9 * np.sign(share) / 62.5))
        size = np.interp(abs(share), (0, 0.2, 0.6, 1), (4.6, 4.6, 3.6, 1.9)) + 0.5
        out.append(bar(f"hoop {k}", "iron", [(0, 0, -1.6), (0, 0, 1.6)], size * 0.98, size, power=3, sides=14, every=1.8, ends=(0.3, 0.3), curve=False, detail=dented).moved(by=at, turn=facing(way)))
    assert len(x)
    # A HEAD AS BROAD AS TWO HANDS on a bolt like a stake: it is made to break a gate
    out += [bar("bolt", "wood", [(0, -4.0, 15.0), (0, -4.0, 78.0)], 1.45, 1.4, sides=12, every=8.0, ends=(0.3, 0), curve=False), *[bar(f"fin {s}", "iron", [(s * 1.0, -4.0, 17.0), (s * 4.6, -4.0, 18.4), (s * 4.4, -4.0, 26.0), (s * 1.0, -4.0, 32.0)], 0.7, 0.26, power=4, sides=8, every=3.0, ends=(0.1, 0.1)) for s in (-1, 1)],
            bar("bolt head", "blade", [(0, -4.0, 72.0), (0, -4.0, 78.0), (0, -4.0, 84.0), (0, -4.0, 92.0)], [(0, 1.8), (0.28, 2.4), (0.45, 5.2), (0.6, 4.2), (1, 0.05)], [(0, 1.8), (0.28, 2.2), (0.6, 1.4), (1, 0.05)], power=1.6, sides=12, every=1.8, ends=(0, 0.2), curve=False),
            bar("cradle", "iron", [(0, -0.6, 66.0), (0, -0.6, 79.5)], 4.7, 5.0, power=6, sides=18, every=2.6, ends=(0.5, 0.5), curve=False, detail=lambda s, a_, xyz: {**dented(s, a_, xyz), "h": dented(s, a_, xyz)["h"] + 0.4 * smooth(0.8, 0.55, np.hypot(((s % 6.7) - 3.3), (np.abs(a_) % 7.0) - 3.5))}),
            *rivets([(x_, z) for x_ in (-2.6, 2.6) for z in (68.5, 77.0)], lambda x_, z: -5.4 + 0 * x_, r=0.9), butt(-33.0, 3.6, 5.6, long=5.0).moved(by=(0, 3.4, 0))]
    return out


def rampart_crossbow():
    bow, a, b = prod(62.5, 74.0, look="iron", bend=15.0, wide=3.3, deep=0.72, tip=1.3, recurve=4.0)
    out = [great_stock(look="black wood"), bow, *string(a, b, 13.0, thick=0.7, y=-3.7), *lock(1.55, nock=13.0), second_grip(z=26), *bolt(14.4, 88.0, y=-3.4, r=0.9, wing=2.0),
           bar("sheath", "iron", [(0, 0, 40.0), (0, 0, 80.0)], [(0, 3.4), (0.8, 3.5), (1, 4.2)], [(0, 3.7), (0.8, 3.8), (1, 4.2)], power=5, sides=16, every=4.0, ends=(0.4, 0.4), curve=False, detail=rings_cut((2.0, 12.0, 25.0, 38.0)))]
    # TWO SMALL SHIELDS OF IRON stand on the bow before the shooter's hands, and a hook under the stock holds it on a battlement
    for s in (-1, 1):
        line = [(s * 6.2, 58.0), (s * 7.0, 76.0), (s * 15.0, 80.0), (s * 23.5, 75.0), (s * 22.0, 62.0), (s * 14.5, 52.0)]
        line = line if s > 0 else line[::-1]
        flat = lambda x, z: -3.2 + 0.018 * (np.abs(x) - 14.5) ** 2 + 0 * z  # noqa: E731
        plate = board(f"plate {s}", "iron", line, flat, thick=0.7, middle=(s * 14.5, 67.0), around=34, seams=3, every=3.0, detail=lambda x, z, edge, front: {"h": 0.16 * smooth(1.4, 1.0, edge) + 0.1 * np.minimum(0, cloud(x + 3 * z, 7, 2.0)) - 0.3 * smooth(0.5, 0.3, np.abs(z - 67)) * smooth(4.5, 4.0, np.abs(np.abs(x) - 14.5)), "deep": smooth(0.5, 0.35, np.abs(z - 67)) * smooth(4.5, 4.0, np.abs(np.abs(x) - 14.5))})
        out += [plate, *rivets([(s * 9.0, 73.5), (s * 20.4, 72.5), (s * 14.5, 56.0)], flat, r=0.9)]
    return [*out, bar("wall hook", "iron", [(0, 2.8, 52.0), (0, 8.0, 51.0), (0, 12.5, 47.0), (0, 13.6, 41.5)], [(0, 1.8), (0.6, 1.4), (1, 0.5)], [(0, 1.8), (0.6, 1.3), (1, 0.5)], power=4, sides=12, every=2.2, ends=(0, 0.4)), butt(-33.0, 3.5, 5.4, long=4.4).moved(by=(0, 3.4, 0))]


def wallbow():
    f = orn.band(60.0, 2.6, 171, axis=True, fill=0.55, point=16.0)

    def chased(s, a_, xyz):
        """Gold along the bow's upper side, from its middle to where it gets thin."""
        up = xyz[..., 1] < -0.4
        h, gold, ground = stamp(f, np.abs(xyz[..., 2] - (74.0 - 17.0 * (np.abs(xyz[..., 0]) / 62.5) ** 1.9)) * 1.0, np.abs(xyz[..., 0]) - 6.0, turn=True)
        return {"h": h * up, "gold": gold * up, "deep": ground * up}
    bow, a, b = prod(62.5, 74.0, look="black", bend=17.0, wide=3.0, deep=0.95, tip=1.3, detail=chased)
    plate = lambda name, z0, z1, seed: bar(name, "black", [(0, 0.1, z0), (0, 0.1, z1)], 3.45, 3.85, power=5, sides=16, every=4.0, ends=(0.4, 0.4), curve=False, detail=filigree(z1 - z0, 5.0, seed))  # noqa: E731
    out = [great_stock(look="black wood"), bow, *string(a, b, 13.0, thick=0.62, y=-3.7), *lock(1.55, nock=13.0), second_grip(z=30, look="red leather"), plate("fore plate", 42.0, 66.0, 173), plate("rear plate", -26.0, -10.0, 175), *bolt(14.4, 84.0, y=-3.5, r=0.85, wing=2.2),
           *[bar(f"cord {z}", "gold", [(0, 0.1, z - 0.7), (0, 0.1, z + 0.7)], 3.75, 4.15, power=5, sides=16, every=1.0, ends=(0.4, 0.4), curve=False, detail=lambda s, a_, xyz: {"h": 0.12 * np.sin(2 * np.pi * (s / 1.1 + a_ / 1.4))}) for z in (41.4, 66.4, -9.4, 19.6)],
           bar("bridle", "gold", [(0, -0.4, 68.0), (0, -0.4, 79.4)], [(0, 4.2), (0.5, 4.6), (1, 4.0)], [(0, 4.4), (0.5, 4.8), (1, 4.2)], power=4, sides=18, every=2.2, ends=(0.5, 0.5), curve=False, detail=fluted(16, 0.2))]
    # A BEAST'S HEAD looks over the bow, and its horns are two more points of the outline
    out += [part.moved(by=(0, -1.6, 0)) for part in skull(0, 75.5, 3.4, 3.3, look="gold")]
    out += [turned(f"end {k}", "gold", [(1.6, -2.0), (2.1, -1.2), (1.9, 0.4), (1.1, 1.8), (0.001, 2.8)], at=tuple(end), sides=12) for k, end in enumerate((a, b))]
    return [*out, stirrup(80.0, 6.0, look="iron", thick=0.85), butt(-33.0, 3.5, 5.4, look="gold", long=4.4).moved(by=(0, 3.4, 0))]


RECIPES = {**HELD_CLOSE,
           "Weapon_Staff": (staff, 1024), "Weapon_Staff_Crook": (crook, 1024), "Weapon_Staff_Censer_Staff": (censer_staff, 1024), "Weapon_Staff_Crosier": (crosier, 1024), "Weapon_Staff_Runestaff": (runestaff, 1024),
           "Weapon_Wand": (wand, 512), "Weapon_Wand_Bone_Wand": (bone_wand, 512), "Weapon_Wand_Focus_Wand": (focus_wand, 512), "Weapon_Wand_Ember_Wand": (ember_wand, 512), "Weapon_Wand_Siphon_Wand": (siphon_wand, 512),
           "Weapon_Shield": (shield, 1024), "Weapon_Shield_Tower_Shield": (tower_shield, 1024), "Weapon_Shield_Buckler": (buckler, 1024), "Weapon_Shield_Spiked_Shield": (spiked_shield, 1024), "Weapon_Shield_Kite_Shield": (kite_shield, 1024),
           "Weapon_Crossbow": (crossbow, 1024), "Weapon_Crossbow_Repeater": (repeater, 1024), "Weapon_Crossbow_Arbalest": (arbalest, 1024), "Weapon_Crossbow_Barbed_Crossbow": (barbed_crossbow, 1024), "Weapon_Crossbow_Trappers_Crossbow": (trappers_crossbow, 1024),
           "Weapon_Two_Handed_Crossbow": (two_handed_crossbow, 1024), "Weapon_Two_Handed_Crossbow_Windlass_Crossbow": (windlass_crossbow, 1024), "Weapon_Two_Handed_Crossbow_Siege_Crossbow": (siege_crossbow, 1024),
           "Weapon_Two_Handed_Crossbow_Rampart_Crossbow": (rampart_crossbow, 1024), "Weapon_Two_Handed_Crossbow_Wallbow": (wallbow, 1024)}
