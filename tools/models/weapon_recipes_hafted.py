"""The recipes of the weapons on a haft: axes, greataxes, warhammers, spears. `RECIPES` here holds those of `weapon_recipes.py` too.

An axe's cutting edge looks to +X. A two-handed weapon has room for the second hand below the first, down to its butt.
"""

from __future__ import annotations

import math

import numpy as np
import ornament as orn
from weapon_kit import bar, blade, cloud, grip, plate, smooth, stamp, turned
from weapon_recipes import RECIPES as BLADED
from weapon_recipes import collar, filigree, fluted, grip_cord, grip_strap, rings_cut, signs

# what several of them share -------------------------------------------------------------------------------------------


def haft(low, high, wide, deep, look="wood", bend=(0.0, 0.0, 0.0), name="haft", detail=None):
    """The wood: `bend` is how far aside (X) its butt, its middle and its top lie. Where the hand holds it, it is straight, or what is wound there would not lie on it."""
    line = [(bend[0], 0, low), (0, 0, low + 4.5), (0, 0, 8.0), (bend[1], 0, (8.0 + high) / 2), (bend[2], 0, high)] if any(bend) else [(0, 0, low), (0, 0, high)]
    return bar(name, look, line, wide, deep, power=2.2, sides=12, every=5.0, ends=(0.5, 0.5), detail=detail or worn_wood)


def worn_wood(s, a, xyz):
    """Dents, and the flats a drawknife left."""
    return {"h": 0.05 * np.minimum(0, cloud(s + 3 * a, 5, 2.4)) + 0.02 * cloud(1.1 * a + 0.05 * s, 12, 0.9), "tint": 0.35 * cloud(s, 8, 9.0)}


def socket(low, high, wide, deep, look="iron", name="socket", detail=None, x=0.0):
    """The eye of a head: the haft goes through it."""
    return bar(name, look, [(x, 0, low), (x, 0, high)], [(0, wide * 0.92), (0.15, wide), (0.85, wide), (1, wide * 0.92)], [(0, deep * 0.92), (0.15, deep), (0.85, deep), (1, deep * 0.92)],
               power=3.6, sides=18, every=1.4, ends=(0.3, 0.3), curve=False, detail=detail)


def langets(low, high, deep, look="iron", wide=0.85, rivets=2):
    """Two iron strips along the haft that keep a head from flying off, and what holds them."""
    out = []
    for side in (-1, 1):
        out.append(bar(f"strip {side}", look, [(0, side * deep, high), (0, side * deep, low)], [(0, wide), (0.8, wide), (0.92, wide * 1.15), (1, wide * 0.3)], 0.24, power=5, sides=8, every=3.0, ends=(0, 0.3), curve=False))
        for k in range(rivets):
            z = low + (high - low) * (0.12 + 0.7 * k / max(1, rivets - 1))
            knob = turned(f"rivet {side}{k}", look, [(0.36, 0.0), (0.31, 0.15), (0.001, 0.24)], at=(0, -deep - 0.2, z), axis="y", sides=8)
            out.append(knob if side < 0 else knob.moved(mirror=1))
    return out


def butt(z, wide, deep, look="iron", long=3.0):
    """An iron shoe at the lower end."""
    return turned("shoe", look, [(wide * 1.08, 0.0), (wide * 1.12, -0.4), (wide * 1.05, -long * 0.6), (wide * 0.6, -long), (0.001, -long - 0.2)], at=(0, 0, z), squash=(1, deep / wide), sides=16, detail=rings_cut((0.5,)))


def along_edge(lines=(), gold=(), blood=None, seed=1, drawn=None, dents=0.012):
    """The `detail` of a head: lines cut along its edge at so many cm from it, others filled with metal, a groove that has drunk, and `drawn(at)` more."""
    def detail(at):
        d = at["inward"]
        free = smooth(0.7, 1.3, at["rim"])
        h, deep, bright, red = dents * np.minimum(0, cloud(at["x"] + 1.7 * at["z"], seed, 1.9)) * np.maximum(0, cloud(1.7 * at["x"] - at["z"], seed + 40, 1.9)) * smooth(1.5, 3.0, d), 0 * d, 0 * d, 0 * d
        for place in lines:
            q = np.clip(1 - np.abs(d - place) / 0.13, 0, 1) * free
            h, deep = h - 0.07 * q, np.maximum(deep, 0.9 * q)
        for place in gold:
            q = np.clip(1 - np.abs(d - place) / 0.15, 0, 1) * free
            h, bright = h + 0.05 * np.sqrt(q), np.maximum(bright, (q > 0.15) * 1.0)
        if blood:
            low, high = blood
            q = smooth(low - 0.12, low + 0.12, d) * (1 - smooth(high - 0.12, high + 0.12, d)) * free
            h, deep, red = h - 0.16 * q, np.maximum(deep, 0.6 * q), q
        out = {"h": h, "deep": deep, "gold": bright, "blood": red}
        for key, value in (drawn(at) if drawn else {}).items():
            out[key] = out[key] + value if key == "h" else np.maximum(out[key], value)
        return out
    return detail


def scrolls(long, wide, seed, middle, low, inward=None, size=1.0, fill=0.55):
    """Gold scrolls on a head: a panel standing at `middle` across from `low` up, or with `inward` a band that follows the edge at that distance."""
    f = orn.band(long / size, wide / 2 / size, seed, axis=True, fill=fill)

    def drawn(at):
        if inward is None:
            x, y = np.abs(at["x"] - middle), at["z"]
        else:
            x, y = np.abs(at["inward"] - inward), at["up"]
        h, gold, ground = stamp(f, x, y, start=low, turn=True, size=size)
        return {"h": h, "gold": gold, "deep": ground}
    return drawn


def spike(name, look, points, thick, flat=0.8, ends=0.05, **more):
    """Something that tapers to a point: a claw, a tooth, a rib, a thorn."""
    return bar(name, look, points, [(0, thick), (0.35, thick * 0.86), (0.75, thick * 0.45), (1, ends)], [(0, thick * flat), (0.35, thick * flat * 0.86), (0.75, thick * flat * 0.45), (1, ends)],
               **({"ends": (0, 0.2), "sides": 10, "every": 1.0} | more))


