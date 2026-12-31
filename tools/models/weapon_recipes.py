"""The recipes of the player's weapons: which parts of `weapon_kit.py` make each base of `game/Data/ItemBases.csv`, with their measures in cm.

Every weapon is our own drawing. Real pieces were looked at for what makes each kind known (a falchion's hollow back, a claymore's
sloping arms with four-leaf rings, the hooks over a two-handed sword's guard); none is copied, and none comes from another game.
`RECIPES[row name]` answers the list of parts. Of the five of a type two are plain, two have worked parts and one is rich in gold.
"""

from __future__ import annotations

import math

import numpy as np
import ornament as orn
import weapon_kit as wk
from weapon_kit import bar, blade, cloud, grip, ring, smooth, stamp, turned


# drawings that several weapons use -----------------------------------------------------------------------------------


def signs(long, wide, seed, tall=2.3, gap=0.75, stroke=0.12):
    """A row of signs of our own along a blade, cut and filled with metal: a stave that carries rings, moons, dots and twigs. No real alphabet,
    and none of the old northern ones, some of which are signs of hatred today."""
    f = orn.Field(wide, long, 0.025)
    rng = np.random.default_rng(seed)
    y, middle, half = 0.3, wide / 2, wide / 2 - stroke - 0.05
    while y + tall < long:
        def arc(at, r, low, high):
            t = np.radians(np.linspace(low, high, 15))
            return np.stack((at[0] + r * np.cos(t), at[1] + r * np.sin(t)), 1)
        lines, r = [[(middle, y), (middle, y + tall)]], 0.62 * half
        top, foot = rng.permutation(5)[:2]
        for what, end, way in ((top, y + tall, 1), (foot, y, -1)):
            if what == 0:                                             # a ring at its end
                lines[0] = [(middle, y + (2 * r if way < 0 else 0)), (middle, y + tall - (2 * r if way > 0 else 0))] if len(lines) == 1 else lines[0]
                lines.append(arc((middle, end - way * r), r, 0, 360))
            elif what == 1:                                           # a moon that opens outward
                lines.append(arc((middle, end), half, 180 if way > 0 else 0, 360 if way > 0 else 180))
            elif what == 2:                                           # a bar across it
                lines.append([(middle - half, end - way * 0.3 * tall), (middle + half, end - way * 0.3 * tall)])
            elif what == 3:                                           # one twig, bent down
                side = rng.choice((-1, 1))
                lines.append([(middle, end - way * 0.12 * tall), (middle + side * half, end - way * 0.12 * tall), (middle + side * half, end - way * 0.36 * tall)])
            else:                                                     # two dots beside it
                lines += [arc((middle + side * half * 0.75, end - way * 0.2 * tall), 0.02, 0, 180) for side in (-1, 1)]
        for line in lines:
            orn.cut(f, line, 3.4 * stroke, 0.5)
        for line in lines:
            orn.wire(f, line, stroke, 0.12)
        y += tall + gap
    f.ground = np.where((f.h < -0.05) & (f.gold < 0.5), 0.8, 0.0).astype(np.float32)
    f.h = np.where(f.gold > 0.5, np.maximum(f.h, -0.05), f.h).astype(np.float32)
    return f


def inlaid(field, middle=0.0, start=0.0, size=1.0, sides=(True, False)):
    """The `detail` of a blade that carries a drawing on its flats."""
    def detail(x, z, front):
        if front not in sides:
            return {}
        h, gold, ground = stamp(field, x if front else -x, z, middle, start, size=size)
        return {"h": h, "gold": gold, "deep": ground}
    return detail


BOTH = (True, False)


def filigree(long, wide, seed, size=1.0, start=0.0, both=True, more=None):
    """The `detail` of a bar or a turned piece: grown gold scrolls along the middle of its front (and back), on a sunk black ground."""
    f = orn.band(long / size, wide / 2 / size, seed, axis=True, fill=0.55)

    def detail(s, a, xyz):
        a = np.broadcast_to(a, xyz.shape[:2])
        if both:
            whole = 2 * np.abs(a).max(axis=1, keepdims=True)
            a = np.minimum(np.abs(a), np.abs(whole / 2 - np.abs(a)))
        h, gold, ground = stamp(f, np.abs(a), np.broadcast_to(s, a.shape), start=start, turn=True, size=size)
        out = {"h": h, "gold": gold, "deep": ground}
        for key, value in (more(s, a, xyz) if more else {}).items():
            out[key] = out[key] + value if key == "h" else np.maximum(out.get(key, 0), value)
        return out
    return detail


def rings_cut(places, wide=0.12, deep=0.05, gold=()):
    """The `detail` of lines cut round a piece at `places` (cm along it); those of `gold` are raised cords of gold."""
    def detail(s, a, xyz):
        h, dirt, bright = np.zeros(xyz.shape[:2]), np.zeros(xyz.shape[:2]), np.zeros(xyz.shape[:2])
        for at in places:
            q = np.clip(1 - np.abs(s - at) / wide, 0, 1)
            h, dirt = h - deep * q, np.maximum(dirt, 0.9 * q)
        for at in gold:
            q = np.sqrt(np.clip(1 - ((s - at) / 0.16) ** 2, 0, 1)) * (0.75 + 0.25 * np.sin(2 * np.pi * (a + 2.2 * (s - at)) / 0.34))
            h, bright = h + 0.09 * q, np.maximum(bright, (q > 0.1) * 1.0)
        return {"h": h, "deep": dirt, "gold": bright}
    return detail


def fluted(count, deep, turns=0.0, long=1.0):
    """The `detail` of flutes along a piece, `turns` of a twist over `long` cm."""
    def detail(s, a, xyz):
        share = a / np.maximum(np.ptp(a, axis=1, keepdims=True), 1e-6)
        q = np.abs(np.sin(np.pi * (count * share + count * turns * s / long)))
        return {"h": deep * (q**0.6 - 1), "deep": 0.8 * (1 - smooth(0.0, 0.45, q))}
    return detail


def wheel(z, radius, thick, look="iron", boss=0.45, detail=None, name="pommel"):
    """A round disc for a pommel, seen as a disc from the front: a raised rim, a hollow, a boss in its middle."""
    r, t = radius, thick
    return turned(name, look, [(0.001, -t - 0.12), (boss * r * 0.8, -t - 0.1), (boss * r, -t + 0.12), (0.62 * r, -t + 0.12), (0.74 * r, -t), (0.9 * r, -t * 0.72), (r, -t * 0.3),
                               (r, t * 0.3), (0.9 * r, t * 0.72), (0.74 * r, t), (0.62 * r, t - 0.12), (boss * r, t - 0.12), (boss * r * 0.8, t + 0.1), (0.001, t + 0.12)],
                  at=(0, 0, z), axis="y", sides=26, detail=detail)


def collar(z, wide, deep, high=0.55, look="iron", name="collar", detail=None):
    """A ring of metal round a grip."""
    return turned(name, look, [(1.0, -high / 2), (1.06, -high * 0.3), (1.06, high * 0.3), (1.0, high / 2)], at=(0, 0, z), squash=(wide, deep), sides=18, detail=detail)


def nut(z, r=0.55, look="iron"):
    """Where the blade's tail is riveted over at the very end."""
    return turned("nut", look, [(r, 0.0), (r * 0.95, -0.35), (r * 0.5, -0.6), (0.001, -0.66)], at=(0, 0, z), sides=10)


