"""The arch of Portal Unleashing: a broken stone arch, teeth on its inner side, and a tear between its pillars out of which creatures come.

Lengths are centimetres, z is up, its zero lies on the floor in its middle and its front looks toward +x. After the page of looks the owner approved on 2026-12-23:
before a creature comes an eye looks out of the tear, then two arms push it apart. It is never destroyed. The tear is two curtains of skin, each with its zero in
the pillar it grows from, and it has a shape of its own for each state: shut, bulged open round the eye, and torn wide by the hands.
"""

from __future__ import annotations

import functools

import numpy as np
from demon_parts import AHEAD, LEFT, Block, Dark, Rock
from field import noise
from placed_parts import limb, rows_and_columns
from void_arch_surfaces import STRIPS
from war_parts import turn, unit

NOWHERE = (0, 0, 0)


class Torn(Dark):
    """Built as the Demonic stones are, in the Void's own pictures."""

    strips = STRIPS


#: The opening: half its width, where the arch begins, and where a curtain grows out of the stone.
INNER, SPRING, ROOT = 98.0, 166.0, 100.0
#: Where the hands hold: no two at the same height.
HANDS = {1: 176.0, -1: 138.0}
#: How far up the eye looks: to the camera, which stands at 60 degrees over the floor.
LOOKS_UP = 47.0
EYE_HIGH = 164.0
LIT_CM = 14.0
#: Half the tear's width in each state: at its widest, how high that is, and how far up and down it stays open.
TEAR = {"shut": (6.5, 130.0, 120.0), "bulged": (27.0, EYE_HIGH, 66.0), "pushed": (60.0, 150.0, 118.0)}


def outline(z):
    """Half the width of the opening at this height."""
    z = np.asarray(z, float)
    return np.where(z < SPRING, INNER, np.sqrt(np.maximum(INNER**2 - np.maximum(z - SPRING, 0) ** 2, 1)))


def on_arch(s, more=0.0):
    """A place on the opening's edge, `s` 0 at the foot of the right pillar (-y), 1 at the foot of the left one, and which way is inward there."""
    r = INNER + more
    long = 2 * SPRING + np.pi * r
    at = s * long
    if at < SPRING:
        return np.array((0, -r, at)), LEFT
    if at > SPRING + np.pi * r:
        return np.array((0, r, long - at)), -LEFT
    a = np.pi - (at - SPRING) / r
    way = np.array((0, np.cos(a), np.sin(a)))
    return np.array((0, 0, SPRING)) + way * r, -way


@functools.cache
def arch():
    p = Torn(601)
    rng = np.random.default_rng(601)
    rock = Rock((-50, -172, -4), (50, 172, 326), 2.1, 601)
    # THE PILLARS: a broad foot and four blocks each, no two in line.
    for side in (-1, 1):
        rock.add(Block((0, side * 131, 12), (82, 74, 30), degrees=3 * side, seed=610 + side, deep=0.10), soft=0.4)
        for k in range(3):
            rock.add(Block((rng.uniform(-4, 4), side * (129 + rng.uniform(-4, 4)), 50 + 46 * k), (62 + rng.uniform(-5, 5), 58, 44), degrees=rng.uniform(-6, 6), seed=620 + 3 * k + side, deep=0.13), soft=0.4)
    # THE ARCH: nine stones, one gone, the two beside the gap sunk and loose.
    for k in range(9):
        a = 180 - (k + 0.5) * 20
        if k == 6:
            continue
        loose = {5: (0, 6, -5, 9), 7: (6, 2, -9, -10)}.get(k, (0, 0, 0, 0))
        at = turn(np.array((rng.uniform(-3, 3), 129 + rng.uniform(-3, 3), 0)), AHEAD, a) + (loose[0], loose[1], SPRING + loose[2])
        rock.add(Block(at, (56 + rng.uniform(-4, 6), 58, 41), AHEAD, a + loose[3] + rng.uniform(-3, 3), taper=(1.0, 1.0), seed=640 + k, deep=0.14), soft=0.4)
    p.stone(rock, 1720, rough=0.9, chips=9, ash=0.4)
    # WHAT FELL OUT lies before the left pillar.
    fallen = Rock((10, 60, -4), (90, 150, 50), 2.1, 602)
    fallen.add(Block((48, 104, 13), (50, 44, 40), (0.7, 0.4, 0.5), 38, seed=660, deep=0.16), soft=0.4)
    p.stone(fallen, 200, rough=0.9, chips=9, ash=0.4)
    flesh(p)
    teeth(p)
    return p


