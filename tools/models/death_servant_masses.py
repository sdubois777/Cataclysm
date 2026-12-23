"""The solid pieces of Death's servants as volumes: what grew or was pressed together, and is no single bone. Numbers only, no Blender in here.

A `Mass` is a field and what has to be known to make a light skin of it: its part of the picture, its triangles, and the bones it hangs on.
`death_servant_models.py` turns it into corners and joins them to the servant's other pieces. The directions are those of
`death_body_shapes.py`: the front is -Y, the left hand is at +X, in centimetres of a body of 180.
"""

from __future__ import annotations

from dataclasses import dataclass

import numpy as np
from death_body_shapes import BONES, at, spine_line
from field import Ball, Field, Tube, bone_weights, noise, spline


@dataclass
class Mass:
    name: str
    field: Field
    box: str
    most: int  # triangles
    bone: str | None = None  # the one bone it hangs on; None: a corner hangs on the bones its shapes name
    dark: float = 0.0  # how black with earth all of it is
    rough: float = 0.5  # how far lumps stand out of the smooth volume

    def hung(self, points):
        """For each corner its first bone, its second, and the share of the second."""
        count = len(points)
        if self.bone:
            k = np.full(count, BONES.index(self.bone))
            return k, k, np.zeros(count)
        names, share = bone_weights(self.field.hung, points, 2.2, 2)
        order = np.argsort(-share, axis=1)
        number = np.array([BONES.index(n) for n in names])
        rows = np.arange(count)
        if len(names) == 1:
            return number[order[:, 0]], number[order[:, 0]], np.zeros(count)
        return number[order[:, 0]], number[order[:, 1]], share[rows, order[:, 1]]

    def black(self, points, away):
        """How dark a corner is, 0 to 1: earth lies in every fold, and what looks up is washed clean."""
        open_ = self.field.shade(points, away)
        deep = np.clip(1.25 * (1 - open_) - 0.12, 0, 1)
        return np.clip(np.maximum(deep, self.dark) + 0.22 * noise(points, 6.0, 71) - 0.28 * np.clip(away[:, 2], 0, 1) * (1 - self.dark), 0, 0.92)


SPINE = ("pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01")


def of_height(joints, z):
    """The bone of the back that a height belongs to."""
    found = SPINE[0]
    for name in SPINE:
        if joints[name][2] - 1.5 <= z:
            found = name
    return found


def turned(yaw=0.0, pitch=0.0, roll=0.0):
    """Turned about the upright line, then nodding forward, then leaning to its right."""
    a, b, c = np.radians((yaw, pitch, roll))
    z = np.array(((np.cos(a), -np.sin(a), 0), (np.sin(a), np.cos(a), 0), (0, 0, 1)))
    x = np.array(((1, 0, 0), (0, np.cos(b), -np.sin(b)), (0, np.sin(b), np.cos(b))))
    y = np.array(((np.cos(c), 0, np.sin(c)), (0, 1, 0), (-np.sin(c), 0, np.cos(c))))
    return z @ x @ y


def behind(solid, x, z, far=34.0):
    """How far behind the middle the surface of these volumes lies, seen from the back, at each place; where there is none, as beside it."""
    y = np.arange(far, -24.0, -0.5)
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float))
    points = np.stack(np.broadcast_arrays(x[..., None], y, z[..., None]), -1)
    inside = np.zeros(points.shape[:-1], bool)
    for one in solid:
        low, high = one.field.low, one.field.low + one.field.step * (one.field.size - 1)
        here = ((points >= low) & (points <= high)).all(-1)
        inside |= here & (one.field.at(points) < 0)
    first = np.where(inside.any(-1), y[np.argmax(inside, -1)], np.nan)
    for _ in range(max(first.shape)):
        empty = np.isnan(first)
        if not empty.any():
            break
        around = np.pad(first, 1, constant_values=np.nan)
        near = np.stack((around[1:-1, :-2], around[1:-1, 2:], around[:-2, 1:-1], around[2:, 1:-1]))
        known = ~np.isnan(near)
        first = np.where(empty & known.any(0), np.where(known, near, 0).sum(0) / np.maximum(known.sum(0), 1) - 1.2, first)
    return first