# swords: the tip 70 above the grip -----------------------------------------------------------------------------------


def sword():
    return [
        blade("blade", "blade", 6.2, 70, [(6, 2.55), (30, 2.3), (52, 1.85), (63, 1.3), (70, 0)], [(6, 2.55), (30, 2.3), (52, 1.85), (63, 1.3), (70, 0)], [(6, 0.30), (50, 0.24), (70, 0.12)],
              bevel=([(6, 1.75), (50, 1.4), (70, 1.0)],) * 2, grooves=[(0, [(6, 0.62), (50, 0.42)], 0.13, 6, 49)], nicks=1.3, seed=11),
        bar("guard", "iron", [(-9.6, 0, 7.3), (-5, 0, 6.6), (0, 0, 6.4), (5, 0, 6.6), (9.6, 0, 7.3)], [(0, 0.92), (0.12, 0.72), (0.42, 0.62), (0.5, 0.95), (0.58, 0.62), (0.88, 0.72), (1, 0.92)],
            [(0, 0.72), (0.4, 0.62), (0.5, 0.98), (0.6, 0.62), (1, 0.72)], power=5, ends=(0.14, 0.14), every=1.5, sides=16),
        grip("grip", "leather", -5.6, 5.7, [(-5.6, 1.15), (-1, 1.5), (3, 1.42), (5.7, 1.35)], [(-5.6, 0.98), (-1, 1.2), (5.7, 1.08)], pitch=2.0, seed=5),
        collar(-5.4, 1.3, 1.12), collar(5.2, 1.5, 1.22, 0.5),
        wheel(-8.35, 2.75, 1.05), nut(-11.05),
    ]


def broadsword():
    parts = [
        blade("blade", "blade", 6.5, 70, [(6, 3.55), (40, 3.35), (58, 3.05), (66, 2.0), (70, 0)], [(6, 3.55), (40, 3.35), (58, 3.05), (66, 2.0), (70, 0)], [(6, 0.31), (60, 0.23), (70, 0.12)], bevel=(1.25, 1.25),
              grooves=[(0, 0.42, 0.12, 6, 56), (-1.25, 0.36, 0.11, 6, 44), (1.25, 0.36, 0.11, 6, 44)], nicks=1.2, seed=21),
        turned("plate", "iron", [(3.0, -0.28), (3.6, -0.32), (3.9, 0.0), (3.55, 0.3), (1.2, 0.42)], at=(0.5, 0, 6.3), squash=(1.28, 1.05), sides=22, detail=rings_cut((1.9, 5.6))),
        grip("grip", "black wood", -5.4, 6.0, [(-5.4, 1.15), (0, 1.5), (6, 1.3)], [(-5.4, 1.0), (0, 1.22), (6, 1.08)], wound="wire", pitch=0.36),
        turned("pommel", "iron", [(1.25, 0.6), (1.6, 0.2), (2.55, -0.9), (2.7, -1.5), (2.2, -2.4), (1.1, -2.95), (0.6, -3.4), (0.001, -3.5)], at=(0, 0, -5.9), squash=(1.05, 0.95), sides=20, soft=True, detail=rings_cut((2.0, 3.6))),
        bar("rear arm", "iron", [(-3.4, 0, 6.3), (-6.4, 0, 6.6), (-8.0, 0, 5.4), (-8.3, 0, 4.0)], [(0, 0.55), (0.7, 0.45), (1, 0.85)], [(0, 0.42), (1, 0.62)], power=3, every=1.1, sides=10),
    ]
    around = (-86, -46, 0, 46, 86)
    for k, degrees in enumerate(around):                       # the bars from the plate round the hand to the pommel
        c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
        out = 6.2 - 1.3 * abs(s)
        parts.append(bar(f"bow {k}", "iron", [(4.0 * c + 0.5, 3.7 * s, 6.2), (out * c + 0.4, 5.0 * s, 3.4), ((out + 0.35) * c + 0.3, 5.3 * s, -0.8), (4.4 * c, 4.1 * s, -4.7), (1.9 * c, 1.8 * s, -6.7)],
                         [(0, 0.5), (0.5, 0.62), (1, 0.42)], [(0, 0.22), (1, 0.2)], power=3.2, sides=8, every=1.6, flat=(c, s, 0.01)))
    for k, z in enumerate((3.2, -2.2)):                        # two hoops across them
        a = np.radians(np.linspace(-88, 88, 15))
        out = 6.1 - 1.2 * np.abs(np.sin(a)) + (0.2 if z < 0 else 0)
        parts.append(bar(f"hoop {k}", "iron", np.stack((out * np.cos(a) + 0.4, 5.15 * np.sin(a), z + 0.7 * np.cos(4 * a)), 1), 0.36, 0.2, power=3.2, sides=8, every=1.7, flat=(0, -1, 0.01)))
    for k, side in enumerate((-1, 1)):                         # a shield on each side, with a raised rim
        def shield(s, a, xyz):
            q = np.hypot((s - 2.6) / 2.6, a / 2.3)
            return {"h": 0.09 * np.exp(-(((q - 0.8) / 0.09) ** 2)) - 0.1 * smooth(0.36, 0.28, q), "deep": 0.95 * smooth(0.36, 0.28, q)}
        parts.append(bar(f"shield {k}", "iron", [(3.0, side * 4.75, 3.2), (3.35, side * 5.0, 0.5), (3.0, side * 4.7, -2.0)], [(0, 0.8), (0.4, 1.75), (0.7, 1.5), (1, 0.4)], 0.17, power=3, sides=12, every=0.9, flat=(-0.55, -side * 0.83, 0.0), detail=shield))
    return parts


def falchion():
    return [
        blade("blade", "blade", 6.2, 70, [(6, 1.7), (30, 1.75), (48, 1.95), (52, 1.8), (57, 0.75), (63, -0.75), (70, -2.0)], [(6, 1.9), (22, 2.2), (42, 3.4), (54, 4.75), (60, 4.95), (66, 3.95), (70, 2.0)],
              [(6, 0.36), (45, 0.24), (70, 0.12)], bevel=(0.3, [(6, 1.6), (54, 2.6), (70, 1.6)]), cut=(False, True), grooves=[(-0.85, 0.42, 0.13, 6, 46)], nicks=1.8, seed=31, extra=(50, 52, 54), bright=0.55),
        bar("guard", "iron", [(-7.6, 0, 3.4), (-7.2, 0, 5.4), (-4.6, 0, 6.5), (0, 0, 6.3), (4.6, 0, 6.1), (7.2, 0, 7.2), (7.8, 0, 9.3)], [(0, 0.8), (0.1, 0.55), (0.42, 0.6), (0.5, 0.95), (0.58, 0.6), (0.9, 0.55), (1, 0.8)],
            [(0, 0.6), (0.4, 0.6), (0.5, 1.0), (0.6, 0.6), (1, 0.6)], power=3, every=1.0, sides=12),
        grip("grip", "wood", -6.2, 5.7, [(-6.2, 1.55), (-3, 1.3), (1, 1.5), (5.7, 1.35)], [(-6.2, 1.2), (1, 1.15), (5.7, 1.0)], wound=None, power=3),
        *[turned(f"rivet {k}{side}", "iron", [(0.42, 0.0), (0.36, 0.16), (0.001, 0.24)], at=(0, side * -1.08, z), axis="y", sides=8).moved() if side > 0 else
          turned(f"rivet {k}{side}", "iron", [(0.42, 0.0), (0.36, 0.16), (0.001, 0.24)], at=(0, -1.08, z), axis="y", sides=8).moved(mirror=1) for k, z in enumerate((-3.6, 0.2, 3.8)) for side in (1, -1)],
        collar(5.3, 1.52, 1.2, 0.8),
        bar("pommel", "iron", [(-0.6, 0, -6.0), (-0.3, 0, -7.4), (0.7, 0, -8.6), (2.3, 0, -8.9)], [(0, 1.5), (0.35, 1.6), (0.7, 1.15), (1, 0.6)], [(0, 1.15), (0.5, 1.1), (1, 0.5)], power=3, ends=(0.3, 0.5), every=0.7, sides=14),
    ]