def flesh(p):
    """What holds the stones together: gums along the inner side, and thick strands that grew over the pillars and through the gap."""
    way = [on_arch(s, 1.0)[0] + (2.5 * np.sin(17 * s), 0, 0) for s in np.linspace(0.02, 0.98, 15)]
    limb(p, way, (7, 10, 12, 10, 13, 12, 14, 11, 12, 9, 6), "skin", 24, soft=0.26, seed=3, many=7)
    for points, radii in ((((36, -160, -4), (40, -132, 50), (36, -108, 110), (42, -138, 176), (20, -128, 252), (22, -62, 296), (-10, -14, 306)), (15, 11, 9, 8, 6, 4, 1.5)),
                          (((-30, -100, -4), (-40, -136, 70), (-34, -166, 150), (-12, -168, 206), (24, -150, 244)), (13, 10, 8, 6, 2)),
                          (((26, 104, -4), (40, 122, 60), (30, 164, 116), (-10, 168, 160), (-36, 140, 214), (-26, 96, 262)), (15, 11, 9, 8, 6, 2)),
                          (((30, 50, 268), (34, 82, 256), (30, 108, 238), (34, 140, 208), (36, 134, 150), (40, 118, 112)), (3, 6, 8, 8, 6, 2)),
                          (((-20, 44, 276), (-24, 80, 262), (-20, 112, 240), (-32, 146, 200)), (3, 6, 7, 2))):
        limb(p, points, radii, "skin", 24, soft=0.26, seed=int(radii[0] * 7), many=7)


def tooth(p, at, way, long, thick, seed):
    """One tooth: broad at its root, bent, its tip sharp."""
    way = unit(way)
    side = unit(np.cross(way, (0.9, 0.1, 0.3)))
    bend = side * long * 0.10 * (1 if seed % 2 else -1) - np.array((0, 0, long * 0.08))
    limb(p, [at - way * 7, at + way * long * 0.35 + bend * 0.2, at + way * long * 0.72 + bend * 0.6, at + way * long + bend * 1.2], (thick, thick * 0.80, thick * 0.45, 0.35), "horn", long / 1.9, squash=0.8, soft=0.03, seed=seed, many=6, blunt=0.1)


def teeth(p):
    rng = np.random.default_rng(605)
    for k, s in enumerate(np.linspace(0.05, 0.95, 21)):
        s = s + rng.uniform(-0.012, 0.012)
        at, way = on_arch(s, -4.0)
        front = 9 if k % 2 else -5
        # THE LONGEST hang from above; two are broken off.
        long = (27 + 20 * np.sin(np.pi * s) ** 2) * rng.uniform(0.70, 1.15) * (0.4 if k in (6, 15) else 1)
        tooth(p, at + (front, 0, 0), way + (0.10 * np.sign(front), 0, rng.uniform(-0.25, 0.2)), long, rng.uniform(5.2, 6.8), k)