def outermost(solid, middle, ways, far=26.0):
    """How far from `middle` the surface of these volumes lies in each direction, coming from outside; where there is none, a little less than beside it."""
    t = np.arange(far, 0.5, -0.4)
    points = middle[..., None, :] + ways[..., None, :] * t[:, None]
    inside = np.zeros(points.shape[:-1], bool)
    for one in solid:
        low, high = one.field.low, one.field.low + one.field.step * (one.field.size - 1)
        inside |= ((points >= low) & (points <= high)).all(-1) & (one.field.at(points) < 0)
    first = np.where(inside.any(-1), t[np.argmax(inside, -1)], np.nan)
    while np.isnan(first).any():
        around = np.pad(first, 1, constant_values=np.nan)
        near = np.stack((around[1:-1, :-2], around[1:-1, 2:], around[:-2, 1:-1], around[2:, 1:-1]))
        known = ~np.isnan(near)
        first = np.where(np.isnan(first) & known.any(0), np.where(known, near, 0).sum(0) / np.maximum(known.sum(0), 1) - 0.4, first)
    return first


# the bone reaper --------------------------------------------------------------------------------------------------------------------

#: The chests of four dead: where the middle of each lies (side, forward, up), how it is turned, its size, and which ribs broke off short.
CAGES = (
    ((8.5, 1.5, 133.0), (24, 8, -13), 0.86, ((1, 1), (5, 1))),
    ((-9.5, 0.5, 130.5), (-30, 4, 17), 0.88, ((0, -1), (3, -1), (6, -1))),
    ((1.0, 1.0, 114.0), (9, -9, 5), 0.74, ((2, 1), (6, 1), (4, -1))),
    ((5.0, -11.0, 140.0), (150, -38, -12), 0.76, ((1, -1), (4, 1))),
)
HUMP = (11.5, -11.0, 150.5)