def flayer():
    teeth = np.arange(15.0, 47.0, 2.0)

    def back(z):
        z = np.asarray(z, float)
        base = wk.along([(6, 1.5), (20, 1.35), (44, 1.9), (60, 2.1), (66, 1.5), (70, 0.0)], z)
        q = ((z - teeth[0]) / 2.0) % 1.0                                # each tooth leans back to the hand: it tears on the way out
        inside = (z > teeth[0]) & (z < teeth[-1] + 2.0)
        return base + np.where(inside, 1.0 * np.where(q < 0.28, q / 0.28, (1 - (q - 0.28) / 0.72) ** 1.25), 0.0)

    rows = np.concatenate((teeth, teeth + 0.56, [teeth[-1] + 2.0]))
    return [
        blade("blade", "blade", 6.0, 70, back, [(6, 1.7), (20, 1.5), (42, 2.7), (56, 2.75), (64, 1.9), (70, 0)], [(6, 0.38), (45, 0.28), (70, 0.13)], bevel=(0.9, 1.7), centre=[(6, 0), (22, -0.8), (42, 0.2), (56, 3.2), (65, 7.2), (70, 10.4)],
              grooves=[(-0.1, [(6, 0.5), (40, 0.75), (60, 0.5)], 0.16, 9, 63)], nicks=1.6, seed=41, extra=rows, every=1.8, blood=1.0, bright=0.4),
        bar("gut hook", "blade", [(1.3, 0, 55.0), (0.3, 0, 57.8), (-0.9, 0, 60.6), (-2.9, 0, 62.4), (-4.4, 0, 60.6), (-4.4, 0, 58.0)], [(0, 1.0), (0.3, 0.95), (0.7, 0.62), (1, 0.05)], [(0, 0.24), (1, 0.09)], power=1.6, every=0.8, sides=10),
        bar("guard", "iron", [(-5.0, 0, 9.6), (-4.4, 0, 6.9), (0, 0, 5.7), (4.4, 0, 6.9), (5.4, 0, 10.4)], [(0, 0.06), (0.2, 0.55), (0.5, 1.0), (0.8, 0.55), (1, 0.06)], [(0, 0.06), (0.2, 0.45), (0.5, 1.15), (0.8, 0.45), (1, 0.06)], power=2.4, every=0.9, sides=12),
        *[bar(f"barb {k}", "iron", [(x, 0, 6.6), (1.12 * x, 0, 5.4), (1.45 * x, 0, 4.3)], [(0, 0.42), (1, 0.05)], [(0, 0.36), (1, 0.05)], every=0.8, sides=8) for k, x in enumerate((-3.4, 3.4))],
        # BONE UNDER BLACK STRAPS, seen where they have parted, and one bent horn at its end (the coordinator, 2026-12-31: no knuckles)
        grip("grip", "bone", -6.0, 5.2, [(-6, 1.12), (-3, 1.28), (0, 1.36), (5.2, 1.2)], [(-6, 0.98), (0, 1.12), (5.2, 1.0)], wound=None),
        *[bar(f"straps {k}", "strap", [(0, 0, low), (0, 0, high)], [(0, w), (0.5, w + 0.14), (1, w)], [(0, d), (0.5, d + 0.14), (1, d)], ends=(0.25, 0.25), curve=False, sides=16, every=1.0, power=2.3, detail=grip_strap(1.45, seed=20 + k), follow=0.8)
          for k, (low, high, w, d) in enumerate(((-5.9, -0.9, 1.42, 1.24), (0.1, 5.3, 1.46, 1.24)))],
        bar("binding", "iron", [(0, 0, -6.7), (0, 0, -5.5)], [(0, 1.42), (0.5, 1.56), (1, 1.42)], [(0, 1.24), (0.5, 1.38), (1, 1.24)], ends=(0.15, 0.15), curve=False, sides=16, every=0.6),
        bar("horn", "horn", [(0, 0, -6.2), (0.1, 0, -7.9), (-0.7, 0, -9.7), (-2.5, 0, -10.9), (-4.6, 0, -10.6), (-6.0, 0, -9.0)], [(0, 1.36), (0.25, 1.3), (0.6, 0.9), (1, 0.06)], [(0, 1.2), (0.25, 1.15), (0.6, 0.8), (1, 0.06)], ends=(0, 0.3), sides=14, every=0.8, detail=ribbed(), follow=0.8),
    ]


def ribbed(pitch=0.75):
    """The rings of a horn, that fade toward its tip."""
    def detail(s, a, xyz):
        q = (s / pitch + 0.10 * cloud(a, 31, 1.2)) % 1.0
        fade = 1 - smooth(4.5, 8.0, s)
        ridge = np.where(q < 0.3, smooth(0.0, 0.3, q), 1 - smooth(0.3, 1.0, q))
        return {"h": 0.13 * fade * ridge, "deep": 0.7 * fade * (1 - smooth(0.0, 0.35, ridge)), "tint": 0.5 * smooth(5.0, 9.0, s)}
    return detail


def grip_cord(pitch=0.42):
    def detail(s, a, xyz):
        turns = a / np.maximum(np.ptp(a, axis=1, keepdims=True), 1e-6)
        f = (s / pitch + turns) % 1.0
        line = np.sqrt(np.clip(1 - (2 * f - 1) ** 2, 0, 1))
        return {"h": 0.4 * pitch * line, "deep": 1 - smooth(0.05, 0.5, line), "tint": 0.5 * cloud(np.floor(s / pitch + turns), 9, 1.0)}
    return detail


