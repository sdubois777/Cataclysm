"""The five fists: what is worn on one closed hand. The right hand's, which the game mirrors for the left.

THEIR SPACE IS THE HAND'S and not that of a held weapon, though the origin is the same (the socket `HandGrip_R`): the palm looks to +X, the back of the hand
to -X, the fingers' joints strike to -Y, the thumb is up at +Z, and the arm goes away to +Y. `HAND` says how thick a closed hand is there, as ovals read
off a man's hand in centimetres; what lies on it keeps `OFF` from it, because a glove may be between. NOTHING REACHES FAR BEHIND THE WRIST (+Y 9): the
arm bends there and these do not.
"""

from __future__ import annotations

import math

import numpy as np
from weapon_kit import FINE, Part, bar, cloud, normals, smooth, turned
from weapon_recipes import filigree, grip_cord, grip_strap
from weapon_recipes_hafted import spike

#: At a place along the arm: the middle of the hand's oval (x, z) and half its thickness (x, z).
HAND = ((-5.6, -1.6, -0.5, 1.9, 2.9), (-4.6, -1.4, -0.5, 3.1, 3.7), (-3.0, -1.3, -0.4, 3.9, 4.3), (-1.0, -1.6, -0.4, 3.75, 4.35), (1.0, -1.7, -0.2, 3.5, 4.2), (3.0, -1.8, 0.0, 3.1, 4.3),
        (5.0, -1.6, 0.2, 2.9, 4.1), (7.0, -1.7, 0.1, 2.5, 3.6), (9.0, -1.85, -0.3, 2.6, 3.35), (12.0, -1.3, -0.6, 3.3, 3.3), (16.0, -1.3, -0.6, 3.4, 3.8))
OFF = 0.35
#: Where the four fingers' joints are, across the hand.
JOINTS = (2.6, 0.0, -2.4, -4.5)


def oval(y, off):
    """The middle and the half sizes of the hand there, `off` cm over its skin."""
    table = np.array(HAND)
    return [np.interp(y, table[:, 0], table[:, k]) + (off if k > 2 else 0.0) for k in (1, 2, 3, 4)]