@functools.cache
def curtain(side, state):
    """One half of the skin in the arch, from its root in the stone (its zero) to the tear's edge."""
    p = Torn(620 + side)
    z = np.concatenate((np.linspace(-2, 240, 14), (252, 259)))
    t = np.linspace(0, 1, 7)
    wide, at, far = TEAR[state]
    gap = 1.5 + wide * np.clip(1 - ((z - at) / far) ** 2, 0, 1) ** 0.75 + 1.4 * np.sin(z * 0.13 + side)
    gap = np.minimum(gap, 0.80 * outline(z))
    edge = outline(z) + 4
    points = np.empty((len(z), len(t), 3))
    for i, one in enumerate(z):
        y = edge[i] + (gap[i] - edge[i]) * t
        # FOLDS run from the stone to the edge: the skin is drawn tight between them.
        fold = 6.0 * np.sin(one * 0.115 + 0.8 * side + 1.6 * t) * np.sin(np.pi * np.clip(t * 0.9 + 0.05, 0, 1)) + (7 + 0.16 * gap[i]) * t**2
        rough = 2.0 * noise(np.column_stack((0 * y, y, np.full(len(y), one))), 16, 62 + side)
        points[i] = np.column_stack((fold + rough - 2, side * y - side * ROOT, np.full(len(y), one)))
    flat = np.stack((np.broadcast_to(z[:, None], points.shape[:2]), points[..., 1]), -1)
    shade = np.broadcast_to(np.interp(t, (0, 0.7, 1), (0.2, 0.55, 0.8)), points.shape[:2])
    first = len(p.faces)
    rows_and_columns(p, points, flat, "skin", inside_out=side < 0, shade=shade)
    c = np.vstack(p.corners)
    a, b, d = (c[k] for k in p.faces[first + 38][:3])
    looks_back = np.cross(b - a, d - a)[0] < 0
    rows_and_columns(p, points - (0.8, 0, 0), flat, "skin", inside_out=side > 0, shade=shade * 0.7)
    if looks_back:
        for k in range(first, len(p.faces)):
            p.faces[k], p.places[k], p.colours[k] = p.faces[k][::-1], p.places[k][::-1], p.colours[k][::-1]
    # THE TEAR'S EDGE is thick, as a lip is.
    lip = len(p.faces)
    limb(p, points[1:-1, -1], (2.2, 4.6, 5.8, 5.4, 4.6, 2.0), "skin", 19, soft=0.20, seed=9 + side, many=6)
    # THE LIGHT OUT OF THE TEAR lies on its edge and fades into the skin within `LIT_CM`: a corner's alpha is 1 where there is none of it. It is
    # weaker at the tear's two ends.
    corners = np.vstack(p.corners)
    for k in range(first, len(p.faces)):
        x, y, high = corners[list(p.faces[k])].T
        off = np.maximum(side * y + ROOT - np.interp(high, z, gap), 0) if k < lip else 2.0
        p.colours[k][:, 3] = 1 - np.clip(1 - off / LIT_CM, 0, 1) * (0.35 + 0.65 * np.clip(1 - ((high - at) / far) ** 2, 0, 1))
    return p


@functools.cache
def dark():
    """The blackness behind the tear, seen from both sides."""
    p = Torn(630)
    z = np.concatenate((np.linspace(-2, SPRING, 3), SPRING + INNER * np.sin(np.radians((18, 36, 54, 72, 86)))))
    wide = outline(z) + 6
    for x, over in ((-9.0, False), (-10.5, True)):
        points = np.array([[(x, -w, one), (x, w, one)] for one, w in zip(z, wide, strict=True)])
        rows_and_columns(p, points, points[..., [2, 1]], "dark", inside_out=over, shade=np.zeros((len(z), 2)))
    return p


@functools.cache
def eye():
    """A bare wet eye larger than a head, whose iris looks toward +x. Its zero is its middle, and its state says how far up it looks."""
    p = Torn(640)
    r = 27.0
    around = p.sides(r)
    a = np.arange(around) / around * 2 * np.pi
    rings = []
    for one in np.radians((1, 14, 26, 34, 42, 60, 82, 104)):
        # THE HORNY SKIN stands out before the iris.
        far = r + 2.8 * np.clip(1 - one / np.radians(34), 0, 1) ** 0.7
        rings.append(np.column_stack((np.full(around, far * np.cos(one)), np.cos(a) * far * np.sin(one), np.sin(a) * far * np.sin(one))))
    rings = np.array(rings)
    # ITS PICTURE is the one of the dark seal's eye, turned so that its hole stands upright. The iris is 38 cm wide.
    places = 0.5 + np.stack((rings[..., 2], -rings[..., 1]), -1).reshape(-1, 2) * 2.35 / 160
    n, faces = around, []
    for i in range(len(rings) - 1):
        faces += [(i * n + j, (i + 1) * n + j, (i + 1) * n + (j + 1) % n, i * n + (j + 1) % n) for j in range(n)]
    p.round.update(range(len(faces)))
    p.add(rings.reshape(-1, 3), faces, [places[list(f)] for f in faces], shade=np.full(len(places), 1.0))
    return p