def rune_sword():
    f = signs(36.0, 1.9, 77)
    lobes = [(0, 0.55), (0.12, 1.15), (0.24, 0.85), (0.34, 1.6), (0.41, 1.4), (0.5, 2.2), (0.59, 1.4), (0.66, 1.6), (0.76, 0.85), (0.88, 1.15), (1, 0.55)]

    def cuts(s, a, xyz):                                              # gold cords in the valleys between the lobes
        out = np.zeros(xyz.shape[:2])
        for at in (2.0, 3.7, 5.9, 7.6):
            out = np.maximum(out, np.sqrt(np.clip(1 - ((s - at) / 0.17) ** 2, 0, 1)))
        return {"h": 0.09 * out * (0.8 + 0.2 * np.sin(2 * np.pi * (a + 2 * s) / 0.36)), "gold": (out > 0.05) * 1.0}
    return [
        blade("blade", "blade", 6.4, 70, [(6, 2.95), (35, 2.8), (56, 2.45), (65, 1.6), (70, 0)], [(6, 2.95), (35, 2.8), (56, 2.45), (65, 1.6), (70, 0)], [(6, 0.30), (60, 0.22), (70, 0.12)], bevel=(1.5, 1.5),
              grooves=[(0, [(6, 1.3), (58, 1.0)], 0.10, 6, 60)], detail=inlaid(f, start=9.5, sides=BOTH), nicks=0.8, seed=51, columns=(0.6, -0.6)),
        bar("guard", "black", [(-5.4, 0, 6.5), (0, 0, 6.2), (5.4, 0, 6.5)], [(0, 0.85), (0.5, 1.15), (1, 0.85)], [(0, 0.95), (0.5, 1.45), (1, 0.95)], power=3.4, ends=(0.5, 0.5), every=1.1, sides=18, detail=filigree(10.9, 2.7, 5, 0.62)),
        grip("grip", "leather", -4.9, 5.2, [(-5, 1.2), (0, 1.45), (5.2, 1.3)], [(-5, 1.0), (0, 1.18), (5.2, 1.05)], pitch=1.5, seed=8),
        collar(-4.6, 1.38, 1.18, 0.7, "gold", detail=fluted(18, 0.05, 0.5, 1)), collar(4.8, 1.45, 1.2, 0.7, "gold", detail=fluted(18, 0.05, 0.5, 1)), collar(0.1, 1.55, 1.27, 0.5, "gold", detail=fluted(18, 0.05, 0.5, 1)),
        bar("pommel bar", "black", [(-4.3, 0, -5.8), (0, 0, -5.6), (4.3, 0, -5.8)], 0.72, [(0, 0.85), (0.5, 1.25), (1, 0.85)], power=3.2, every=1.2, sides=14, detail=filigree(8.7, 1.8, 9, 0.5)),
        bar("pommel lobes", "black", [(-4.0, 0, -6.7), (0, 0, -7.0), (4.0, 0, -6.7)], lobes, [(0, 0.6), (0.5, 1.2), (1, 0.6)], power=2, every=0.35, sides=14, detail=cuts),
    ]


# daggers: the tip 27 above the grip ----------------------------------------------------------------------------------


def dagger():
    return [
        blade("blade", "blade", 5.2, 27, [(5, 2.05), (12, 1.75), (20, 1.2), (27, 0)], [(5, 2.05), (12, 1.75), (20, 1.2), (27, 0)], [(5, 0.30), (20, 0.22), (27, 0.1)], bevel=([(5, 1.6), (20, 1.0), (27, 0.6)],) * 2,
              grooves=[(0, 0.34, 0.12, 5, 15)], nicks=1.0, seed=61, every=1.4, bright=0.3),
        bar("guard", "iron", [(-5.2, 0, 3.6), (-4.2, 0, 4.9), (0, 0, 5.3), (4.2, 0, 4.9), (5.2, 0, 3.6)], [(0, 0.62), (0.2, 0.42), (0.5, 0.8), (0.8, 0.42), (1, 0.62)], [(0, 0.55), (0.2, 0.42), (0.5, 0.95), (0.8, 0.42), (1, 0.55)], power=3, every=0.8, sides=12, ends=(0.4, 0.4)),
        grip("grip", "leather", -4.6, 4.7, [(-4.6, 1.0), (0, 1.32), (4.7, 1.15)], [(-4.6, 0.9), (0, 1.12), (4.7, 0.98)], pitch=1.6, seed=12),
        collar(-4.4, 1.15, 1.02, 0.4), collar(4.4, 1.28, 1.08, 0.4),
        turned("pommel", "iron", [(0.9, 0.5), (1.3, 0.1), (1.75, -0.7), (1.6, -1.5), (0.9, -2.0), (0.45, -2.1), (0.4, -2.4), (0.001, -2.5)], at=(0, 0, -4.8), squash=(1, 0.9), sides=16, soft=True),
    ]


def stiletto():
    def three(angle, z):                                              # a hollow three-edged needle
        q = np.abs((angle * 3 / (2 * np.pi)) % 1.0 - 0.5) * 2
        return 0.46 + 0.54 * q[None, :] ** 1.6 + 0 * z

    def edges(s, a, xyz):
        share = a / np.maximum(np.ptp(a, axis=1, keepdims=True), 1e-6)
        q = np.abs(((share - 0.25) * 3) % 1.0 - 0.5) * 2
        return {"cut": 0.8 * smooth(0.86, 0.97, q), "deep": 0.5 * smooth(0.35, 0.0, q)}

    beads = [(0.55, 5.0), (0.95, 4.5), (0.95, 4.1), (0.62, 3.7), (0.8, 3.4), (0.62, 3.1), (0.85, 2.4), (1.18, 0.6), (1.2, 0.0), (1.1, -1.6), (0.8, -3.2), (0.62, -3.7), (0.85, -4.0), (0.62, -4.3), (0.6, -4.7)]
    return [
        turned("needle", "blade", [(1.12, 5.6), (1.05, 8.0), (0.8, 15), (0.45, 23), (0.12, 26.7), (0.001, 27)], sides=12, lobes=three, detail=edges, round_off=0.02, sharp=30),
        turned("foot", "iron", [(0.7, 5.2), (1.25, 5.5), (1.25, 6.0), (0.95, 6.3), (1.05, 6.8), (0.8, 7.2)], sides=16),
        turned("guard", "iron", [(0.001, -4.9), (0.55, -4.75), (0.85, -4.2), (0.55, -3.6), (0.3, -3.4), (0.45, -3.1), (0.3, -2.8), (0.42, -1.2), (0.85, -0.7), (0.95, 0), (0.85, 0.7), (0.42, 1.2), (0.3, 2.8), (0.45, 3.1), (0.3, 3.4),
                                   (0.55, 3.6), (0.85, 4.2), (0.55, 4.75), (0.001, 4.9)], at=(0, 0, 5.1), axis="x", sides=14, round_off=0.05),
        turned("grip", "iron", beads, sides=18, detail=twisted(-1.6, 2.4), round_off=0.05, follow=0.6),
        turned("pommel", "iron", [(0.5, 0.4), (0.7, 0.2), (1.15, -0.4), (1.3, -1.1), (1.1, -1.8), (0.6, -2.2), (0.35, -2.5), (0.001, -2.6)], at=(0, 0, -4.9), sides=18, soft=True, detail=fluted(9, 0.06, 0.5, 3)),
    ]


def twisted(low, high):
    """Turning flutes round the swelling of a grip, between two heights."""
    def detail(s, a, xyz):
        z = xyz[..., 2]
        share = a / np.maximum(np.ptp(a, axis=1, keepdims=True), 1e-6)
        q = np.abs(np.sin(np.pi * (7 * share + 0.55 * z)))
        on = smooth(low, low + 0.4, z) * smooth(high, high - 0.4, z)
        return {"h": 0.12 * on * (q**0.7 - 0.6), "deep": 0.9 * on * (1 - smooth(0.0, 0.4, q))}
    return detail