def skull(x, z, y, size, look="bone", side=-1):
    """A horned beast's skull seen from the front, lying against the weapon: its brow up, its muzzle down. `y` is where its back lies."""
    k = size

    def face(s, a, xyz):
        u, w = (xyz[..., 0] - x) / k, (z - xyz[..., 2]) / k
        front = (xyz[..., 1] < -y) * 1.0
        eye = np.hypot((np.abs(u) - 0.62) / 0.36, (w - 0.75 + 0.35 * (np.abs(u) - 0.62)) / 0.30)
        nose = np.hypot((np.abs(u) - 0.17) / 0.13, (w - 2.25) / 0.42)
        brow = np.exp(-(((np.abs(u) - 0.6) / 0.4) ** 2) - ((w - 0.38) / 0.14) ** 2)
        hole = np.maximum(smooth(1.05, 0.7, eye), smooth(1.05, 0.6, nose)) * front
        seam = np.exp(-((u / 0.05) ** 2)) * (w < 1.9) * front
        return {"h": k * (-0.42 * hole + 0.12 * brow * front - 0.05 * seam), "deep": np.maximum(hole, 0.6 * seam)}

    out = [bar("skull", look, [(x, -y, z + 0.55 * k), (x, -y, z - 1.2 * k), (x, -y, z - 2.9 * k)], [(0, 0.75 * k), (0.12, 1.02 * k), (0.32, 1.12 * k), (0.55, 0.66 * k), (0.85, 0.5 * k), (1, 0.34 * k)],
               [(0, 0.45 * k), (0.2, 0.72 * k), (0.5, 0.6 * k), (1, 0.3 * k)], power=2.3, sides=16, every=0.42 * k, ends=(0.3 * k, 0.25 * k), detail=face, follow=0.7)]
    for h in (-1, 1):
        out.append(spike(f"skull horn {h}", "horn", [(x + h * 0.7 * k, -y - 0.1 * k, z + 0.25 * k), (x + h * 1.7 * k, -y - 0.2 * k, z + 0.8 * k), (x + h * 2.3 * k, -y - 0.1 * k, z + 1.8 * k), (x + h * 2.1 * k, -y, z + 2.7 * k)], 0.36 * k, flat=1.0, every=0.5 * k, sides=8))
    return out if side < 0 else [part.moved(mirror=1, name=part.name + " back") for part in out]


# axes: the head's top 72 above the grip -------------------------------------------------------------------------------


def axe():
    return [
        haft(-12.0, 71.0, [(0, 1.75), (0.12, 1.45), (0.5, 1.35), (1, 1.5)], [(0, 1.4), (0.12, 1.15), (0.5, 1.1), (1, 1.15)], bend=(0.8, 0.5, 0)),
        plate("head", "blade", [(1.0, 67.2), (7, 67.4), (12.5, 69.3), (15.8, 72)], [(1.0, 58.6), (6, 57.6), (10.5, 54.4), (13.6, 49.5)], [(13.6, 49.5), (17.4, 55.5), (18.6, 62), (17.8, 68), (15.8, 72)],
              thick=[(0, 1.45), (0.35, 0.8), (1, 0.42)], bevel=2.6, seed=201, nicks=1.6, detail=along_edge(lines=(3.4,), seed=3)),
        socket(57.4, 68.3, 2.05, 1.75),
        bar("poll", "iron", [(-1.2, 0, 62.9), (-3.4, 0, 62.9), (-5.2, 0, 62.9)], [(0, 3.9), (0.6, 3.4), (1, 3.7)], [(0, 1.6), (0.6, 1.45), (1, 1.7)], power=5, sides=14, every=1.2, ends=(0, 0.35)),
        *langets(45.5, 58.0, 1.2),
        grip("grip", "leather", -7.6, 7.4, 1.6, 1.3, pitch=1.9, seed=61), collar(7.6, 1.68, 1.38, 0.6, look="iron"),
    ]


def hatchet():
    return [
        haft(-12.4, 71.2, [(0, 1.9), (0.06, 1.75), (0.16, 1.2), (0.5, 1.15), (1, 1.2)], [(0, 1.25), (0.16, 0.98), (1, 0.98)], bend=(1.5, 1.1, 0)),
        plate("head", "blade", [(0.8, 70.0), (5, 70.2), (10.2, 72)], [(0.8, 63.8), (5, 63.2), (9.4, 59.6)], [(9.4, 59.6), (12.0, 65.5), (10.2, 72)], thick=[(0, 1.25), (0.4, 0.62), (1, 0.34)], bevel=1.7, seed=211, nicks=1.3, every=1.2, detail=along_edge(seed=4)),
        socket(62.8, 71.0, 1.6, 1.45),
        bar("poll", "iron", [(-1.0, 0, 67), (-3.4, 0, 67)], [(0, 2.6), (1, 2.2)], [(0, 1.3), (1, 1.3)], power=5, sides=14, every=1.0, ends=(0, 0.3), curve=False),
        bar("lashing", "strap", [(0.6, 0, 54.0), (0.2, 0, 62.4)], [(0, 1.42), (1, 1.42)], [(0, 1.2), (1, 1.2)], ends=(0.2, 0.2), curve=False, sides=14, every=1.6, power=2.2, detail=grip_strap(1.5, 22), follow=0.6),
        bar("cord", "linen", [(0, 0, -6.6), (0, 0, 7.6)], 1.42, 1.2, curve=False, ends=(0.2, 0.2), sides=14, every=1.4, power=2.2, detail=grip_cord(0.5)),
        spike("feather a", "linen", [(0.2, -1.0, 55.0), (-1.2, -1.5, 50.5), (-1.7, -1.4, 45.5)], 0.62, flat=0.3), spike("feather b", "strap", [(0.7, -1.1, 54.6), (0.1, -1.7, 49.0), (0.5, -1.5, 43.0)], 0.5, flat=0.3),
    ]


def cleaver():
    def pierced(at):
        d = np.hypot(at["x"] - 13.2, at["z"] - 68.2)
        return {"h": -0.5 * smooth(1.05, 0.95, d) + 0.05 * np.exp(-(((d - 1.25) / 0.1) ** 2)), "deep": 1.0 * smooth(1.08, 0.95, d)}

    return [
        haft(-12.0, 71.5, [(0, 1.7), (0.12, 1.4), (1, 1.5)], [(0, 1.35), (0.12, 1.1), (1, 1.15)], look="black wood"),
        plate("head", "blade", [(1.0, 70.6), (8, 71.2), (16.4, 72)], [(1.0, 49.5), (7, 47.6), (15.0, 44.6)], [(15.0, 44.6), (17.4, 52), (17.9, 61), (16.4, 72)], thick=[(0, 0.95), (0.3, 0.52), (1, 0.42)], bevel=3.6, seed=221, nicks=2.6, bright=0.6,
              detail=along_edge(lines=(5.0,), blood=(6.2, 7.4), seed=6, drawn=pierced, dents=0.02)),
        *[bar(f"band {k}", "iron", [(0, 0, z - 1.5), (0, 0, z + 1.5)], 1.95, 1.65, power=3.6, sides=16, every=1.5, ends=(0.25, 0.25), curve=False) for k, z in enumerate((51.5, 60, 68.8))],
        *[spike(f"barb {k}", "iron", [(-1.2, 0, z), (-3.6, 0, z - 0.4), (-5.6, 0, z - 2.4), (-5.9, 0, z - 4.6)], 1.05, flat=0.7) for k, z in enumerate((52.2, 60.7, 69.4))],
        *[turned(f"nail {k}{side}", "iron", [(0.5, 0.0), (0.42, 0.2), (0.001, 0.32)], at=(3.0, -0.72, z), axis="y", sides=8).moved(mirror=None if side else 1) for k, z in enumerate((52, 60, 68)) for side in (0, 1)],
        grip("grip", "strap", -8.0, 7.4, 1.58, 1.28, pitch=2.3, seed=63), butt(-11.0, 1.7, 1.35),
    ]


