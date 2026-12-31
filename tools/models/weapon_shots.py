"""What is shot and falls: an arrow and a crossbow's heavy bolt. A shot flies along +X (`ACataclysmProjectile::DrawBodyAs`), so these lie along X and
are drawn at the size the shot gives them. Their feathers are plates that cross, because the camera looks at them from above and from the side."""

from __future__ import annotations

import numpy as np
from weapon_kit import bar, cloud, turned
from weapon_recipes import grip_cord

#: +Z, along which they are made, becomes +X.
ALONG_X = ((0, 0, 1), (0, 1, 0), (-1, 0, 0))


def lying(parts):
    return [part.moved(turn=ALONG_X) for part in parts]


def feathers(low, long, wide, look, count, thick=0.14):
    out = []
    for k in range(count):
        a = 2 * np.pi * k / count + np.pi / 2
        c, s = np.cos(a), np.sin(a)
        line = [(0.3 * c, 0.3 * s, low), (0.42 * wide * c, 0.42 * wide * s, low + 0.12 * long), (0.45 * wide * c, 0.45 * wide * s, low + 0.45 * long), (0.3 * c, 0.3 * s, low + long)]
        across = [(0, 0.3), (0.15, 0.5 * wide), (0.6, 0.42 * wide), (1, 0.1)]
        out.append(bar(f"feather {k}", look, line, across, thick, power=3, sides=6, every=1.6, ends=(0.05, 0.05), flat=(-s, c, 0),
                       detail=lambda s, a, xyz: {"h": 0.03 * np.sin(9 * (s + 0.8 * np.abs(a))), "deep": 0.5 * (np.abs(np.sin(4.5 * (s + 0.8 * np.abs(a)))) < 0.2), "tint": 0.5 * cloud(s + a, 7, 2.0)}))
    return out


def arrow():
    return lying([bar("shaft", "wood", [(0, 0, -40), (0, 0, 33)], 0.62, 0.62, sides=8, every=9.0, ends=(0.2, 0.1), curve=False),
                  bar("head", "blade", [(0, 0, 31), (0, 0, 34), (0, 0, 43)], [(0, 0.75), (0.24, 0.8), (0.3, 2.3), (0.36, 2.1), (1, 0.05)], [(0, 0.75), (0.24, 0.8), (0.3, 0.7), (1, 0.05)], power=1.4, sides=8, every=1.4, ends=(0.1, 0), curve=False),
                  turned("binding", "strap", [(0.7, -1.6), (0.85, -1.2), (0.85, 1.2), (0.7, 1.6)], at=(0, 0, 30.5), sides=8, detail=grip_cord(0.5)), *feathers(-38, 15, 3.4, "linen", 3)])


def heavy_bolt():
    return lying([bar("shaft", "wood", [(0, 0, -34), (0, 0, 24)], 1.35, 1.35, sides=10, every=8.0, ends=(0.4, 0.2), curve=False),
                  bar("head", "iron", [(0, 0, 21), (0, 0, 27), (0, 0, 41)], [(0, 1.6), (0.3, 1.7), (0.42, 3.6), (1, 0.08)], [(0, 1.6), (0.3, 1.7), (0.42, 3.0), (1, 0.08)], power=1.25, sides=8, every=1.6, ends=(0.2, 0), curve=False, detail=lambda s, a, xyz: {"h": 0.05 * cloud(s + 2 * a, 5, 1.4)}),
                  *[turned(f"band {z}", "iron", [(1.4, -0.9), (1.75, -0.7), (1.75, 0.7), (1.4, 0.9)], at=(0, 0, z), sides=10) for z in (19.0, -13.0)], *feathers(-32, 17, 5.0, "leather", 3, 0.3)])


RECIPES = {"Shot_Arrow": (arrow, 512), "Shot_Bolt": (heavy_bolt, 512)}