def kris():
    def wave(z):
        z = np.asarray(z, float)
        return -0.2 + smooth(6.5, 9.5, z) * (1 - 0.35 * smooth(18, 27, z)) * 0.82 * np.sin(2 * np.pi * (z - 7.2) / 7.4) * smooth(27.0, 25.0, z) + 0.2 * smooth(24, 27, z)

    def welded(x, z, front):                                          # layers of light and dark iron, forged together
        q = np.sin(2 * np.pi * (1.9 * np.abs(x) + 0.55 * cloud(z + 0.4 * x, 3, 2.2) + 0.35 * cloud(z * 2.1 - x, 4, 1.1)))
        return {"tint": 0.75 * smooth(-0.1, 0.5, q), "h": 0.006 * q}
    rich = filigree(2.8, 4.0, 14, 0.5)
    return [
        blade("blade", "blade", 5.4, 27, [(5, 3.3), (6.4, 2.6), (8.2, 1.55), (18, 1.2), (24, 0.85), (27, 0)], [(5, 1.75), (7.5, 1.45), (18, 1.2), (24, 0.85), (27, 0)], [(5, 0.33), (20, 0.24), (27, 0.1)], bevel=(0.95, 0.95), centre=wave,
              detail=welded, nicks=0.8, seed=71, every=0.8, bright=0.22, blood=0.0),
        bar("foot", "black", [(-4.5, 0, 6.3), (-3.6, 0, 5.3), (0, 0, 4.9), (2.4, 0, 5.2)], [(0, 0.12), (0.3, 0.45), (0.65, 0.62), (1, 0.4)], [(0, 0.2), (0.4, 0.55), (0.65, 0.85), (1, 0.4)], power=3, every=0.7, sides=14, detail=filigree(7.3, 1.5, 15, 0.42)),
        turned("cup", "black", [(0.75, 4.9), (1.1, 4.6), (1.42, 3.9), (1.25, 3.2), (0.95, 2.8)], squash=(1.05, 0.95), sides=18, detail=rich),
        bar("grip", "black wood", [(0, 0, 3.3), (0.1, 0, 0.5), (-0.1, 0, -2.2), (-1.0, 0, -4.4), (-2.9, 0, -5.9)], [(0, 0.95), (0.3, 1.25), (0.62, 1.2), (0.85, 1.5), (1, 1.15)], [(0, 0.88), (0.3, 1.08), (0.85, 1.12), (1, 0.8)], power=2.2, every=0.8, sides=16,
            ends=(0, 1.0), detail=carved()),
        turned("eye", "gold", [(0.62, 0.0), (0.7, 0.12), (0.4, 0.3), (0.34, 0.2), (0.001, 0.36)], at=(-1.6, -1.08, -4.9), axis="y", sides=12),
        turned("eye back", "gold", [(0.62, 0.0), (0.7, 0.12), (0.4, 0.3), (0.34, 0.2), (0.001, 0.36)], at=(-1.6, -1.08, -4.9), axis="y", sides=12).moved(mirror=1),
        bar("beak", "gold", [(-2.6, 0, -5.7), (-3.9, 0, -5.9), (-4.7, 0, -5.0), (-4.6, 0, -4.1)], [(0, 0.95), (0.5, 0.55), (1, 0.08)], [(0, 0.72), (0.5, 0.42), (1, 0.06)], every=0.6, sides=10),
    ]


def carved():
    """Feathers cut into a grip in rows, each under the one above it."""
    def detail(s, a, xyz):
        row = s / 0.95
        shift = np.floor(row) % 2 * 0.5
        q, p = row % 1.0, (a / 0.82 + shift) % 1.0 - 0.5
        tip = np.clip(1 - np.hypot(p / 0.5, np.maximum(q - 0.45, 0) / 0.55), 0, 1)
        rib = np.exp(-((p / 0.05) ** 2))
        on = smooth(0.6, 1.4, s)
        return {"h": on * (0.11 * np.minimum(tip * 3, 1) * (0.55 + 0.45 * q) - 0.03 * rib - 0.05), "deep": on * 0.9 * smooth(0.12, 0.0, tip)}
    return detail


def dirk():
    def back(z):
        z = np.asarray(z, float)
        q = (z - 6.2) % 0.9
        return wk.along([(5, 1.55), (12, 1.45), (27, 0.15)], z) - 0.24 * ((z > 6.2) & (z < 14.3)) * smooth(0.32, 0.12, np.abs(q - 0.45))

    def knots(s, a, xyz):                                             # a plaited band cut round the swelling of the wood
        z = xyz[..., 2]
        on = smooth(-2.6, -2.2, z) * smooth(3.0, 2.6, z)
        u, v = a / 0.62, z / 0.62
        one, two = np.abs(((u + v) % 2.0) - 1.0), np.abs(((u - v) % 2.0) - 1.0)
        over = (np.floor(u) + np.floor(v)) % 2 == 0
        h = np.where(over, np.maximum(smooth(0.62, 0.3, one), 0.75 * smooth(0.62, 0.3, two)), np.maximum(smooth(0.62, 0.3, two), 0.75 * smooth(0.62, 0.3, one)))
        rim = np.exp(-(((z - 3.05) / 0.12) ** 2)) + np.exp(-(((z + 2.65) / 0.12) ** 2))
        return {"h": 0.10 * on * h - 0.07 * on - 0.08 * rim, "deep": np.maximum(on * 0.95 * smooth(0.4, 0.05, h), 0.9 * np.minimum(rim, 1))}
    return [
        blade("blade", "blade", 5.0, 27, back, [(5, 1.55), (12, 1.35), (22, 0.75), (27, 0.0)], [(5, 0.40), (20, 0.24), (27, 0.1)], bevel=(0.3, [(5, 1.7), (22, 1.0), (27, 0.4)]), cut=(False, True), grooves=[(-0.75, 0.3, 0.12, 5, 20)],
              nicks=1.0, seed=81, every=1.6, extra=np.concatenate([[k + 0.13, k + 0.45, k + 0.77] for k in np.arange(6.2, 14.3, 0.9)]), bright=0.32),
        turned("haunch", "wood", [(1.5, 5.1), (1.95, 4.7), (1.85, 3.9), (1.32, 3.1), (1.28, 2.2), (1.52, 0.2), (1.35, -1.8), (1.12, -2.8), (1.35, -3.8), (2.0, -5.3)], squash=(1.0, 0.82), sides=20, detail=knots, follow=0.0),
        turned("collar", "iron", [(1.6, 5.0), (1.62, 5.35), (1.2, 5.45)], squash=(1.0, 0.62), sides=16),
        turned("cap", "bronze", [(1.9, -5.1), (2.2, -5.25), (2.25, -5.6), (1.9, -5.85), (0.7, -6.05), (0.5, -6.5), (0.001, -6.6)], squash=(1.0, 0.85), sides=20, detail=rings_cut((3.2,))),
    ]