def bearded_axe():
    return [
        haft(-12.0, 71.0, [(0, 1.7), (0.12, 1.42), (1, 1.45)], [(0, 1.35), (0.12, 1.12), (1, 1.12)]),
        plate("head", "blade:silver", [(1.0, 67.6), (6, 67.2), (10.5, 69.0), (13.6, 72)], [(1.0, 60.2), (4.8, 58.8), (7.2, 54.0), (7.8, 44.0)], [(7.8, 44.0), (12.6, 46.5), (15.8, 53.5), (16.2, 63), (13.6, 72)],
              thick=[(0, 1.35), (0.35, 0.72), (1, 0.4)], bevel=2.3, seed=231, nicks=1.2, detail=along_edge(gold=(3.0, 5.2), seed=8, drawn=knots(27, 1.35, 4.1))),
        socket(58.8, 68.6, 1.95, 1.7, detail=rings_cut((0.9, 8.9))),
        bar("beak", "iron", [(-1.2, 0, 64.0), (-5.5, 0, 63.6), (-10.5, 0, 61.2)], [(0, 2.0), (0.4, 1.4), (1, 0.06)], [(0, 1.5), (0.4, 1.05), (1, 0.06)], power=1.5, sides=12, every=1.4, ends=(0, 0.3)),
        *langets(47.0, 59.6, 1.18), grip("grip", "leather", -7.6, 7.4, 1.56, 1.28, pitch=1.7, seed=65), collar(7.6, 1.66, 1.36, 0.7, look="silver"), collar(-7.8, 1.66, 1.36, 0.7, look="silver"), butt(-11.2, 1.68, 1.34),
    ]


def knots(long, wide, inward):
    """Two strands of metal laid over and under each other along the edge."""
    def drawn(at):
        q, d = at["up"], at["inward"] - inward
        h, gold = 0 * d, 0 * d
        inside = smooth(1.2, 2.2, q) * (1 - smooth(long - 2.2, long - 1.2, q)) * (at["rim"] > 0.9)
        for phase in (0.0, math.pi):
            wave = 0.55 * wide * np.sin(2 * math.pi * q / 3.6 + phase)
            over = 0.5 + 0.5 * np.cos(2 * math.pi * q / 3.6 + phase)
            r = np.clip(1 - np.abs(d - wave) / 0.24, 0, 1) * (inside > 0.5)
            h, gold = np.maximum(h, 0.09 * np.sqrt(r) * (0.55 + 0.45 * over)), np.maximum(gold, (r > 0.1) * 1.0)
        return {"h": h, "gold": gold, "deep": 0.6 * inside * (np.abs(d) < 0.62 * wide) * (1 - gold)}
    return drawn


def reaver():
    return [
        haft(-12.0, 70.0, [(0, 1.7), (0.12, 1.42), (1, 1.5)], [(0, 1.35), (0.12, 1.12), (1, 1.15)], look="black wood", bend=(-0.8, 0.5, 0)),
        plate("head", "blade", [(1.0, 65.8), (6, 64.8), (10.5, 66.5), (14.4, 72)], [(1.0, 58.4), (5.5, 58.4), (8.6, 54.5), (7.0, 45.0)], [(7.0, 45.0), (14.6, 48.5), (18.8, 57.0), (18.4, 65.5), (14.4, 72)],
              thick=[(0, 1.4), (0.35, 0.8), (1, 0.42)], bevel=2.4, seed=241, nicks=1.4, every=1.3, detail=along_edge(blood=(2.9, 4.0), gold=(4.7,), seed=9, drawn=scrolls(15, 4.6, 71, 0, 6.0, inward=7.4, size=0.8))),
        socket(56.8, 67.2, 2.0, 1.75, look="black", detail=rings_cut((), gold=(0.9, 9.5))),
        spike("hook", "blade", [(-1.2, 0, 63.6), (-5.2, 0, 65.0), (-8.8, 0, 62.8), (-9.6, 0, 57.4)], 1.7, flat=0.6, sides=12), spike("crown", "gold", [(0, 0, 66.6), (0.1, 0, 69.0), (0, 0, 71.4)], 1.25, flat=0.9),
        *[spike(f"tooth {k}", "blade", [(x, 0, z), (x - 1.3, 0, z - 0.6), (x - 2.2, 0, z - 1.8)], 0.62, flat=0.6, sides=8) for k, (x, z) in enumerate(((8.4, 55.0), (8.4, 52.2), (8.1, 49.6)))],
        grip("grip", "red leather", -7.6, 7.4, 1.58, 1.3, pitch=1.7, seed=67), collar(7.7, 1.72, 1.42, 0.8, look="gold"), collar(-7.8, 1.72, 1.42, 0.8, look="gold"),
        turned("pommel", "gold", [(1.4, 0.6), (1.75, 0.0), (1.95, -1.0), (1.5, -2.2), (0.7, -2.9), (0.001, -3.0)], at=(0, 0, -10.6), sides=16, soft=True, detail=fluted(8, 0.14), squash=(1, 0.85)),
    ]


# greataxes: the head's top 126 above the grip -------------------------------------------------------------------------


def long_haft(low, high, look="wood", wide=1.8, deep=1.6, second=-24.0, wound="leather", **more):
    """A two-handed haft with two places for the hands."""
    return [haft(low, high, [(0, wide * 1.12), (0.05, wide), (1, wide)], [(0, deep * 1.12), (0.05, deep), (1, deep)], look=look),
            grip("grip", more.pop("skin", "leather"), -8.5, 9.0, wide + 0.18, deep + 0.18, wound=wound, **({"pitch": 2.1, "seed": 71, "every": 2.0} | more)),
            grip("grip below", "leather" if wound == "leather" else "linen", second - 7, second + 7, wide + 0.18, deep + 0.18, wound=wound, pitch=more.get("pitch", 2.1), seed=73, every=2.0)]


def greataxe():
    wing = plate("bit", "blade", [(1.2, 114.5), (8, 113.6), (15, 117.4), (20.5, 126)], [(1.2, 97.0), (8, 98.0), (14, 94.0), (18.8, 84.5)], [(18.8, 84.5), (25.6, 93.5), (27.8, 105), (26.0, 117), (20.5, 126)],
                 thick=[(0, 2.5), (0.3, 1.45), (1, 0.62)], bevel=4.0, seed=251, nicks=2.0, every=2.4, bright=0.6, detail=along_edge(lines=(5.2, 5.9), seed=11, dents=0.02))
    return [*long_haft(-34, 119), wing, wing.moved(mirror=0, name="bit behind"), socket(94.5, 117.0, 2.9, 2.6, detail=rings_cut((1.6, 20.9))), *langets(72, 96, 1.66, wide=1.0, rivets=3), butt(-33, 2.0, 1.8, long=4.0)]