def a_cage(field, place, matrix, size, broken, rng):
    """One dead man's chest: his backbone, eight pairs of ribs and the breastbone, all bent a little."""
    put = lambda line: np.asarray(line) @ matrix.T * size + place  # noqa: E731
    ends = []
    for k in range(8):
        t = k / 7
        high = 14.5 - 27.0 * t
        wide = 7.6 + 7.4 * np.sin(np.pi * (0.13 + 0.62 * t))
        deep = np.interp(k, (0, 3, 7), (7.4, 10.0, 9.4))
        for side in (-1, 1):
            end = np.interp(k, (0, 5, 6, 7), (171, 169, 142, 108)) + rng.uniform(-5, 5)
            if (k, side) in broken:
                end = rng.uniform(58, 98)
            a = np.radians(np.linspace(8, end, 8))
            line = at(side * wide * np.sin(a), deep * (0.92 - np.cos(a)) - 8.0, high - (5.0 + 5.0 * t) * (1 - np.cos(a)) / 2 + rng.uniform(-0.9, 0.9) + 0.9 * np.sin(a * 2 + k))
            field.add(Tube(put(line), np.array((1.5, 1.15, 1.05, 1.15, 1.2, 1.2, 1.1, 0.85)) * rng.uniform(0.9, 1.15)), 0.9)
            if k in (0, 3, 5) and end > 150:
                ends.append(line[-1])
    middle = np.array(ends).reshape(-1, 3)
    middle = middle[np.argsort(-middle[:, 2])]
    if len(middle) > 2:
        field.add(Tube(put(middle[[0, len(middle) // 2, -1]] * (0.2, 1, 1)), np.array((1.9, 1.5, 1.2))), 1.2)
    z = np.arange(15.5, -14.5, -3.4)
    for h in z:
        root = at(0.5 * np.sin(h), -8.6, h)
        field.add(Ball(put(root), np.array((2.6, 2.4, 1.35)) * size), 1.0)
        field.add(Tube(put(np.array((root, root + at(0.3, -5.0, -2.6)))), (1.2, 0.6)), 0.8)


def reaper_masses(joints) -> list[Mass]:
    rng = np.random.default_rng(5301)
    j, out = joints, []
    # TWO BACKBONES WOUND INTO ONE, from the hips into the neck. They stay to be seen between the hips and the chest.
    f = Field((-18, -16, 88), (18, 26, 162), 0.6)
    z = np.arange(94.0, 156.0, 3.5)
    lines = []
    for n in (0, 1):
        turn = 1.9 * np.pi * (z - 94) / 62 + np.pi * n + 0.5
        far = np.interp(z, (94, 104, 140, 156), (3.7, 3.9, 3.2, 1.8))
        line = spine_line(j, z) + at(far * np.cos(turn), 0.75 * far * np.sin(turn), 0)
        lines.append(line)
        for k, p in enumerate(line):
            bone = of_height(j, p[2])
            f.add(Ball(p, (3.1, 2.9, 1.45), rng.uniform(-9, 9, 3)), 0.9, bone)
            way = at(0.75 * np.cos(turn[k]), -0.9, -0.42 + rng.uniform(-0.2, 0.2))
            f.add(Tube(np.array((p, p + way * 4.6, p + way * rng.uniform(6.5, 9.5))), (1.35, 0.95, 0.45)), 0.9, bone)
            for side in (-1, 1):
                f.add(Tube(np.array((p, p + at(side * rng.uniform(4.0, 5.4), -0.8, 0.7))), (1.0, 0.6)), 0.8, bone)
        f.add(Tube(line, 1.7), 1.0)
    for side in (-1, 1):  # the rims of the hips
        f.add(Tube(at(side * np.array((3.0, 7.4, 11.4, 12.6, 10.6)), np.array((-6.2, -5.2, -0.4, 5.6, 9.6)), np.array((100.4, 105.2, 105.8, 102.4, 97.0)) + side * 0.8), (1.6, 1.8, 2.0, 1.9, 1.5)), 1.2, "pelvis")
    out.append(Mass("spines", f, "bone", 1040, None, 0.05, 0.35))
    # DRIED SINEWS from the rim of the hips up into the ribs: nothing in its middle is hollow.
    f = Field((-24, -22, 82), (24, 24, 136), 0.7)
    for k, (x, y, x2, y2) in enumerate(((11, 5, 9, 7), (-12, 4, -8, 8), (6, 9, 3, 9), (-5, 8, -7, 6), (12, -5, 8, -7), (-11, -6, -9, -5), (-1, 7, 5, 8))):
        low, high = at(x, y, 101.0), at(x2, y2, 119.0 + 2 * np.sin(k * 2.1))
        middle = (low + high) / 2 * (0.52, 0.55, 1) + at(rng.uniform(-1, 1), 0.5, 0)
        line = spline((low, middle, high), 9)
        for a, b, r in zip(line[:-1], line[1:], np.abs(np.linspace(-1, 1, 8)) * 1.5 + 1.0, strict=True):
            f.add(Tube(np.array((a, b)), r * rng.uniform(0.85, 1.15)), 2.2, of_height(j, (a[2] + b[2]) / 2))
    core = spine_line(j, np.linspace(93, 123, 8)) + at(0, 1.0, 0)
    for a, b, r in zip(core[:-1], core[1:], (6.4, 5.4, 4.6, 4.2, 4.6, 5.6, 7.0), strict=True):
        f.add(Tube(np.array((a, b)), r), 3.0, of_height(j, (a[2] + b[2]) / 2))
    out.append(Mass("sinews", f, "hide", 460, None, 0.45, 0.8))
    # THE CHESTS, and the black earth they were pressed into.
    f = Field((-34, -28, 92), (34, 34, 164), 0.62)
    for place, turn, size, broken in CAGES:
        a_cage(f, at(*place), turned(*turn), size, broken, rng)
    out.append(Mass("chests", f, "bone", 2460, "spine_05", 0.0, 0.3))
    f = Field((-28, -22, 96), (28, 30, 160), 0.9)
    for place, turn, size, _ in CAGES:
        f.add(Ball(at(*place), np.array((12.2, 8.6, 13.0)) * size, (0, 0, turn[0])), 4.0)
    f.add(Ball(at(*HUMP), (11.0, 10.0, 9.0)), 5.0)
    f.add(Ball(at(-13.0, -4.0, 142.0), (8.0, 7.0, 6.5)), 5.0)
    out.append(Mass("earth", f, "earth", 330, "spine_05", 0.30, 1.9))
    f = Field((-18, -18, 84), (18, 18, 108), 0.9)
    f.add(Ball(at(0, 2.0, 96), (10.5, 8.0, 6.5)), 3.0)
    f.add(Ball(at(3, 3.0, 91), (6.0, 5.5, 4.5)), 3.0)
    out.append(Mass("lap", f, "earth", 110, "pelvis", 0.35, 1.6))
    return out


# the husk ----------------------------------------------------------------------------------------------------------------------------


def dried_trunk(f, j, rng):
    """The trunk of one starved body from the shoulders to the hips: every rib stands out, and where the belly was is only the backbone."""
    back = lambda z: spine_line(j, z)  # noqa: E731
    # THE CHEST: a narrow core, and each rib stands out of it.
    for z, r in ((143, (9.5, 6.0, 6.5)), (134, (11.5, 7.6, 8.0)), (125, (11.0, 7.4, 7.0))):
        f.add(Ball(back(z) + at(0, 7.2, 0), r), 5.0, "spine_05" if z > 128 else "spine_04")
    for k in range(9):
        t = k / 8
        high = 147.0 - 29.0 * t
        wide = 7.8 + 7.2 * np.sin(np.pi * (0.13 + 0.62 * t))
        deep = np.interp(k, (0, 3, 8), (7.0, 9.4, 8.6))
        for side in (-1, 1):
            a = np.radians(np.linspace(22, np.interp(k, (0, 5, 6, 7, 8), (165, 160, 140, 112, 88)), 8))
            line = at(side * wide * np.sin(a), -back(high)[1] + deep * (0.92 - np.cos(a)), high - (5.0 + 5.5 * t) * (1 - np.cos(a)) / 2 + rng.uniform(-0.5, 0.5))
            f.add(Tube(line, np.array((1.0, 1.15, 1.2, 1.2, 1.2, 1.15, 1.0, 0.7))), 1.3, "spine_05" if k < 6 else "spine_04")
    # THE SHOULDER BLADES stand off like wings; the collar bones lie bare under the skin.
    for s, side in (("l", 1), ("r", -1)):
        arm = j[f"upperarm_{s}"]
        blade = back(138.0) + at(side * 10.2, -2.6, 0)
        f.add(Ball(blade, (5.6, 1.6, 8.6), (0, side * 14, side * -26)), 1.6, f"clavicle_{s}")
        f.add(Tube(np.array((blade + at(-side * 4.0, -1.4, 5.0), blade + at(side * 3, -2.0, 7.4), arm + at(0, -1.6, 2.8))), (1.0, 1.3, 1.6)), 1.6, f"clavicle_{s}")
        f.add(Tube(np.array((at(side * 1.8, 7.2, 147.5), at(side * 9.0, 7.4, 149.5), arm + at(-side * 1.5, 1.0, 3.2))), (1.2, 1.0, 1.5)), 1.6, f"clavicle_{s}")
        f.add(Ball(arm, (3.7, 3.7, 4.0)), 2.6, f"upperarm_{s}")
        f.add(Tube(np.array((arm + at(-side * 2, 3.0, 0), at(side * 9.5, 9.0, 138.0))), (1.7, 1.0)), 2.6, "spine_05")
    # WHERE THE BELLY WAS: skin on the backbone, two cords, and the rims of the hips.
    for z, r in ((119, 5.0), (112, 3.9), (106, 4.2), (100, 5.6)):
        f.add(Ball(back(z) + at(0, 2.6, 0), (r * 1.35, r, 5.5)), 3.6, of_height(j, z))
    for side in (-1, 1):
        f.add(Tube(spline((at(side * 6.5, 9.5, 121.0), at(side * 5.0, 3.6, 110.0), at(side * 6.5, 6.0, 98.0)), 7), (1.1, 1.0, 0.9, 0.9, 0.9, 1.1, 1.3)), 2.0, "spine_02")
        f.add(Tube(at(side * np.array((3.0, 8.0, 12.2, 13.0, 11.0)), np.array((-6.0, -5.0, 0.0, 5.0, 8.6)), np.array((100.0, 104.4, 105.0, 102.0, 97.0))), (1.5, 1.7, 1.8, 1.7, 1.5)), 2.4, "pelvis")
    f.add(Ball(at(0, 0.5, 95.5), (9.0, 6.6, 6.4)), 4.0, "pelvis")


def dried_neck(f, j):
    back = lambda z: spine_line(j, z)  # noqa: E731
    # THE NECK with its cords.
    f.add(Tube(np.array((back(147), back(154) + at(0, 0.8, 0), j["head"] + at(0, 0.2, 1.5))), (3.6, 2.4, 2.9)), 2.4, "neck_01")
    for side in (-1, 1):
        f.add(Tube(np.array((at(side * 1.6, 6.4, 147.0), at(side * 3.0, 3.8, 154.0), j["head"] + at(side * 4.4, 0.4, 3.2))), (0.9, 0.8, 0.9)), 1.0, "neck_01")
        f.add(Tube(np.array((at(side * 8.5, -1.2, 149.0), at(side * 3.8, -1.4, 154.0), j["head"] + at(side * 3.4, -2.2, 3.4))), (1.1, 0.9, 0.9)), 1.4, "neck_01")


def husk_masses(joints) -> list[Mass]:
    """One starved body: the skin has dried onto every bone, and the belly is gone."""
    rng = np.random.default_rng(5302)
    j = joints
    f = Field((-64, -36, -3), (64, 26, 174), 0.8)
    back = lambda z: spine_line(j, z)  # noqa: E731
    dried_trunk(f, j, rng)
    # ITS RIGHT SHOULDER stands higher than its left: a lump of earth and matted linen lies on it.
    f.add(Ball(back(148.0) + at(-13.0, 0.5, 0), (8.0, 7.5, 5.6), (0, 18, 0)), 4.0, "clavicle_r")
    f.add(Ball(back(143.0) + at(-8.0, -2.0, 0), (6.5, 6.0, 7.0)), 4.0, "spine_05")
    dried_neck(f, j)
    # THE LIMBS: bone ends with next to nothing between them. The left forearm is bare bone.
    limbs = (("upperarm", "lowerarm", "lowerarm", (3.0, 2.5, 2.0, 1.9, 2.1, 2.9), 1.0), ("lowerarm", "hand", "hand", (2.8, 2.3, 1.9, 1.6, 1.5, 1.9), 0.7),
             ("thigh", "calf", "calf", (4.9, 4.2, 3.3, 2.7, 2.8, 4.1), 1.4), ("calf", "foot", "foot", (3.9, 3.1, 2.5, 1.9, 1.8, 2.6), 1.0))
    for s, side in (("l", 1), ("r", -1)):
        for first, last, _, thick, cord in limbs:
            if (first, s) in (("lowerarm", "l"), ("thigh", "r"), ("calf", "r")):  # bare bone, made in `husk`
                continue
            a, b = j[f"{first}_{s}"], j[f"{last}_{s}"]
            t = np.linspace(0, 1, 6)[:, None]
            line = a + (b - a) * t + at(0, 0.8 * np.sin(np.pi * t[:, 0]), 0)
            # THE RIGHT ARM IS THE HEAVY ONE: it dug the grave open, and the earth and the roots are still on it.
            # ITS LEFT LEG likewise: it stood in the ground up to the hip. The right one, which it drags, is bare bone.
            heavy = {"thigh": np.array((1.15, 1.4, 1.65, 1.7, 1.6, 1.35)), "calf": np.array((1.35, 1.75, 2.1, 2.3, 2.4, 2.0))}.get(first, 1.0) if s == "l" else 1.0
            heavy = {"upperarm": np.array((1.7, 1.75, 1.6, 1.55, 1.7, 1.6)), "lowerarm": np.array((1.7, 2.2, 2.6, 2.5, 2.2, 1.6))}.get(first, 1.0) if s == "r" else heavy
            thick = np.array(thick) * heavy
            f.add(Tube(line, thick * rng.uniform(0.90, 1.10, 6)), 2.0, f"{first}_{s}")
            if (s == "r") == (first in ("upperarm", "lowerarm")):
                for _ in range(6):
                    near, a_ = rng.uniform(0.1, 0.9), rng.uniform(0, 6.3)
                    f.add(Ball(a + (b - a) * near + at(np.cos(a_), np.sin(a_), 0) * np.interp(near, t[:, 0], thick) * 0.8, rng.uniform(1.7, 3.2, 3), rng.uniform(-60, 60, 3)), 1.2, f"{first}_{s}")
            for turn in rng.uniform(0, 6.3, 2):
                off = at(np.cos(turn), np.sin(turn), 0) * np.array(thick)[:, None] * 0.85
                f.add(Tube((line + off * np.array((0.7, 1, 1.05, 1, 0.9, 0.6))[:, None])[1:], cord * np.array((0.8, 1.0, 0.8, 0.6, 0.6))), 0.9, f"{first}_{s}")
        if s == "r":
            continue
        knee, heel = j[f"calf_{s}"], j[f"foot_{s}"]
        f.add(Ball(knee + at(0, 3.0, 0.5), (2.6, 2.0, 2.9)), 1.4, f"calf_{s}")
        f.add(Tube(np.array((heel + at(0, -4.0, -4.0), heel + at(side * 0.4, 3.0, -2.2), j[f"ball_{s}"] + at(0, -3.0, 2.2))), (2.0, 2.2, 1.5)), 1.8, f"foot_{s}")
    wrist = j["hand_r"]
    f.add(Ball(wrist + (j["middle_metacarpal_r"] - wrist) * 0.5, (2.4, 2.4, 2.2)), 1.5, "hand_r")
    # ITS BACK HAS BURST at the left of the backbone; the ribs there stand open.
    f.cut(Ball(back(130.0) + at(9.5, -1.0, 0), (5.2, 7.0, 11.0), (0, 8, 0)), 1.0)
    # HOLES: under the right ribs, over the left hip and in the right thigh; black inside.
    for place, r in ((at(-9.5, 9.0, 117.0), (5.5, 6.0, 4.6)), (at(8.0, 6.0, 101.0), (4.0, 4.5, 3.2)), (j["thigh_l"] + at(3.8, 3.0, -17.0), (2.2, 3.2, 5.0))):
        f.cut(Ball(place, r, rng.uniform(-20, 20, 3)), 0.8)
    return [Mass("body", f, "hide", 6000, None, 0.12, 0.9)]


# the barrow guard ----------------------------------------------------------------------------------------------------------------------

#: Where the earth of its barrow lies on its back: over the left shoulder, which carries the slab, higher than over the right.
MOUND = (6.0, -12.0, 147.0)


def guard_masses(joints) -> list[Mass]:
    """Half of its barrow still lies on it: a broad chest full of earth, and a mound on its back."""
    rng = np.random.default_rng(5303)
    j, out = joints, []
    back = lambda z: spine_line(j, z)  # noqa: E731
    f = Field((-34, -26, 100), (34, 26, 160), 0.62)
    a_cage(f, at(-0.5, 0.0, 131.0), turned(-5, 3, 3) @ np.diag((1.34, 1.0, 1.0)), 1.10, ((2, -1), (5, -1), (6, 1), (1, 1)), rng)
    out.append(Mass("chest", f, "bone", 1300, "spine_05", 0.10, 0.35))
    f = Field((-30, -28, 82), (30, 32, 160), 0.8)
    for z, r in ((143, (15.0, 7.0, 7.5)), (134, (16.5, 8.6, 8.5)), (125, (14.5, 8.4, 8.0))):
        f.add(Ball(back(z) + at(rng.uniform(-1, 1), 7.6, 0), r), 4.0, "spine_05" if z > 128 else "spine_04")
    for z, r in ((118, 8.4), (111, 7.4), (105, 7.6)):
        f.add(Ball(back(z) + at(0.6, 4.0, 0), (r * 1.25, r, 5.8)), 3.6, of_height(j, z))
    for side in (-1, 1):
        f.add(Tube(spline((at(side * 9.0, 9.0, 122.0), at(side * 7.6, 6.0, 111.0), at(side * 9.0, 7.0, 99.0)), 7), (2.0, 1.7, 1.5, 1.4, 1.5, 1.8, 2.2)), 2.0, "spine_02")
        f.add(Tube(at(side * np.array((3.0, 9.0, 14.0, 15.0, 13.0)), np.array((-6.5, -5.0, 0.0, 5.0, 9.0)), np.array((100.0, 105.0, 106.0, 102.5, 97.0))), (1.8, 2.1, 2.2, 2.1, 1.8)), 2.2, "pelvis")
        f.add(Tube(np.array((at(side * 3.0, -1.0, 148.0), at(side * 12.0, -2.0, 146.0), j[f"upperarm_{'l' if side > 0 else 'r'}"] + at(-side * 1.0, 0, 1.0))), (3.6, 3.8, 4.2)), 3.0, f"clavicle_{'l' if side > 0 else 'r'}")
    f.add(Ball(at(0, 1.5, 96.5), (13.5, 9.0, 7.5)), 4.0, "pelvis")
    f.add(Tube(np.array((back(147), back(154) + at(0, 0.6, 0), j["head"] + at(0, 0.0, 1.5))), (4.6, 3.6, 3.4)), 2.4, "neck_01")
    f.cut(Ball(at(-12.0, 13.0, 124.0), (6.0, 6.0, 6.5)), 1.0)
    out.append(Mass("sinews", f, "hide", 1500, None, 0.30, 0.9))
    f = Field((-32, -14, 118), (34, 38, 170), 0.85)
    f.add(Ball(at(*MOUND), (15.0, 10.0, 11.0), (0, 14, 0)), 5.0)
    f.add(Ball(at(-10.0, -9.0, 143.0), (11.5, 8.0, 8.5)), 5.0)
    f.add(Ball(at(12.5, -7.0, 151.0), (8.5, 8.0, 6.5)), 4.0)
    f.add(Ball(at(-1.0, -11.0, 130.0), (11.0, 6.5, 9.0)), 5.0)
    out.append(Mass("mound", f, "earth", 760, "spine_05", 0.26, 2.0))
    return out


# the skeletal mage ---------------------------------------------------------------------------------------------------------------------


def mage_masses(joints) -> list[Mass]:
    """A starved, narrow body: the left arm and the left leg are still wrapped and heavy, the right ones are bare bone."""
    rng = np.random.default_rng(5304)
    j = joints
    f = Field((-40, -32, -3), (62, 26, 174), 0.8)
    dried_trunk(f, j, rng)
    # NOTHING HOLLOW: what lies under the linen at the waist is earth and sinew.
    for z, r in ((117, 5.4), (110, 5.2), (103, 5.8)):
        f.add(Ball(spine_line(j, z) + at(0.4, 3.4, 0), (r * 1.3, r, 5.5)), 3.6, of_height(j, z))
    f.add(Ball(spine_line(j, 148.0) + at(8.5, -1.5, 0), (9.5, 7.0, 6.0), (0, -18, 0)), 4.0, "spine_05")
    f.add(Ball(spine_line(j, 141.0) + at(0.0, -3.0, 0), (9.0, 5.0, 7.5)), 4.0, "spine_05")
    dried_neck(f, j)
    for first, last, thick in (("upperarm", "lowerarm", (3.8, 4.1, 3.7, 3.4, 3.6, 3.7)), ("lowerarm", "hand", (3.6, 4.0, 3.7, 3.2, 2.8, 2.4)), ("thigh", "calf", (5.2, 5.6, 5.2, 4.6, 4.2, 4.7)), ("calf", "foot", (4.5, 5.0, 4.6, 3.9, 3.6, 3.6))):
        a, b = j[f"{first}_l"], j[f"{last}_l"]
        t = np.linspace(0, 1, 6)[:, None]
        f.add(Tube(a + (b - a) * t + at(0, 0.8 * np.sin(np.pi * t[:, 0]), 0), np.array(thick) * rng.uniform(0.92, 1.08, 6)), 2.0, f"{first}_l")
        for _ in range(4):
            near, turn = rng.uniform(0.1, 0.9), rng.uniform(0, 6.3)
            f.add(Ball(a + (b - a) * near + at(np.cos(turn), np.sin(turn), 0) * np.interp(near, t[:, 0], thick) * 0.8, rng.uniform(1.4, 2.6, 3), rng.uniform(-60, 60, 3)), 1.2, f"{first}_l")
    heel = j["foot_l"]
    f.add(Tube(np.array((heel + at(0, -4.0, -4.0), heel + at(0.4, 3.0, -2.2), j["ball_l"] + at(0, -3.0, 2.2))), (2.2, 2.5, 1.6)), 1.8, "foot_l")
    f.cut(Ball(at(-9.0, 10.0, 118.0), (5.0, 5.0, 5.0)), 0.8)
    return [Mass("body", f, "hide", 5200, None, 0.16, 0.8)]


MASSES = {"BarrowGuard": guard_masses, "BoneReaper": reaper_masses, "Husk": husk_masses, "SkeletalMage": mage_masses}