def athame():
    f = signs(12.0, 1.5, 93, tall=1.5, gap=0.55, stroke=0.085)

    def moon(s, a, xyz):
        return {"gold": 1.0 * (np.abs(np.abs(a) - 0.42) < 0.07) * smooth(1.5, 2.5, s) * smooth(12.5, 11.5, s), "h": -0.02 * (np.abs(np.abs(a) - 0.42) < 0.11)}
    turn = np.radians(np.linspace(-152, -28, 13))
    return [
        blade("blade", "blade:silver", 4.6, 27, [(4, 1.15), (6.5, 1.25), (13.5, 2.5), (20, 1.75), (27, 0)], [(4, 1.15), (6.5, 1.25), (13.5, 2.5), (20, 1.75), (27, 0)], [(4, 0.36), (14, 0.27), (27, 0.1)], bevel=([(4, 0.8), (13, 1.5), (27, 0.7)],) * 2,
              grooves=[(0, [(6, 0.6), (13, 0.85), (22, 0.5)], 0.08, 6, 23)], detail=inlaid(f, start=7.2, sides=BOTH), nicks=0.7, seed=91, every=1.3, bright=0.26),
        bar("moon", "black:silver", np.stack((5.4 * np.cos(turn), 0 * turn, 10.0 + 5.4 * np.sin(turn)), 1), [(0, 0.05), (0.2, 0.6), (0.5, 1.05), (0.8, 0.6), (1, 0.05)], [(0, 0.1), (0.25, 0.42), (0.5, 0.95), (0.75, 0.42), (1, 0.1)], power=2.6, every=0.7, sides=14, detail=moon),
        grip("grip", "black wood", -4.6, 4.0, [(-4.6, 0.95), (-1, 1.32), (4, 1.0)], [(-4.6, 0.85), (-1, 1.12), (4, 0.9)], wound=None),
        *[turned(f"wire {k}", "silver", [(1.0, -0.22), (1.09, -0.12), (1.02, 0.0), (1.09, 0.12), (1.0, 0.22)], at=(0, 0, z), squash=(w, d), sides=16, round_off=0.03) for k, (z, w, d) in enumerate(((-4.3, 1.0, 0.92), (-1.2, 1.31, 1.12), (3.6, 1.05, 0.95)))],
        wheel(-6.3, 1.75, 0.55, "black:silver", boss=0.5, detail=star()),
    ]


def star():
    """Rays of silver round the boss of a disc."""
    def detail(s, a, xyz):
        x, z = xyz[..., 0] - xyz[..., 0].mean(), xyz[..., 2] - xyz[..., 2].mean()
        r, angle = np.hypot(x, z), np.arctan2(z, x)
        q = np.abs(((angle * 8 / (2 * np.pi)) % 1.0) - 0.5)
        ray = (q < 0.5 * np.clip(1.45 - r, 0, 1) * 0.55) & (r > 0.75) & (r < 1.45)
        return {"gold": ray * 1.0, "h": 0.02 * ray}
    return detail


# greatswords: the tip 145 above the right hand, the left hand below it --------------------------------------------------


def long_grip(low, high, look="leather", wide=1.62, deep=1.38, middle=None, **more):
    """A grip for two hands with a ring where they meet: one part above it, one below."""
    middle = (low + high) / 2 - 2 if middle is None else middle
    return [grip("grip upper", look, middle, high, [(middle, wide * 1.04), (high, wide * 0.94)], [(middle, deep * 1.03), (high, deep * 0.94)], **more),
            grip("grip lower", look, low, middle, [(low, wide * 0.84), (middle, wide * 0.98)], [(low, deep * 0.86), (middle, deep * 0.98)], **{**more, "seed": 23})]


def greatsword():
    edge = [(24, 3.3), (27, 5.3), (32, 5.0), (90, 4.3), (125, 3.3), (138, 1.9), (145, 0)]
    return [
        blade("blade", "blade", 23.5, 145, edge, edge, [(23, 0.8), (100, 0.6), (145, 0.18)], bevel=([(24, 3.1), (110, 2.4), (145, 1.4)],) * 2, grooves=[(0, [(24, 1.4), (100, 0.8)], 0.27, 23, 104)], nicks=2.2, seed=101, every=4.0,
              extra=(24.5, 25.5, 26.5, 28), bright=0.6, long=40),
        blade("foot", "blade", 8.5, 24.6, 2.9, 2.9, 0.75, bevel=(0.3, 0.3), cut=(False, False), nicks=0, every=6, columns=(0,)),
        bar("foot leather", "leather", [(0, 0, 9.4), (0, 0, 24.3)], [(0, 3.4), (1, 3.35)], [(0, 1.15), (1, 1.08)], power=4.5, ends=(0, 0), curve=False, sides=16, every=2.0, detail=grip_strap(2.7)),
        bar("guard", "iron", [(-16.5, 0, 9.0), (-8, 0, 8.4), (0, 0, 8.2), (8, 0, 8.4), (16.5, 0, 9.0)], [(0, 1.8), (0.06, 1.4), (0.4, 1.25), (0.46, 1.8), (0.54, 1.8), (0.6, 1.25), (0.94, 1.4), (1, 1.8)],
            [(0, 1.05), (0.4, 0.95), (0.46, 1.6), (0.54, 1.6), (0.6, 0.95), (1, 1.05)], power=5, ends=(0.2, 0.2), every=2.2, sides=16),
        *long_grip(-24, 7.2, pitch=2.5, seed=15),
        collar(-9.4, 1.95, 1.65, 0.8), collar(-23.6, 1.62, 1.42, 0.8), collar(6.8, 1.8, 1.55, 0.8),
        turned("pommel", "iron", [(1.3, 0.4), (1.7, 0.0), (2.0, -0.8), (2.9, -3.4), (3.05, -4.6), (2.5, -5.8), (1.3, -6.4), (0.7, -6.6), (0.6, -7.1), (0.001, -7.2)], at=(0, 0, -24.2), squash=(1, 0.86), sides=20, lobes=faceted(8)),
    ]


def grip_strap(pitch, seed=6):
    """A strap wound over a flat piece."""
    def detail(s, a, xyz):
        turns = a / np.maximum(np.ptp(a, axis=1, keepdims=True), 1e-6)
        q = (s / pitch + turns) % 1.0
        return {"h": 0.09 * q**1.6 - 0.07 * (1 - smooth(0.0, 0.06, q)), "deep": 0.9 * (1 - smooth(0.0, 0.08, q)), "tint": 0.3 * cloud(np.floor(s / pitch + turns), seed, 1.0) + 0.3 * smooth(0.4, 1.0, q)}
    return detail


def faceted(count):
    """Flat faces round a turned piece."""
    def lobes(angle, z):
        q = (angle * count / (2 * np.pi)) % 1.0 - 0.5
        return (math.cos(math.pi / count) / np.cos(2 * np.pi * q / count))[None, :] + 0 * z
    return lobes