def headsmans_axe():
    def marks(at):
        h, deep = 0 * at["x"], 0 * at["x"]
        for x, z, r in ((9.5, 113.0, 1.15), (9.5, 105.0, 0.8), (13.6, 109.0, 0.8), (5.4, 109.0, 0.8)):
            d = np.hypot(at["x"] - x, at["z"] - z)
            h, deep = h - 0.6 * smooth(r, r - 0.1, d) + 0.06 * np.exp(-(((d - r - 0.2) / 0.12) ** 2)), np.maximum(deep, smooth(r + 0.04, r - 0.08, d))
        return {"h": h, "deep": deep}
    return [*long_haft(-34, 122, look="black wood", wound="cord", pitch=0.55, skin="linen"),
            plate("blade", "blade", [(1.2, 120.5), (10, 121.4), (19, 124.0), (25.0, 126)], [(1.2, 100.5), (8, 98.6), (14.5, 91), (19.0, 75.0)], [(19.0, 75.0), (26.4, 84), (29.4, 98), (28.8, 113), (25.0, 126)],
                  thick=[(0, 2.2), (0.3, 1.25), (1, 0.6)], bevel=5.0, seed=261, nicks=1.7, every=2.4, bright=0.75, detail=along_edge(lines=(6.4,), seed=12, drawn=marks, dents=0.02)),
            socket(98.5, 122.5, 2.8, 2.5), bar("poll", "iron", [(-1.6, 0, 110.5), (-6, 0, 110.5), (-9.5, 0, 110.5)], [(0, 6.4), (0.6, 5.2), (1, 5.8)], [(0, 2.4), (0.6, 2.2), (1, 2.7)], power=5, sides=16, every=2.0, ends=(0, 0.6)),
            *langets(76, 100, 1.66, wide=1.0, rivets=3), butt(-33, 2.0, 1.8, long=4.0)]


def moon_axe():
    def phases(at):
        """The moon as it grows and wanes, let into the crescent in silver."""
        turn, r = np.degrees(np.arctan2(at["z"] - 98.0, at["x"])), np.hypot(at["x"], at["z"] - 98.0)
        h, gold, deep = 0 * r, 0 * r, 0 * r
        for k, place in enumerate((-44, -29, -14.5, 0, 14.5, 29, 44)):
            x, z = np.radians(turn - place) * r, r - 21.6
            size = 1.55
            disc = np.hypot(x, z) < size
            shade = np.hypot(x - (3 - k) * 0.62 * (1 if k != 3 else 99), z) < size * 0.98
            lit = disc & ~shade
            h, gold, deep = np.where(lit, 0.05, np.where(disc, -0.07, h)), np.where(lit, 1.0, gold), np.where(disc & ~lit, 0.9, deep)
        return {"h": h, "gold": gold, "deep": deep}

    a = np.radians(np.linspace(-79, 79, 13))
    outer = np.stack((28 * np.cos(a), 98 + 28.4 * np.sin(a)), 1)
    b = np.radians(np.linspace(-80, 80, 13))
    inner = np.stack((17.4 * np.cos(b) + 0.6, 98 + 26.0 * np.sin(b)), 1)
    a2 = np.radians(np.linspace(-62, 62, 7))
    return [*long_haft(-34, 112, look="black wood"),
            plate("moon", "blade:silver", [inner[-1], outer[-1]], [inner[0], outer[0]], outer, root=inner, thick=[(0, 0.9), (0.4, 1.0), (1, 0.55)], bevel=3.2, seed=271, nicks=1.0, every=1.9, bright=0.55, detail=along_edge(gold=(3.9,), seed=13, drawn=phases)),
            socket(88, 108, 2.6, 2.35, detail=rings_cut((), gold=(1.4, 18.6)), look="iron:silver"),
            *[bar(f"arm {k}", "iron", [(1.8, 0, 98 + s * 5.5), (8.5, 0, 98 + s * 7.0), (15.6, 0, 98 + s * 12.0)], [(0, 2.0), (0.5, 1.3), (1, 1.7)], [(0, 1.3), (0.5, 0.9), (1, 0.8)], power=3, sides=12, every=1.8, ends=(0, 0.3)) for k, s in enumerate((-1, 1))],
            plate("little moon", "blade:silver", [(-5.4, 107.6), (-7.2, 108.6)], [(-5.4, 88.4), (-7.2, 87.4)], np.stack((-1.0 - 10.6 * np.cos(a2), 98 + 12.0 * np.sin(a2)), 1), root=np.stack((-0.6 - 7.6 * np.cos(a2), 98 + 10.8 * np.sin(a2)), 1),
                  thick=[(0, 0.7), (1, 0.45)], bevel=1.5, seed=273, every=1.5), bar("stem", "iron", [(-1.6, 0, 98), (-9.0, 0, 98)], [(0, 2.2), (1, 1.4)], [(0, 1.3), (1, 0.7)], power=3, sides=12, every=1.8, ends=(0, 0.3), curve=False),
            turned("top", "silver", [(1.6, 0), (2.1, 0.7), (1.5, 1.8), (1.0, 2.6), (1.5, 3.5), (0.9, 4.6), (0.001, 5.0)], at=(0, 0, 108.4), sides=16, soft=True),
            collar(9.2, 2.14, 1.94, 0.9, look="silver"), collar(-8.8, 2.14, 1.94, 0.9, look="silver"), butt(-33, 2.0, 1.8, long=4.0, look="silver")]


def bonecleaver():
    out = [*long_haft(-34, 121, look="black wood", wound="cord", pitch=0.62, skin="linen"),
           plate("blade", "blade", [(1.2, 121.6), (9, 121.0), (17, 123.4), (24.0, 126)], [(1.2, 97.6), (8, 96.4), (15, 92.2), (21.5, 84.0)], [(21.5, 84.0), (26.0, 93.0), (26.6, 104), (26.4, 116), (24.0, 126)],
                 thick=[(0, 1.9), (0.3, 1.05), (1, 0.62)], bevel=4.2, seed=281, nicks=3.4, every=2.3, bright=0.6, detail=along_edge(seed=14, dents=0.16)),
           socket(95.5, 122.8, 2.6, 2.35, look="iron")]
    # A RIB CAGE IN PLACE OF A POLL, and the jaw's teeth under the blade
    out += [bar(f"rib {k}", "bone", [(-1.6, 0, z), (-7.5, 0, z + 1.8), (-12.5, 0, z - 1.6), (-13.4 + 0.6 * k, 0, z - 7.4)], [(0, 1.5), (0.2, 1.05), (0.7, 0.9), (1, 0.12)], [(0, 1.3), (0.2, 0.8), (0.7, 0.62), (1, 0.1)], sides=8, every=2.2, ends=(0, 0.3))
            for k, z in enumerate((119.0, 112.6, 106.2, 99.8))]
    out += [spike(f"tooth {k}", "bone", [(x, 0, z + 0.9), (x + 0.2, 0, z - 1.4), (x - 0.5, 0, z - 3.6)], 1.0, flat=0.8, sides=8) for k, (x, z) in enumerate(((5.4, 97.2), (8.8, 96.0), (12.2, 94.3), (15.6, 91.6)))]
    out += [bar(f"lashing {k}", "linen", [(0, 0, z - h), (0, 0, z + h)], [(0, 2.75), (0.5, 3.0), (1, 2.75)], [(0, 2.5), (0.5, 2.75), (1, 2.5)], power=3.0, sides=16, every=1.8, ends=(0.3, 0.3), curve=False, detail=grip_strap(1.1, 24 + k), follow=0.6) for k, (z, h) in enumerate(((98.5, 2.4), (119.5, 1.8)))]
    out += [bar(f"rag {k}", "linen", points, [(0, 0.9), (0.6, 1.25), (1, 0.7)], 0.16, power=4, sides=8, every=1.6, ends=(0, 0.2), detail=lambda s, a, xyz: {"h": 0.05 * cloud(s, 3, 1.2), "tint": 0.6 * cloud(s, 4, 3.0)})
            for k, points in enumerate(([(-2.2, -1.2, 97.0), (-3.6, -1.7, 90.0), (-3.1, -1.9, 83.0), (-4.4, -1.8, 76.5)], [(1.4, -2.0, 96.6), (2.4, -2.4, 91.0), (1.7, -2.5, 85.0)]))]
    return [*out, *skull(1.6, 112.5, 2.15, 2.9), *skull(1.6, 112.5, 2.15, 2.9, side=1), butt(-33, 2.0, 1.8, look="bone", long=4.0)]