@functools.cache
def arm(side):
    """An arm as thick as a man's leg that comes out of the dark, its elbow before the tear, and bends the tear's edge back with all its fingers.

    Its zero is where the hand holds the edge."""
    p = Torn(650 + side)
    way = lambda x, y, z: np.array((x, side * y, z), float)  # noqa: E731
    elbow = way(44, -30, -34)
    # FROM THE DARK to the elbow, from there to the wrist: bones show under the skin at both ends.
    path = [way(-26, -37, 30), way(4, -39, 12), way(31, -38, -14), elbow + way(3, -5, -2), elbow + way(3, 3, 5), way(36, -18, -13), way(26, -11, -5), way(15, -3, 0)]
    limb(p, path, (15.5, 14.5, 12.0, 14.0, 13.5, 13.0, 9.5, 8.5), "skin", 11, soft=0.13, seed=5, many=9)
    limb(p, [way(18, -8, -3), way(17, 3, 1), way(15, 14, 4)], (8.6, 15.5, 14.0), "skin", 9, squash=0.50, soft=0.10, seed=6, up=(1, 0, 0.1), many=9)
    # FOUR FINGERS over the rim, each with two joints, dug into the skin behind it.
    for k, (spread, long) in enumerate(((-11.5, 40), (-4.0, 49), (4.0, 51), (11.5, 43))):
        root, lean = way(16, 11, 4 + spread), spread * 0.05
        joints = [root, root + way(7, long * 0.34, lean * 5), root + way(3, long * 0.68, lean * 9), root + way(-9, long * 0.92, lean * 11)]
        limb(p, joints, (5.6, 6.0, 4.9, 4.0), "skin", 13, soft=0.16, seed=k, many=6)
        limb(p, [joints[-1], joints[-1] + way(-6, 6, lean * 2), joints[-1] + way(-15, 8, lean * 3)], (4.1, 2.9, 0.4), "horn", 8, soft=0.02, seed=k, many=6, blunt=0.1)
    # THE THUMB closes round it from the inner side.
    limb(p, [way(17, -4, 10), way(24, -1, 26), way(16, 8, 37), way(6, 13, 40)], (6.6, 6.0, 4.7, 3.9), "skin", 13, soft=0.14, seed=11, many=6)
    limb(p, [way(6, 13, 40), way(-1, 15, 41), way(-9, 14, 40)], (4.0, 2.7, 0.4), "horn", 8, soft=0.02, seed=12, many=6, blunt=0.1)
    return p


def portal(state):
    def made():
        parts = {"arch": (arch(), NOWHERE, NOWHERE), "dark": (dark(), NOWHERE, NOWHERE)}
        for name, side in (("left", 1), ("right", -1)):
            parts[f"skin_{state}_{name}"] = (curtain(side, state), (0, side * ROOT, 0), NOWHERE)
            if state == "pushed":
                parts[f"arm_{name}"] = (arm(side), (9, side * (TEAR[state][0] + 1), HANDS[side]), NOWHERE)
        if state == "bulged":
            parts["eye"] = (eye(), (-9, 0, EYE_HIGH), (0, -LOOKS_UP, 0))
        return parts

    return made


PORTAL = {"rests": (portal("shut"), 0.5), "eye": (portal("bulged"), 1.0), "arms": (portal("pushed"), 1.0)}