def claymore():
    edge = [(8, 4.6), (60, 4.2), (110, 3.5), (134, 2.4), (145, 0)]
    parts = [
        blade("blade", "blade", 9.0, 145, edge, edge, [(8, 0.75), (100, 0.55), (145, 0.18)], bevel=([(8, 3.0), (110, 2.4), (145, 1.4)],) * 2, grooves=[(0, [(8, 1.15), (60, 0.75)], 0.24, 8, 62)], nicks=1.8, seed=111, every=4.5, bright=0.55, long=40),
        bar("tongue", "iron", [(0, 0, 7.5), (0, 0, 12.0), (0, 0, 18.5)], [(0, 1.9), (0.3, 1.6), (0.75, 0.95), (1, 0.2)], [(0, 1.5), (0.4, 0.95), (1, 0.55)], power=2.2, ends=(0, 0.6), every=1.4, sides=14, detail=chevrons()),
        *long_grip(-23, 7.0, look="leather", wide=1.6, deep=1.36, pitch=1.7, seed=18),
        collar(-9.6, 1.92, 1.62, 1.0, "bronze", detail=fluted(20, 0.05, 0.6, 1)), collar(-22.6, 1.6, 1.4, 0.9, "bronze"), collar(6.6, 1.85, 1.6, 1.0, "bronze"),
        wheel(-26.2, 3.35, 1.45, boss=0.5, detail=notched()), nut(-29.5, 0.75),
    ]
    for side in (-1, 1):
        a, b = np.array((side * 1.0, 0, 7.6)), np.array((side * 14.6, 0, 17.0))
        parts.append(bar(f"arm {side}", "iron", [a, a + (b - a) * 0.33 + (0, 0, -0.35), a + (b - a) * 0.66 + (0, 0, -0.35), b], [(0, 1.9), (0.25, 1.4), (0.9, 1.1), (1, 1.25)], [(0, 1.5), (0.25, 1.1), (1, 0.85)], power=1.4, every=1.8, sides=12, detail=chevrons(3.6, 9.0)))
        for k in range(4):                                            # the four leaves at its end
            angle = math.radians(45 + 90 * k + side * 9)
            at = b + np.array((side * 1.35, 0, 0.95)) + 1.12 * np.array((math.cos(angle), 0, math.sin(angle)))
            parts.append(ring(f"leaf {side}{k}", "iron", at, 0.95, 0.36, squash=1.5, sides=8, count=14))
    return parts


def chevrons(low=0.8, high=8.0, every=0.95):
    """Arrow lines cut one behind the other."""
    def detail(s, a, xyz):
        q = ((s - 0.7 * np.abs(a)) / every) % 1.0
        on = smooth(low, low + 0.5, s) * smooth(high, high - 0.5, s)
        line = np.exp(-(((q - 0.5) / 0.12) ** 2)) * on
        return {"h": -0.07 * line, "deep": 0.9 * line}
    return detail


def notched(count=28):
    """Short cuts round the rim of a disc."""
    def detail(s, a, xyz):
        x, z = xyz[..., 0] - xyz[..., 0].mean(), xyz[..., 2] - xyz[..., 2].mean()
        r, angle = np.hypot(x, z), np.arctan2(z, x)
        q = np.abs(np.sin(angle * count / 2))
        on = smooth(0.74, 0.8, r / r.max())
        return {"h": -0.09 * on * (1 - smooth(0.0, 0.35, q)), "deep": 0.9 * on * (1 - smooth(0.0, 0.3, q))}
    return detail


def flamberge():
    def left(z):
        return core(z) - wave(z)

    def right(z):
        return core(z) + wave(z)

    def core(z):
        return wk.along([(26, 2.7), (31, 4.0), (90, 3.7), (128, 2.9), (140, 1.6), (145, 0)], z)

    def wave(z):
        z = np.asarray(z, float)
        return 1.35 * smooth(27, 38, z) * smooth(143, 124, z) * np.sin(2 * np.pi * (z - 28) / 10.8)
    parts = [
        blade("blade", "blade", 25.0, 145, left, right, [(25, 0.75), (100, 0.55), (145, 0.18)], bevel=(1.9, 1.9), grooves=[(0, [(25, 0.95), (110, 0.6)], 0.25, 25, 118)], nicks=1.6, seed=121, every=1.55, blood=0.75, bright=0.5, long=40),
        blade("foot", "blade", 8.5, 26.0, [(8, 2.5), (24, 2.6), (26, 2.7)], [(8, 2.5), (24, 2.6), (26, 2.7)], 0.72, bevel=(0.3, 0.3), cut=(False, False), grooves=[(0.9, 0.3, 0.12, 8, 27), (-0.9, 0.3, 0.12, 8, 27)], nicks=0, every=5),
        bar("guard", "iron", [(-15.0, 0, 5.6), (-13.6, 0, 7.6), (-8, 0, 8.6), (0, 0, 8.4), (8, 0, 8.6), (13.6, 0, 7.6), (15.0, 0, 5.6)], [(0, 1.15), (0.1, 0.8), (0.42, 0.85), (0.5, 1.5), (0.58, 0.85), (0.9, 0.8), (1, 1.15)],
            [(0, 1.0), (0.1, 0.75), (0.42, 0.8), (0.5, 1.5), (0.58, 0.8), (0.9, 0.75), (1, 1.0)], power=2.2, every=1.4, sides=14, detail=fluted(5, 0.10, 0.9, 30)),
        *long_grip(-25, 7.2, look="red leather", wide=1.6, deep=1.36, pitch=1.9, bumps=0.09, seed=25),
        collar(-10.9, 1.95, 1.65, 0.8), collar(-24.6, 1.62, 1.42, 0.8), collar(6.8, 1.85, 1.6, 0.8),
        turned("pommel", "iron", [(1.2, 0.4), (1.6, 0.0), (1.3, -0.5), (2.4, -2.0), (3.0, -3.6), (2.6, -5.2), (1.4, -6.2), (0.7, -6.5), (0.6, -7.0), (0.001, -7.1)], at=(0, 0, -25.0), sides=22, soft=True, detail=fluted(9, 0.16, 0.35, 6), follow=1.0),
    ]
    for side in (-1, 1):                                              # a ring before and behind the hand, and two small lugs over the leather-less foot
        a = np.radians(np.linspace(0, 180, 13))
        parts.append(bar(f"side ring {side}", "iron", np.stack((4.6 * np.cos(a), side * (0.8 + 4.4 * np.sin(a)), 8.5 + 1.6 * np.sin(a)), 1), 0.5, 0.5, power=2, every=1.3, sides=10, flat=(0, 0, 1), detail=fluted(4, 0.08, 1.2, 14)))
        parts.append(bar(f"lug {side}", "blade", [(side * 1.8, 0, 23.0), (side * 4.0, 0, 24.6), (side * 5.6, 0, 27.6)], [(0, 1.5), (0.5, 0.9), (1, 0.06)], [(0, 0.55), (1, 0.1)], power=1.7, every=1.0, sides=10))
    return parts