def gorefeast():
    out = [*long_haft(-34, 121, look="black wood", skin="red leather"),
           plate("maw", "blade", [(1.2, 118.0), (8, 116.6), (14, 119.4), (18.6, 126)], [(1.2, 96.6), (8, 97.4), (13, 92.5), (15.0, 79.0)],
                 [(15.0, 79.0), (22.6, 83.5), (27.6, 91.5), (28.6, 99.0), (22.0, 101.6), (17.8, 105.0), (21.6, 108.6), (28.8, 110.6), (28.0, 117.5), (18.6, 126)],
                 thick=[(0, 2.2), (0.3, 1.35), (1, 0.6)], bevel=2.8, seed=291, nicks=1.6, every=3.3, bright=0.5, detail=along_edge(blood=(3.4, 4.6), gold=(5.3,), seed=15, drawn=scrolls(18, 7.4, 83, 6.4, 98.2))),
           socket(95.0, 119.0, 2.8, 2.5, look="black", detail=rings_cut((), gold=(1.3, 2.2, 21.8, 22.7)))]
    # the teeth of both jaws
    out += [spike(f"fang {k}", "blade", points, r, flat=0.6, sides=8, every=0.9) for k, (points, r) in enumerate((
        ([(26.8, 0, 98.6), (27.2, 0, 101.4), (25.8, 0, 104.0)], 1.0), ([(23.6, 0, 100.4), (23.8, 0, 102.6), (22.8, 0, 104.4)], 0.75), ([(26.8, 0, 111.0), (27.0, 0, 108.6), (25.6, 0, 106.0)], 1.0), ([(23.4, 0, 109.6), (23.4, 0, 107.6), (22.2, 0, 106.0)], 0.75)))]
    out += [spike(f"claw {k}", "blade", [(-1.6, 0, z), (-7, 0, z + 2.6), (-12.2, 0, z + 0.4), (-13.6, 0, z - 6.4)], 1.9 - 0.2 * k, flat=0.6, sides=12, every=1.4) for k, z in enumerate((113.5, 105.0, 97.5))]
    out += [bar(f"claw ring {k}", "gold", [(-2.0, 0, z), (-4.6, 0, z + 1.5)], 2.05 - 0.2 * k, 1.35, power=2.6, sides=12, every=0.9, ends=(0.3, 0.3), curve=False, detail=rings_cut((0.7, 2.3))) for k, z in enumerate((113.5, 105.0, 97.5))]
    return [*out, spike("crown", "gold", [(0, 0, 118.0), (0.2, 0, 121.5), (0, 0, 125.0)], 1.9, flat=0.9), collar(9.3, 2.2, 2.0, 1.0, look="gold"), collar(-8.8, 2.2, 2.0, 1.0, look="gold"), collar(-16.6, 2.14, 1.94, 0.8, look="gold"),
            turned("pommel", "gold", [(1.9, 0.6), (2.4, -0.2), (2.7, -1.8), (2.1, -3.6), (1.0, -4.8), (0.001, -5.0)], at=(0, 0, -32.6), sides=12, soft=True, detail=fluted(8, 0.2), squash=(1, 0.9))]


# warhammers: the head's top 122 above the grip ------------------------------------------------------------------------


def dented(s, a, xyz):
    """An iron block that has been used."""
    return {"h": 0.07 * np.minimum(0, cloud(xyz[..., 0] + 1.3 * xyz[..., 2] + 0.7 * xyz[..., 1], 17, 1.7)), "tint": 0.3 * cloud(xyz[..., 2] - xyz[..., 0], 19, 4.0)}


def warhammer():
    return [*long_haft(-32, 120.5),
            bar("head", "iron", [(-14.5, 0, 113.6), (0, 0, 113.6), (14.5, 0, 113.6)], [(0, 7.4), (0.10, 7.6), (0.24, 6.0), (0.5, 6.0), (0.76, 6.0), (0.90, 7.6), (1, 7.4)], [(0, 6.6), (0.10, 6.8), (0.24, 5.2), (0.5, 5.2), (0.76, 5.2), (0.90, 6.8), (1, 6.6)],
                power=7, sides=24, every=1.6, ends=(0.7, 0.7), curve=False, detail=dented, extra=(0.12, 0.22, 0.78, 0.88)),
            socket(103.0, 121.6, 3.3, 5.6, detail=rings_cut((1.2,))), *langets(80, 105, 1.66, wide=1.1, rivets=3),
            turned("wedge", "iron", [(1.7, 0), (1.5, 0.35), (0.001, 0.5)], at=(0, 0, 121.4), sides=12), butt(-31, 2.0, 1.8, long=4.5)]


def maul():
    def staves(s, a, xyz):
        q = np.abs(((np.arctan2(xyz[..., 1], xyz[..., 2] - 112.4) / (2 * math.pi) * 14) % 1.0) - 0.5) * 2
        return {"h": -0.12 * smooth(0.90, 1.0, q) + 0.05 * cloud(xyz[..., 0], 23, 2.0), "deep": smooth(0.90, 1.0, q)}

    def capped(s, a, xyz):
        return {"h": 0.09 * np.minimum(0, cloud(xyz[..., 1] + 1.4 * xyz[..., 2], 27, 1.6))}

    out = [*long_haft(-32, 116.0, wound="cord", pitch=0.6, skin="linen"),
           turned("barrel", "wood", [(8.7, -15.5), (9.2, -7), (9.3, 0), (9.2, 7), (8.7, 15.5)], at=(0, 0, 112.4), axis="x", sides=20, detail=staves)]
    for side in (-1, 1):
        out.append(turned(f"cap {side}", "iron", [(0.001, -18.2), (7.4, -18.0), (9.0, -17.3), (9.55, -16.4), (9.6, -12.4), (9.3, -12.0), (8.6, -11.9)], at=(0, 0, 112.4), axis="x", sides=22, detail=capped).moved(mirror=None if side < 0 else 0))
        out.append(turned(f"hoop {side}", "iron", [(8.8, -1.5), (9.65, -1.4), (9.75, 0), (9.65, 1.4), (8.8, 1.5)], at=(side * 5.4, 0, 112.4), axis="x", sides=22, detail=capped))
        out += [turned(f"stud {side}{k}", "iron", [(0.75, 0.0), (0.62, 0.4), (0.001, 0.62)], at=(side * 14.4, -9.45, 112.4 + z), axis="y", sides=8).moved(mirror=m) for k, (z, m) in enumerate(((0, None), (0, 1)))]
    return [*out, socket(101.4, 105.2, 2.9, 2.7), *langets(82, 103.5, 1.66, wide=1.1, rivets=3), butt(-31, 2.0, 1.8, long=4.5)]