def sleeve(name, look, low, high, thick=0.45, off=OFF, detail=None, sides=20, every=1.5, power=2.5, flare=0.0):
    """A band round the hand from `low` to `high` along it, with an inside. `flare` cm it stands off at `high`. `detail(s, a, xyz)`: `s` cm from `low`."""
    def lay(run, t):
        y, up, _ = run
        x0, z0, a, b = oval(y, off + up + flare * np.clip((y - low) / (high - low), 0, 1) ** 2)
        angle = 2 * np.pi * (t - 0.25)
        c, s = np.cos(angle), np.sin(angle)
        k = (np.abs(c) ** power + np.abs(s) ** power) ** (-1 / power)
        return np.stack((x0[:, None] + a[:, None] * k * s, np.broadcast_to(y[:, None], (len(y), len(t))), z0[:, None] + b[:, None] * k * c), -1)

    middle, soft = (low + high) / 2, min(0.16, thick / 2)

    def way(step):
        """Round the band's cut: in the middle inside, out over the lower edge, along the outside and back in."""
        corner = [(middle, 0), (low + soft, 0), (low, soft), (low, thick - soft), (low + soft, thick), (high - soft, thick), (high, thick - soft), (high, soft), (high - soft, 0), (middle, 0)]
        rows = []
        for (y0, u0), (y1, u1) in zip(corner[:-1], corner[1:], strict=True):
            count = max(1, math.ceil(math.hypot(y1 - y0, u1 - u0) / step))
            rows += [(y0 + (y1 - y0) * k / count, u0 + (u1 - u0) * k / count) for k in range(count)]
        y, up = np.array([*rows, corner[-1]]).T
        return y, up, smooth(0.6 * thick, 0.95 * thick, up)

    run = way(FINE)
    around = 420
    fine = lay(run, np.arange(around) / around)
    long = np.linalg.norm(np.roll(fine, -1, 1) - fine, axis=2)
    a = np.cumsum(long, axis=1)
    more = dict(detail((run[0] - low)[:, None], a - a[:, -1:] / 2, fine)) if detail else {}
    height = np.broadcast_to(np.asarray(more.pop("h", 0.0), float), fine.shape[:2]) * run[2][:, None]
    fine = fine + normals(fine, True) * height[..., None]
    light = lay(way(every), np.arange(sides) / sides)
    return Part(name, look, fine, light, {k: np.broadcast_to(v, fine.shape[:2]) for k, v in more.items()}, None, seams=(sides // 2,), sharp=60.0)


def wound(pitch, seed, blood=0.0, slant=1.0):
    """The `detail` of a strip wound round and round, each turn over the last and none quite like it."""
    def detail(s, a, xyz):
        turns = a / np.maximum(np.ptp(a, axis=1, keepdims=True), 1e-6)
        q = s / pitch + slant * turns + 0.22 * cloud(a, seed, 5.0) + 0.1 * cloud(s + 2 * a, seed + 1, 1.7)
        n, f = np.floor(q), q % 1.0
        fold = np.abs(np.sin(2.2 * a + 3 * cloud(n * 7 + s, seed + 2, 2.0))) ** 8
        out = {"h": 0.17 * f**1.4 - 0.09 - 0.10 * (1 - smooth(0.0, 0.07, f)) - 0.03 * fold, "deep": 0.95 * (1 - smooth(0.0, 0.10, f)) + 0.25 * fold, "tint": 0.4 * cloud(n, seed + 3, 1.0) + 0.25 * smooth(0.4, 1.0, f)}
        if blood:
            # OLD BLOOD, darkest over the fingers' joints
            near = 1 - smooth(-5.0, 4.0, xyz[..., 1])
            out["blood"] = np.clip(blood * (0.25 + near + 0.9 * cloud(s * 1.4 + 1.8 * a, seed + 4, 3.0)), 0, 1)
        return out
    return detail


def across_back(name, look, y0, y1, wide, detail=None, lift=0.62):
    """A strip that crosses the back of the hand from the little finger's side to the thumb's."""
    t = np.linspace(0, 1, 9)
    line = []
    for q in t:
        y = y0 + (y1 - y0) * q
        x0, z0, a, b = oval(y, OFF + lift)
        angle = math.radians(200 - 220 * q)
        c, s = math.cos(angle), math.sin(angle)
        k = (abs(c) ** 2.5 + abs(s) ** 2.5) ** (-1 / 2.5)
        line.append((x0 - a * k * abs(s), y, z0 + b * k * c))
    return bar(name, look, line, wide, 0.2, power=4, sides=8, every=1.2, flat=(-1, 0, 0), ends=(0.1, 0.1), detail=detail)


def tail(name, look, points, wide, seed, blood=0.0):
    """A loose end that hangs."""
    return bar(name, look, points, [(0, wide), (0.7, 0.9 * wide), (1, 0.55 * wide)], 0.1, power=4, sides=8, every=1.3, flat=(-1, 0, 0), ends=(0.05, 0.05),
               detail=lambda s, a, xyz: {"tint": 0.5 * cloud(s, seed, 2.0), "blood": np.clip(blood * (0.5 + s / 9), 0, 1)})


def over_front(name, look, z0, z1, wide, detail=None):
    """A strip that runs from the back of the hand over the front of the fingers into the palm."""
    line = [(-5.75, 0.8, z0), (-6.15, -2.4, z0), (-4.4, -5.2, 0.5 * (z0 + z1)), (-1.4, -5.9, 0.5 * (z0 + z1)), (1.4, -5.0, z1), (2.9, -2.4, z1), (2.6, 0.0, z1)]
    return bar(name, look, line, wide, 0.26, power=4, sides=8, every=1.1, flat=(-1, 0, 0), ends=(0.1, 0.1), detail=detail)


def held_bar(look="iron", skin="strap", back=False):
    """What the fingers close round, and its two arms: round the hand to the front, or to the plate on its `back`."""
    out = [turned("palm bar", skin, [(0.95, -5.6), (1.15, -2.6), (1.15, 2.0), (0.95, 4.6)], sides=10, detail=grip_strap(1.3, 7))]
    for k, z in enumerate((-6.0, 4.9)):
        line = [(0.6, 0.2, z), (-2.4, 0.2, z * 1.04), (-4.9, 0.3, z * 0.9), (-6.0, 0.4, z * 0.62)] if back else [(0.4, 0.2, z), (-0.6, -2.8, z * 1.02), (-2.0, -5.4, z * 0.98)]
        out.append(bar(f"arm {k}", look, line, 0.62, 0.42, power=3, sides=8, every=1.3, flat=(0, 1, 0) if back else (0, 0, 1)))
    return out


def rivet(name, look, at, r=0.45):
    x, y, z = at
    return turned(name, look, [(0.001, -0.42), (0.6 * r, -0.36), (r, -0.1), (r, 0.3)], at=(x, y, z), axis="x", sides=8)


def soaked(seed):
    return lambda s, a, xyz: {"blood": np.clip(0.8 + 0.5 * cloud(s + a, seed, 2.5), 0, 1), "tint": 0.4 * cloud(s, seed + 1, 2.0), "h": 0.05 * cloud(2 * a, seed + 2, 1.0)}


def fist():
    """Strips of leather round the joints and the wrist: a brawler's hands."""
    return [sleeve("joints", "leather", -4.7, 1.0, 0.5, detail=wound(1.7, 601)), over_front("front 1", "strap", 1.2, 0.6, 1.9, grip_strap(60.0, 9)), over_front("front 2", "strap", -2.2, -2.2, 1.9, grip_strap(60.0, 11)), sleeve("wrist", "leather", 5.4, 12.0, 0.5, detail=wound(1.7, 602, slant=-1.0)),
            across_back("cross", "strap", -0.4, 7.4, 0.95, detail=grip_strap(60.0, 5)), across_back("cross back", "strap", 7.6, -0.2, 0.95, detail=grip_strap(60.0, 6), lift=0.8),
            tail("end", "strap", [(-3.4, 9.6, -4.1), (-3.3, 10.4, -6.0), (-2.7, 10.2, -8.0), (-2.9, 11.0, -9.6)], 0.7, 603)]


def blood_wraps():
    """Linen that has drunk: stiff and dark over the joints, with torn ends that hang."""
    return [sleeve("joints", "linen", -4.8, 1.4, 0.55, detail=wound(1.25, 611, 0.95)), over_front("front 1", "linen", 1.3, 0.7, 2.0, soaked(9)), over_front("front 2", "linen", -2.2, -2.3, 2.0, soaked(11)), sleeve("wrist", "linen", 5.0, 12.6, 0.6, detail=wound(1.35, 612, 0.55, -1.0)),
            across_back("cross", "linen", 0.2, 7.0, 1.15, detail=soaked(15)), across_back("cross back", "linen", 7.2, 0.2, 1.1, detail=lambda s, a, xyz: {"blood": 0.45 + 0.4 * cloud(s, 8, 2.5)}, lift=0.8),
            tail("end 1", "linen", [(-3.6, 9.4, -4.0), (-3.7, 10.2, -6.6), (-2.7, 9.8, -9.4), (-3.4, 11.0, -12.6), (-2.6, 10.8, -15.0)], 0.95, 613, 0.8),
            tail("end 2", "linen", [(-2.4, 11.0, -4.2), (-1.8, 12.0, -6.8), (-2.4, 12.8, -9.0), (-1.6, 12.6, -11.0)], 0.8, 614, 0.6)]


def knuckles():
    """A bar of iron over the joints with a blunt pyramid for each of them."""
    out = [*held_bar("iron"), bar("front", "iron", [(-1.6, -5.3, -6.3), (-2.9, -6.0, -3.4), (-3.2, -6.3, 0.0), (-2.9, -6.0, 3.0), (-1.9, -5.4, 5.2)], 1.55, 0.8, power=3.5, sides=10, every=1.4, flat=(0, -1, 0),
                              detail=lambda s, a, xyz: {"h": 0.05 * cloud(s + 2 * a, 21, 1.1), "deep": 0.4 * smooth(0.2, 0.9, cloud(s + a, 22, 2.0))})]
    for k, z in enumerate(JOINTS):
        y = -6.5 + 0.045 * (z + 0.6) ** 2
        out.append(turned(f"stud {k}", "blade", [(1.32, -0.5), (1.3, 0.1), (0.5, 1.9), (0.001, 2.15)], at=(-3.0, y, z), axis="y", sides=4, sharp=30, detail=lambda s, a, xyz: {"cut": 0.5 + 0.5 * smooth(1.0, 2.6, s)}))
    out += [sleeve("wrist", "strap", 5.6, 11.0, 0.5, detail=wound(2.6, 621)), bar("buckle strap", "leather", [(-4.9, 5.4, 0.2), (-5.8, 1.6, 0.0), (-6.0, -2.4, 0.0), (-4.3, -5.8, 0.0)], 1.5, 0.22, power=4, sides=8, every=1.4, flat=(-1, 0, 0)),
            *[rivet(f"rivet {k}", "iron", (-6.15, y, z)) for k, (y, z) in enumerate(((1.4, 0.75), (1.4, -0.75), (-1.8, 0.75), (-1.8, -0.75)))],
            sleeve("wrist ring", "iron", 5.0, 6.3, 0.75, off=0.5, detail=grip_cord(0.9))]
    return out


def claws():
    """Three long hooked blades over the back of the hand, toothed on their inner side."""
    out = [*held_bar("black", back=True), bar("back plate", "iron", [(-5.2, 6.2, 0.0), (-5.9, 3.0, 0.0), (-6.2, -1.0, 0.0), (-5.9, -4.4, 0.0)], [(0, 1.6), (0.4, 3.0), (0.8, 3.9), (1, 3.7)], 0.42, power=4, sides=12, every=1.5, flat=(-1, 0, 0),
                                detail=lambda s, a, xyz: {"h": 0.05 * cloud(s + 2 * a, 31, 1.2) - 0.09 * np.exp(-((np.abs(xyz[..., 2]) - 1.4) / 0.16) ** 2), "deep": np.exp(-((np.abs(xyz[..., 2]) - 1.4) / 0.22) ** 2)}),
           sleeve("wrist", "leather", 5.2, 12.4, 0.55, detail=wound(1.9, 631), flare=0.4), sleeve("wrist ring", "iron", 6.8, 8.2, 0.55, off=0.75, detail=grip_cord(1.0))]
    for k, (z, long) in enumerate(((2.9, 0.92), (0.0, 1.0), (-2.9, 0.9))):
        line = np.array([(-6.0, 0.6, z), (-6.7, -5.0, z), (-6.4, -5 - 8 * long, 1.12 * z), (-4.4, -5 - 15 * long, 1.22 * z), (-0.8, -5 - 20.5 * long, 1.26 * z)])
        out.append(bar(f"claw {k}", "blade", line, [(0, 1.0), (0.2, 1.25), (0.5, 1.15), (0.8, 0.75), (1, 0.04)], [(0, 0.42), (0.6, 0.34), (1, 0.04)], power=1.35, sides=8, every=1.6, flat=(0, 0, 1), ends=(0.2, 0),
                       detail=lambda s, a, xyz: {"cut": smooth(5.0, 9.0, s) * (0.55 + 0.45 * smooth(0.2, 0.9, np.abs(np.sin(2 * np.pi * a / np.maximum(np.ptp(a, axis=1, keepdims=True), 1e-6))))), "h": 0.03 * cloud(s + 2 * a, 33, 0.9), "deep": 0.5 * smooth(0.35, 0.9, cloud(s + a, 34, 1.8))}))
        for n, q in enumerate((0.42, 0.56, 0.70)):
            at = np.array([np.interp(q, np.linspace(0, 1, 5), line[:, j]) for j in range(3)])
            out.append(spike(f"tooth {k} {n}", "blade", [at + (0.5, 0, 0), at + (1.9, 0.5, 0), at + (2.7, 1.9, 0)], 0.5, flat=0.55, sides=6, every=1.4))
        out.append(rivet(f"rivet {k}", "iron", (-6.7, 1.2, 0.8 * z), 0.6))
    return out


def cestus():
    """A boxer's glove of thongs under a block of iron, and on the back of the hand a shield of black iron with grown gold."""
    out = [sleeve("glove", "red leather", -5.0, 6.8, 0.75, detail=wound(1.6, 641), power=2.7), sleeve("cuff", "red leather", 6.0, 13.0, 0.6, detail=wound(1.6, 642, slant=-1.0), flare=0.9),
           turned("palm bar", "strap", [(0.95, -5.4), (1.15, 0), (0.95, 4.4)], sides=8, detail=grip_strap(1.3, 7)),
           # THE HEAD: broad and heavy, wider than the hand
           bar("head", "iron", [(-1.4, -5.5, -6.9), (-2.2, -6.4, -4.0), (-2.4, -6.7, -0.6), (-2.2, -6.4, 2.8), (-1.5, -5.6, 5.8)], [(0, 2.6), (0.12, 3.5), (0.88, 3.5), (1, 2.6)], [(0, 1.3), (0.2, 1.9), (0.8, 1.9), (1, 1.3)], power=4, sides=14, every=1.5, flat=(0, -1, 0),
               detail=lambda s, a, xyz: {"h": 0.07 * cloud(s + 2 * a, 41, 1.5) - 0.10 * np.exp(-((np.abs(xyz[..., 0] + 2.4) - 2.5) / 0.15) ** 2), "deep": np.exp(-((np.abs(xyz[..., 0] + 2.4) - 2.5) / 0.22) ** 2)}),
           bar("shield", "black", [(-5.6, 6.4, 0.0), (-6.5, 3.0, 0.0), (-6.9, -0.6, 0.0), (-6.4, -5.2, 0.0)], [(0, 0.9), (0.35, 3.0), (0.75, 4.0), (1, 3.7)], 0.5, power=4, sides=14, every=1.4, flat=(-1, 0, 0), detail=filigree(12.0, 6.6, 647)),
           sleeve("cuff rim", "gold", 12.4, 13.6, 0.55, off=1.35, detail=grip_cord(0.9)), sleeve("wrist band", "gold", 6.4, 7.6, 0.5, off=1.0, detail=grip_cord(0.8))]
    for k, z in enumerate((-5.0, -2.2, 0.8, 3.8)):
        y = -8.15 + 0.04 * (z + 0.6) ** 2
        out.append(turned(f"boss {k}", "iron", [(1.45, -0.9), (1.4, -0.1), (1.0, 0.8), (0.45, 1.25), (0.001, 1.35)], at=(-2.5, y, z), axis="y", sides=10, soft=False, detail=lambda s, a, xyz: {"cut": 0.55 * smooth(0.9, 2.6, s)}))
        out.append(turned(f"boss ring {k}", "gold", [(1.5, -0.35), (1.78, -0.3), (1.8, 0.1), (1.5, 0.2)], at=(-2.5, y + 0.15, z), axis="y", sides=12))
    return out


RECIPES = {"Weapon_Fist": (fist, 512), "Weapon_Fist_Knuckles": (knuckles, 512), "Weapon_Fist_Claws": (claws, 1024), "Weapon_Fist_Cestus": (cestus, 1024), "Weapon_Fist_Blood_Wraps": (blood_wraps, 512)}