def executioners_sword():
    holes = [(0.0, 137.5, 0.72), (-1.9, 133.4, 0.72), (1.9, 133.4, 0.72)]

    def pierced(x, z, front):
        h, deep = 0 * x + 0 * z, 0 * x + 0 * z
        for at, up, r in holes:
            d = np.hypot(x - (at if front else -at) * (1 if front else -1), z - up)
            h = h - 0.6 * smooth(r, r - 0.10, d) + 0.035 * np.exp(-(((d - r - 0.16) / 0.09) ** 2))
            deep = np.maximum(deep, 1.0 * smooth(r + 0.03, r - 0.05, d))
        for at in (66.0, 67.0, 71.5):                                 # three plain lines cut across where the groove ends
            q = np.exp(-(((z - at) / 0.13) ** 2)) * (np.abs(x) < 2.6)
            h, deep = h - 0.05 * q, np.maximum(deep, 0.9 * q)
        return {"h": h, "deep": deep}
    edge = [(8, 5.0), (60, 5.3), (125, 5.9), (143, 6.0), (145, 5.7)]
    return [
        blade("blade", "blade", 8.6, 145, edge, edge, [(8, 0.75), (120, 0.52), (145, 0.44)], bevel=(3.6, 3.6), grooves=[(0, [(8, 1.5), (60, 1.0)], 0.24, 8, 63)], nicks=1.2, seed=131, every=5.0, square=True, detail=pierced, extra=(143.8,), bright=0.7, long=40),
        bar("guard", "iron", [(-11.5, 0, 8.3), (0, 0, 8.0), (11.5, 0, 8.3)], [(0, 1.7), (0.12, 1.15), (0.4, 1.15), (0.5, 1.7), (0.6, 1.15), (0.88, 1.15), (1, 1.7)], [(0, 1.3), (0.12, 0.8), (0.42, 0.85), (0.5, 1.6), (0.58, 0.85), (0.88, 0.8), (1, 1.3)], power=2.2, every=1.2, sides=14, ends=(1.0, 1.0)),
        *long_grip(-21, 6.9, look="wood", wide=1.66, deep=1.42, middle=-8.5, wound="cord", pitch=0.55, seed=35),
        collar(-8.5, 1.98, 1.7, 0.9), collar(-20.6, 1.66, 1.46, 0.8), collar(6.5, 1.85, 1.6, 0.8),
        turned("pommel", "iron", [(1.3, 0.4), (1.7, 0.0), (1.5, -0.6), (2.3, -2.2), (3.1, -4.4), (3.0, -5.6), (2.0, -6.7), (0.8, -7.0), (0.6, -7.5), (0.001, -7.6)], at=(0, 0, -21.0), sides=20, soft=True, detail=rings_cut((1.9, 7.4)), squash=(1, 0.9)),
    ]


def zweihander():
    f = orn.band(19.0 / 0.8, 1.75 / 0.8, 201, axis=True, fill=0.55, point=3.0)

    def etched(x, z, front):
        h, gold, ground = stamp(f, np.abs(x), z + 0 * x, start=11.0, turn=True, size=0.8)
        return {"h": h, "gold": gold, "deep": ground}
    edge = [(31, 2.6), (34.5, 4.9), (40, 4.7), (90, 4.2), (128, 3.3), (140, 1.8), (145, 0)]
    parts = [
        blade("blade", "blade", 30.5, 145, edge, edge, [(30, 0.8), (100, 0.58), (145, 0.18)], bevel=([(30, 2.3), (145, 1.4)],) * 2, grooves=[(1.1, 0.55, 0.23, 30, 96), (-1.1, 0.55, 0.23, 30, 96)], nicks=1.4, seed=141, every=4.2, extra=(31.5, 33, 34, 36), bright=0.55, long=40),
        blade("foot", "black", 8.6, 31.5, 2.35, 2.35, 0.66, bevel=(0.3, 0.3), cut=(False, False), nicks=0, every=6, detail=etched, columns=(0,)),
        bar("guard", "black", [(-13.2, 0, 13.0), (-14.9, 0, 11.9), (-15.0, 0, 9.6), (-12.9, 0, 8.2), (-8, 0, 7.8), (0, 0, 8.3), (8, 0, 7.8), (12.9, 0, 8.2), (15.0, 0, 9.6), (14.9, 0, 11.9), (13.2, 0, 13.0)],
            [(0, 0.35), (0.08, 0.62), (0.3, 0.95), (0.46, 1.05), (0.5, 1.7), (0.54, 1.05), (0.7, 0.95), (0.92, 0.62), (1, 0.35)], [(0, 0.45), (0.3, 0.85), (0.46, 0.95), (0.5, 1.6), (0.54, 0.95), (0.7, 0.85), (1, 0.45)], power=3, every=1.3, sides=14,
            detail=filigree(38.5, 1.75, 31, 0.6)),
        *[turned(f"curl {side}", "gold", [(0.001, -0.8), (0.55, -0.7), (0.85, 0), (0.55, 0.7), (0.001, 0.8)], at=(side * 12.7, 0, 12.4), axis="y", sides=14) for side in (-1, 1)],
        *long_grip(-29, 7.0, look="leather", wide=1.62, deep=1.38, middle=-9.0, pitch=2.1, bumps=0.08, seed=45),
        *[collar(z, w, d, 1.1, "gold", detail=fluted(22, 0.06, 0.6, 1)) for z, w, d in ((-9.0, 1.95, 1.68), (-28.4, 1.62, 1.42), (6.4, 1.85, 1.6))],
        turned("pommel", "black", [(1.3, 0.4), (1.8, 0.0), (1.5, -0.6), (2.5, -2.2), (3.15, -4.2), (2.9, -5.8), (1.7, -7.0), (0.9, -7.3), (1.1, -7.8), (0.7, -8.4), (0.001, -8.6)], at=(0, 0, -29.2), sides=22, soft=True, detail=gold_flutes(8, 0.13), follow=1.0),
    ]
    for side in (-1, 1):
        parts.append(bar(f"hook {side}", "blade", [(side * 1.4, 0, 29.0), (side * 4.2, 0, 30.4), (side * 6.9, 0, 33.4), (side * 7.6, 0, 37.4)], [(0, 2.0), (0.4, 1.35), (1, 0.06)], [(0, 0.62), (1, 0.12)], power=1.6, every=1.1, sides=12))
        a = np.radians(np.linspace(0, 180, 13))
        parts.append(bar(f"side ring {side}", "black", np.stack((5.2 * np.cos(a), side * (0.8 + 4.8 * np.sin(a)), 8.4 + 1.8 * np.sin(a)), 1), 0.55, 0.55, every=1.3, sides=10, flat=(0, 0, 1), detail=rings_cut((), gold=(2.0, 4.0, 8.0, 12.0, 14.0))))
        parts.append(turned(f"ring knob {side}", "gold", [(0.001, -0.95), (0.6, -0.8), (0.95, 0), (0.6, 0.8), (0.001, 0.95)], at=(0, side * 5.7, 10.2), sides=12))
    return parts


def gold_flutes(count, deep):
    """Flutes with a gold line in every valley."""
    base = fluted(count, deep, 0.35, 8)

    def detail(s, a, xyz):
        out = base(s, a, xyz)
        return {"h": out["h"], "gold": (out["deep"] > 0.45) * 1.0}
    return detail


#: The row of `game/Data/ItemBases.csv`, its recipe, and how large its pictures are.
RECIPES = {
    "Weapon_Sword": (sword, 1024), "Weapon_Sword_Broadsword": (broadsword, 1024), "Weapon_Sword_Falchion": (falchion, 1024), "Weapon_Sword_Flayer": (flayer, 1024), "Weapon_Sword_Rune_Sword": (rune_sword, 1024),
    "Weapon_Greatsword": (greatsword, 1024), "Weapon_Greatsword_Claymore": (claymore, 1024), "Weapon_Greatsword_Flamberge": (flamberge, 1024), "Weapon_Greatsword_Executioners_Sword": (executioners_sword, 1024),
    "Weapon_Greatsword_Zweihander": (zweihander, 1024),
    "Weapon_Dagger": (dagger, 512), "Weapon_Dagger_Stiletto": (stiletto, 512), "Weapon_Dagger_Kris": (kris, 512), "Weapon_Dagger_Dirk": (dirk, 512), "Weapon_Dagger_Athame": (athame, 512),
}