def rams_head():
    z0 = 112.0

    def face(s, a, xyz):
        x, y, z = xyz[..., 0], np.abs(xyz[..., 1]), xyz[..., 2] - z0
        eye = np.hypot((x - 10.2) / 1.25, (z - 2.1) / 0.8)
        lid = np.exp(-(((eye - 1.25) / 0.25) ** 2))
        flank = smooth(1.2, 2.6, y)
        nose = np.hypot((x - 18.2) / 0.9, (z + 0.5) / 0.6)
        mouth = np.exp(-(((z + 2.6 - 0.10 * (x - 14)) / 0.16) ** 2)) * smooth(11.5, 13.0, x)
        wool = smooth(8.0, 5.5, x)
        curls = 0.35 * np.abs(np.sin(1.5 * (x + 0.6 * np.sin(1.4 * z)))) * np.abs(np.sin(1.4 * (z + 0.6 * np.sin(1.5 * x + y))))
        folds = 0.12 * np.sin(2.6 * (x - 12)) * smooth(2.0, 3.5, z) * smooth(11.5, 12.5, x) * (1 - smooth(15.5, 17, x))
        return {"h": flank * (-0.32 * smooth(1.0, 0.75, eye) + 0.22 * lid - 0.25 * smooth(1.0, 0.7, nose) - 0.2 * mouth) + wool * curls + folds,
                "deep": np.maximum.reduce([flank * smooth(1.05, 0.8, eye), flank * smooth(1.0, 0.7, nose), 0.9 * flank * mouth, 0.8 * wool * (curls < 0.06)])}

    out = [*long_haft(-32, 119.5, look="black wood"),
           bar("ram", "iron", [(1.5, 0, z0 + 0.8), (7, 0, z0 + 1.6), (13, 0, z0 - 0.4), (19.4, 0, z0 - 2.6)], [(0, 6.4), (0.2, 6.8), (0.42, 6.0), (0.7, 3.9), (0.92, 3.5), (1, 2.6)], [(0, 5.0), (0.25, 5.4), (0.45, 4.6), (0.7, 3.0), (0.92, 2.8), (1, 2.0)],
               power=2.5, sides=22, every=1.3, ends=(0, 1.2), detail=face, follow=0.7),
           bar("back", "iron", [(-1.0, 0, z0), (-6, 0, z0), (-12.5, 0, z0)], [(0, 5.6), (0.55, 4.6), (0.75, 6.4), (1, 6.2)], [(0, 4.6), (0.55, 4.0), (0.75, 5.8), (1, 5.6)], power=6, sides=20, every=1.7, ends=(0, 0.6), detail=dented),
           socket(102.5, 120.6, 3.2, 4.9, detail=rings_cut((1.0,)))]
    for side in (-1, 1):
        t = np.linspace(0, 1, 15)
        turn, r = np.radians(118 - 500 * t), 8.2 * (1 - 0.74 * t)
        middle = np.stack((5.6 + 0.6 * t, side * (4.2 + 4.2 * t), z0 + 1.2 - 0.6 * t), 1)
        line = middle + np.stack((r * np.cos(turn), 0 * t, r * np.sin(turn)), 1) * np.array((0.92, 1, 1))
        out.append(bar(f"horn {side}", "bronze", line, [(0, 2.35), (0.35, 2.0), (0.7, 1.25), (1, 0.12)], [(0, 2.1), (0.35, 1.9), (0.7, 1.2), (1, 0.12)], sides=14, every=1.3, ends=(0.5, 0.3), detail=horn_rings, follow=0.6))
    return [*out, *langets(80, 104.5, 1.66, wide=1.1, rivets=3), collar(9.2, 2.14, 1.94, 0.9, look="bronze"), collar(-8.8, 2.14, 1.94, 0.9, look="bronze"), butt(-31, 2.0, 1.8, look="bronze", long=4.5)]


def horn_rings(s, a, xyz):
    """A ram's: no two rings are as wide or as high, some run into the next, and fine lines go round between them."""
    way = s / 1.35 + 0.55 * cloud(s, 31, 3.1) + 0.14 * cloud(a + 2 * s, 33, 2.3)
    q, which, fade = way % 1.0, np.floor(way), 1 - smooth(24, 34, s)
    high = 0.13 + 0.09 * cloud(7.3 * which, 35, 1.0)
    ridge = np.where(q < 0.3, smooth(0.0, 0.3, q), 1 - smooth(0.3, 1.0, q))
    fine = np.abs(np.sin(np.pi * (s / 0.21 + 1.5 * cloud(s, 37, 1.7) + 0.2 * cloud(3 * a, 38, 1.0))))
    return {"h": (high * ridge - 0.016 * (1 - fine) ** 3) * fade, "deep": 0.9 * (1 - smooth(0.0, 0.42, ridge)) * fade}


def morning_star():
    z0, r = 109.2, 8.3
    out = [*long_haft(-32, 104.0), turned("ball", "iron", [(r * math.sin(k), -r * math.cos(k)) for k in np.linspace(0.001, math.pi - 0.001, 15)], at=(0, 0, z0), sides=22, soft=True, detail=dented)]
    # thorns in rings, so that some stand out to both sides at every height
    for k, (up, count, start) in enumerate(((90, 1, 0), (48, 6, 0), (12, 8, 0), (-24, 8, 22.5), (-56, 5, 0))):
        for n in range(count):
            a, b = math.radians(up), math.radians(start + 360 * n / count)
            d = np.array((math.cos(a) * math.cos(b), math.cos(a) * math.sin(b), math.sin(a)))
            at = np.array((0, 0, z0))
            flat = (0, 1, 0) if abs(d[1]) < 0.7 else (1, 0, 0)
            out.append(bar(f"thorn {k}{n}", "blade", [at + d * (r - 0.5), at + d * (r + 1.6), at + d * (r + 4.5)], [(0, 1.45), (0.3, 1.15), (1, 0.05)], [(0, 1.45), (0.3, 1.15), (1, 0.05)], power=1.35, sides=6, every=2.6, ends=(0, 0.2), curve=False, flat=flat))
            out.append(turned(f"seat {k}{n}", "iron", [(1.95, -0.55), (1.95, 0.05), (1.5, 0.42), (1.2, 0.5)], sides=8).moved(by=at + d * r, turn=facing(d)))
    return [*out, turned("neck", "iron", [(1.95, -9.0), (2.3, -8.4), (2.3, -6.6), (2.0, -6.0), (2.2, -2.0), (3.2, 0.6), (3.9, 2.0)], at=(0, 0, 99.8), sides=18, detail=rings_cut((3.0, 7.0))),
            *langets(76, 93, 1.66, wide=1.0, rivets=2), butt(-31, 2.0, 1.8, long=4.5)]


def facing(way):
    """The turn that lays +Z along `way`."""
    z = np.asarray(way, float) / np.linalg.norm(way)
    x = np.cross((0, 1, 0) if abs(z[1]) < 0.9 else (1, 0, 0), z)
    x /= np.linalg.norm(x)
    return np.stack((x, np.cross(z, x), z), 1)


def bell_hammer():
    z0, size = 112.6, 1.0
    row = signs(56.0, 3.0, 19, tall=2.7, gap=1.1, stroke=0.17)

    def rung(s, a, xyz):
        """Signs in gold round the bell's waist, a cord above and below them."""
        x, turn = np.abs(xyz[..., 0]), np.arctan2(xyz[..., 1], xyz[..., 2] - z0) + math.pi
        h, gold, ground = stamp(row, x - 9.2, turn * 7.4 + 0.2, size=size)
        outside = s < 19.5
        for at in (7.0, 11.4, 15.6):
            q = np.sqrt(np.clip(1 - ((x - at) / 0.26) ** 2, 0, 1))
            h, gold = h + 0.13 * q, np.maximum(gold, (q > 0.1) * 1.0)
        return {"h": (h + 0.05 * np.minimum(0, cloud(turn * 7 + x, 37, 1.7))) * outside, "gold": gold * outside, "deep": np.where(outside, ground, 0.55)}

    out = [*long_haft(-32, 119.0, look="black wood"), socket(102.0, 121.4, 3.1, 4.4, look="black", detail=rings_cut((), gold=(1.2, 2.2, 17.2, 18.2)))]
    bell = [(3.6, 1.6), (4.6, 2.6), (6.0, 4.0), (6.7, 6.0), (6.9, 9.0), (7.4, 12.0), (8.4, 14.6), (9.3, 16.4), (9.4, 17.2), (8.7, 17.5), (7.6, 16.4), (6.4, 13.4), (5.4, 9.0), (0.001, 8.0)]
    for side in (-1, 1):
        one = turned(f"bell {side}", "bronze", [(radius, -x) for radius, x in bell], at=(0, 0, z0), axis="x", sides=26, detail=rung)
        out.append(one if one.light[..., 0].mean() * side > 0 else one.moved(mirror=0))
        out.append(bar(f"clapper {side}", "iron", [(side * 8, 0, z0), (side * 18.4, 0, z0)], [(0, 1.0), (0.6, 1.2), (0.8, 2.9), (0.95, 2.7), (1, 1.6)], [(0, 1.0), (0.6, 1.2), (0.8, 2.9), (0.95, 2.7), (1, 1.6)], sides=14, every=1.4, ends=(0, 0.8), curve=False, detail=dented))
    return [*out, turned("knob", "gold", [(1.8, 0), (1.4, 0.35), (0.001, 0.6)], at=(0, 0, 121.3), sides=14), collar(9.3, 2.2, 2.0, 1.0, look="gold"), collar(-8.8, 2.2, 2.0, 1.0, look="gold"), collar(-16.6, 2.14, 1.94, 0.8, look="gold"), butt(-31, 2.0, 1.8, look="gold", long=4.5),
            bar("sleeve", "black", [(0, 0, 84), (0, 0, 102.6)], 2.15, 1.95, power=2.4, sides=16, every=2.6, ends=(0.3, 0.3), curve=False, detail=filigree(18.6, 3.0, 91, size=0.9))]


# spears: the point 154 above the grip ---------------------------------------------------------------------------------


def shaft(top, look="wood", second=-46.0, skin="leather", wound="leather", foot="iron", radius=1.72, **more):
    return [haft(-88, top, radius, radius * 0.97, look=look), grip("grip", skin, -11, 11, radius + 0.2, radius * 0.97 + 0.2, wound=wound, **({"pitch": 2.2, "seed": 81, "every": 2.4} | more)),
            grip("grip below", skin, second - 8, second + 8, radius + 0.2, radius * 0.97 + 0.2, wound=wound, **({"pitch": 2.2, "seed": 83, "every": 2.4} | more)),
            turned("foot", foot, [(1.95, 7.0), (2.05, 6.4), (1.95, 1.0), (1.4, -1.0), (0.8, -3.6), (0.001, -5.0)], at=(0, 0, -85), sides=14, detail=rings_cut((0.8, 5.6)))]


def neck(low, high, look="iron", wide=2.05, top=1.4, detail=None):
    """The socket under a spear's head."""
    long = high - low
    return turned("neck", look, [(wide * 1.08, 0), (wide * 1.1, 0.8), (wide, 1.4), (wide * 0.95, long * 0.6), (top, long)], at=(0, 0, low), sides=16, detail=detail or rings_cut((2.4, 3.2)))


def spear():
    edge = [(122, 1.2), (126, 2.8), (130.5, 4.3), (138, 3.8), (147, 2.1), (154, 0.0)]
    return [*shaft(118), blade("head", "blade", 121.0, 154, edge, edge, [(121, 1.35), (128, 1.0), (145, 0.6), (154, 0.16)], bevel=([(121, 1.2), (130, 3.6), (154, 1.2)], [(121, 1.2), (130, 3.6), (154, 1.2)]), nicks=1.6, seed=301, every=1.8, bright=0.5),
            neck(104, 124), *langets(88, 105.4, 1.62, wide=0.9), bar("binding", "strap", [(0, 0, 78), (0, 0, 87)], 1.98, 1.94, ends=(0.3, 0.3), curve=False, sides=14, every=2.2, power=2.1, detail=grip_strap(1.6, 28), follow=0.6)]


def partisan():
    edge = [(119, 2.0), (121.5, 5.2), (125, 6.2), (134, 4.5), (146, 2.0), (154, 0.0)]
    f = orn.band(24.0, 2.1, 97, axis=True, fill=0.55, point=8.0)

    def drawn(x, z, front):
        h, gold, ground = stamp(f, np.abs(x), np.broadcast_to(z, np.broadcast_shapes(np.shape(x), np.shape(z))), start=120.5, turn=True)
        return {"h": h, "gold": gold, "deep": ground}

    wing = bar("wing", "blade", [(1.4, 0, 118.6), (6.4, 0, 117.6), (11.0, 0, 119.6), (13.2, 0, 124.4), (12.4, 0, 129.6)], [(0, 1.7), (0.35, 1.6), (0.7, 1.35), (1, 0.06)], [(0, 1.0), (0.35, 0.6), (0.7, 0.42), (1, 0.06)], power=1.5, sides=12, every=1.2, ends=(0, 0.3))
    barb = spike("thorn", "gold", [(5.2, 0, 117.0), (6.4, 0, 115.0), (6.0, 0, 112.6)], 0.8, flat=0.7)
    return [*shaft(116, look="black wood", skin="red leather", foot="gold"),
            blade("head", "blade", 118.0, 154, edge, edge, [(118, 1.3), (128, 0.95), (146, 0.55), (154, 0.16)], bevel=(1.7, 1.7), nicks=1.0, seed=311, every=1.8, bright=0.5, detail=drawn),
            wing, wing.moved(mirror=0, name="wing behind"), barb, barb.moved(mirror=0, name="thorn behind"), neck(100, 120.4, look="black", wide=2.15, top=1.9, detail=filigree(21, 2.6, 93, size=0.85)),
            turned("knot", "gold", [(1.9, -1.2), (2.7, -0.7), (2.9, 0), (2.7, 0.7), (1.9, 1.2)], at=(0, 0, 100), sides=16, soft=True, detail=fluted(9, 0.16)),
            turned("tassel", "red leather", [(1.9, 0.0), (2.6, -1.4), (3.2, -4.5), (3.5, -9.5), (3.0, -10.2), (1.7, -9.0)], at=(0, 0, 99.2), sides=20, lobes=lambda a, z: 1 + 0.05 * np.cos(9 * a), detail=fluted(26, 0.24, 0.12, 10)),
            collar(11.2, 2.12, 2.06, 0.9, look="gold"), collar(-11.2, 2.12, 2.06, 0.9, look="gold")]


def harpoon():
    edge = [(134, 1.0), (138, 2.4), (141, 3.0), (147, 1.9), (154, 0.0)]
    out = [*shaft(112, wound="cord", pitch=0.55, skin="linen"), blade("head", "blade", 133.0, 154, edge, edge, [(133, 0.95), (141, 0.8), (154, 0.16)], bevel=([(133, 0.9), (141, 2.4), (154, 1.0)], [(133, 0.9), (141, 2.4), (154, 1.0)]), nicks=1.8, seed=321, every=1.5, bright=0.5),
           bar("shank", "iron", [(0, 0, 110), (0, 0, 135.5)], [(0, 1.5), (0.5, 1.15), (1, 1.05)], [(0, 1.4), (0.5, 1.0), (1, 0.9)], power=3, sides=12, every=2.4, ends=(0, 0), curve=False), neck(98, 113.5)]
    for k, z in enumerate((139.5, 131.0, 123.0)):                    # barbs that hold on the way out, one above the other
        out += [spike(f"barb {k}{side}", "blade", [(side * 0.8, 0, z), (side * 3.6, 0, z - 2.0), (side * (5.6 + 0.4 * k), 0, z - 7.0)], 1.15, flat=0.55, sides=10, every=1.1, power=1.5) for side in (-1, 1)]
    out += [bar("rope", "linen", [(0, 0, 62), (0, 0, 92)], 2.25, 2.2, ends=(0.4, 0.4), curve=False, sides=14, every=3.0, power=2.0, detail=grip_cord(1.05), follow=0.5)]
    out += [bar("loose rope", "linen", [(1.9, -0.6, 91), (4.4, -1.0, 94), (4.8, -0.8, 100), (2.2, -0.6, 103.5)], 0.5, 0.5, sides=8, every=1.2, ends=(0.2, 0.2), detail=grip_cord(0.8)),
            bar("rope's end", "linen", [(-1.8, -0.6, 63), (-3.8, -0.9, 58), (-3.2, -0.9, 51), (-4.4, -0.8, 45)], [(0, 0.5), (0.85, 0.5), (1, 0.8)], [(0, 0.5), (0.85, 0.5), (1, 0.7)], sides=8, every=1.4, ends=(0.2, 0.3), detail=grip_cord(0.8))]
    return out


def pike():
    return [*shaft(119), bar("point", "blade", [(0, 0, 117), (0, 0, 122), (0, 0, 154)], [(0, 1.9), (0.08, 2.0), (0.5, 1.15), (1, 0.05)], [(0, 1.9), (0.08, 2.0), (0.5, 1.15), (1, 0.05)], power=1.12, sides=12, every=2.6, ends=(0, 0.3), curve=False, detail=lambda s, a, xyz: {"cut": 0.8 * (s > 26) * 1.0}),
            turned("rondel", "iron", [(2.0, -1.0), (2.6, -0.6), (4.9, -0.35), (5.2, 0.0), (4.9, 0.35), (2.6, 0.7), (2.0, 1.2)], at=(0, 0, 117.4), sides=22, detail=rings_cut((1.6, 2.4))), neck(103, 117.4, top=1.9),
            *langets(58, 104.5, 1.6, wide=0.95, rivets=4), *[collar(z, 2.0, 1.98, 1.2) for z in (60, 82)]]


def glaive():
    signs_ = signs(20, 1.9, 23, tall=2.2, gap=0.9, stroke=0.14)

    def drawn(x, z, front):
        h, gold, ground = stamp(signs_, x if front else -x, np.broadcast_to(z, np.broadcast_shapes(np.shape(x), np.shape(z))), 0.2, 113.0)
        return {"h": h, "gold": gold, "deep": ground}
    return [*shaft(106, look="black wood"),
            blade("blade", "blade:silver", 107.0, 154, [(107, 1.7), (118, 2.3), (135, 2.6), (146, 2.2), (154, 0.0)], [(107, 1.8), (112, 2.8), (124, 4.0), (138, 5.6), (147, 5.0), (154, 0.0)], [(107, 1.2), (135, 0.62), (154, 0.16)], bevel=(0.5, [(107, 1.2), (138, 3.0), (154, 1.2)]),
                  cut=(False, True), centre=[(107, 0), (125, 0.6), (140, 0.2), (154, -5.0)], nicks=1.2, seed=341, every=2.2, bright=0.6, detail=drawn),
            spike("hook", "blade", [(-1.6, 0, 121.0), (-5.2, 0, 123.6), (-8.2, 0, 128.0), (-8.4, 0, 133.2)], 1.4, flat=0.5, sides=12, power=1.6),
            spike("lower wing", "iron", [(1.2, 0, 107.6), (4.6, 0, 106.2), (6.6, 0, 102.8), (6.4, 0, 99.0)], 1.1, flat=0.7), spike("lower wing behind", "iron", [(-1.2, 0, 107.6), (-4.6, 0, 106.2), (-6.6, 0, 102.8), (-6.4, 0, 99.0)], 1.1, flat=0.7),
            neck(92, 109.5, top=1.9, look="iron:silver", detail=rings_cut((2.4,), gold=(3.4, 14.4))), collar(11.2, 2.12, 2.06, 0.9, look="silver"), collar(-11.2, 2.12, 2.06, 0.9, look="silver")]


RECIPES = {**BLADED,
           "Weapon_Axe": (axe, 1024), "Weapon_Axe_Hatchet": (hatchet, 1024), "Weapon_Axe_Cleaver": (cleaver, 1024), "Weapon_Axe_Bearded_Axe": (bearded_axe, 1024), "Weapon_Axe_Reaver": (reaver, 1024),
           "Weapon_Greataxe": (greataxe, 1024), "Weapon_Greataxe_Headsmans_Axe": (headsmans_axe, 1024), "Weapon_Greataxe_Moon_Axe": (moon_axe, 1024), "Weapon_Greataxe_Bonecleaver": (bonecleaver, 1024), "Weapon_Greataxe_Gorefeast": (gorefeast, 1024),
           "Weapon_Warhammer": (warhammer, 1024), "Weapon_Warhammer_Maul": (maul, 1024), "Weapon_Warhammer_Rams_Head": (rams_head, 1024), "Weapon_Warhammer_Morning_Star": (morning_star, 1024), "Weapon_Warhammer_Bell_Hammer": (bell_hammer, 1024),
           "Weapon_Spear": (spear, 1024), "Weapon_Spear_Partisan": (partisan, 1024), "Weapon_Spear_Harpoon": (harpoon, 1024), "Weapon_Spear_Pike": (pike, 1024), "Weapon_Spear_Glaive": (glaive, 1024)}
