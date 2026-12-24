"""War's machines, made by script: the shapes here in plain numpy, the light models and the pictures of them in Blender.

    blender --background --factory-startup --python-exit-code 1 --python tools/models/war_machines.py -- <folder> [--kit <folder>] [names]

It reads the shared pictures `war_colour.png`, `war_normal.png` and `war_orm.png` from <folder> (`war_surfaces.py` writes them), writes one
`<machine>_<part>.fbx` for every part and two pictures: `five_game.png` through the game's own camera and `five_near.png` from nearby.

A MACHINE IS A FEW PARTS, each with the point it turns about, so that the game can turn a head toward an enemy, let an arm snap out and send
a bolt away. Parts are modeled where they are when the machine stands open and ready. How each looks: `docs/Skill_Looks.md`, "The bodies
of War's machines", approved by the project owner on 2026-12-23. Nothing here is taken from a pack.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from war_machines_more import MORE, MOST_OF_MORE, iron_plates  # noqa: E402
from war_parts import Pile, turn, unit  # noqa: E402

UP, AHEAD, LEFT = (0, 0, 1), (1, 0, 0), (0, 1, 0)


def ballista(seed=11, behind_plates=False):
    """Squat oak, wide as two men, on one stake: thick rope, iron-bound arms, a man-long bolt."""
    base, head, bolt = Pile(seed), Pile(seed + 1), Pile(seed + 2)
    base.beam([(0, 0, -6), (0.6, -0.4, 46)], (19, 17), (19, 17), AHEAD, cut=2.2, chips=0.4)
    base.band((0, 0, 7), UP, 18.6, 18.6, 7, 0.9, AHEAD)
    base.band((0.5, -0.3, 40), UP, 17.2, 17.2, 5, 0.8, AHEAD)
    base.turned((0, 0, 45), UP, [(0, 9), (1, 12.5), (3.5, 12.5), (4.5, 10)], around=14)
    # THE STAKE'S FOUR IRON FINS, half in the floor.
    for k in range(4):
        out = turn(np.array(AHEAD, float), UP, 45 + 90 * k)
        base.iron([out * 9 + (0, 0, 19), out * 22 + (0, 0, -4)], 2.0, (5, 8), turn(out, UP, 90))
    base.heap((0, 0, 0), 30, 7, clods=16, hole=8)

    z = 62.0
    head.beam([(-72, 0, z), (10, 0, z), (86, 0, z + 0.8)], 15, (17, 17, 13), cut=1.8, chips=0.35)
    for side in (-1, 1):
        head.beam([(-34, side * 5, z + 9.5), (80, side * 5, z + 8.6)], 3.4, 4.2, cut=0.6, every=22)
        head.iron([(8, side * 8.4, z), (60, side * 8.4, z)], 1.0, 9, every=26)
        for x in (14, 30, 54):
            head.rivet((x, side * 8.9, z + head.rng.uniform(-1.5, 1.5)), (0, side, 0), 1.4)
    # THE FRAME that holds the two thick twists of rope.
    x = 46.0
    head.beam([(x, -43, z - 2.0), (x, 43, z - 2.0)], 17, 9, cut=1.6, chips=0.4, every=11)
    head.beam([(x, -43, z + 33), (x, 43, z + 33)], 17, 8, cut=1.6, chips=0.4, every=11)
    for y in (-37.5, -15, 15, 37.5):
        head.beam([(x, y, z + 1.5), (x, y, z + 30)], 11, 6.5, LEFT, cut=1.0)
        for up in () if behind_plates else (z - 2.0, z + 33):
            head.band((x, y, up), LEFT, 17, 8.6, 4.6, 0.8, nailed=(0, 1))
    for side in (-1, 1):
        y = side * 26.3
        for k in range(5):
            a = np.radians(72 * k + 20)
            b = a + np.radians(75)
            head.rope([(x + 3.5 * np.cos(a), y + 3.5 * np.sin(a), z + 1), (x + 2.6 * np.cos((a + b) / 2), y + 2.6 * np.sin((a + b) / 2), z + 15.5),
                       (x + 3.5 * np.cos(b), y + 3.5 * np.sin(b), z + 30)], 2.4, 6, count=5)
        for up, way in ((z + 37, 1), (z - 6.5, -1)):
            head.turned((x, y, up), (0, 0, way), [(-0.5, 7.4), (2.0, 7.0), (2.8, 5.4)], around=12)
            head.iron([(x - 7, y + 1, up + way * 3.4), (x + 7, y - 1, up + way * 3.4)], 2.2, 1.8, every=20)
        # THE ARMS ARE DRAWN BACK, as they stand before the shot.
        root, elbow, tip = np.array((x + 4, y - side * 4, z + 15.5)), np.array((x - 14, side * 43, z + 16)), np.array((x - 40, side * 61, z + 15))
        head.beam([root, elbow, tip], (8, 7.5, 4.6), (9, 8, 5), cut=1.1, every=12, chips=0.4)
        for share, size in ((0.34, 7.9), (0.62, 7.2), (0.9, 5.6)):
            middle = root + (elbow - root) * share * 2 if share < 0.5 else elbow + (tip - elbow) * (share * 2 - 1)
            head.band(middle, (tip - elbow) if share >= 0.5 else (elbow - root), size, size + 0.8, 4, 0.55, nailed=(2,))
        head.coil(tip - unit(tip - elbow) * 1.5, tip - elbow, 4.5, 0, 3, 0.9, 4, 8, wide=(4.6, 5))
        head.rope([tip, (-12, side * 21, z + 14.5), (-36, side * 3, z + 13.8)], 1.25, 5, count=7, soft=0.1)
    # CLAW AND WINCH.
    head.iron([(-47, 0, z + 12), (-33, 0, z + 12.4)], 9, 6, cut=0.8, every=7)
    head.iron([(-36, 0, z + 15), (-33, 0, z + 21)], 5, 2.4, LEFT)
    head.turned((-61, -15, z + 12), LEFT, [(0, 8.6), (1.4, 8.8), (2.4, 5), (27.6, 5.2), (28.6, 8.8), (30, 8.6)], "oak", 12)
    head.coil((-61, -9, z + 12), LEFT, 17, 6.2, 5, 1.35, 5, 9)
    head.rope([(-61, 2, z + 18.6), (-47, 1, z + 13.5)], 1.35, 5, count=3)
    for side in (-1, 1):
        head.iron([(-61, side * 12, z + 4), (-61, side * 12, z + 19)], 6, 2.2, LEFT, every=16)
        for k in range(2):
            d = turn(np.array((24.0, 0, 0)), LEFT, 38 + 90 * k + 17 * side)
            head.beam([(-61, side * 19, z + 12) - d, (-61, side * 19, z + 12) + d], 2.8, 2.8, LEFT, cut=0.6, every=24)
        head.turned((-61, side * 15, z + 12), (0, side, 0), [(0, 3), (6.5, 2.8)], around=8)

    y0 = z + 15.6
    bolt.beam([(-34, 0, y0), (40, 0.4, y0 + 0.3), (113, 0, y0)], (4.6, 5.6, 4.6), (4.6, 5.6, 4.6), cut=1.35, every=24, ends="oak")
    bolt.loft([[(at, r * np.cos(a), y0 + r * np.sin(a) * k) for a in np.radians((0, 60, 120, 180, 240, 300))]
               for at, r, k in ((106, 3.4, 1), (114, 3.5, 1), (116, 3.0, 1), (117.5, 6.2, 0.55), (127, 3.6, 0.6), (137.5, 0.5, 1))], "steel", "steel",
              own_sides=True, wear=[1] * 6)
    bolt.band((103, 0, y0), AHEAD, 5, 5, 3.4, 0.5)
    bolt.coil((-25, 0, y0), AHEAD, 4, 3.2, 3, 0.7, 4, 8)
    for degrees in (90, 215, 325):
        out = np.array((0, np.cos(np.radians(degrees)), np.sin(np.radians(degrees))))
        a, b = np.array((-22.0, 0, y0)) + out * 5.6, np.array((6.0, 0, y0)) + out * 4.6
        bolt.beam([a, b], (7.4, 4.2), 0.9, np.cross(AHEAD, out), "oak", "oak", 0.25, 9, 0.25, 0.5)
    return {"base": (base, (0, 0, 0)), "head": (head, (0, 0, 49.5)), "bolt": (bolt, (-34, 0, y0))}


def knife_pot(seed=31):
    """A ribbed iron pot, standing openly on the floor, knife points sticking out between its ribs."""
    pot, knives, lid = Pile(seed), Pile(seed + 1), Pile(seed + 2)
    belly = [(2.0, 11.5), (5, 15), (11, 18), (18, 18.6), (25, 16.4), (29, 13.6), (30.5, 13.2), (31, 14.8), (33, 14.8)]
    pot.turned((0, 0, 0), UP, belly, "iron", 22, 0.035)
    high, thick = np.array(belly).T
    for k in range(9):
        a = np.radians(40 * k + pot.rng.uniform(-4, 4))
        out = np.array((np.cos(a), np.sin(a), 0))
        pot.iron([out * (np.interp(h, high, thick) + 0.7) + (0, 0, h) for h in (3, 9, 17, 25, 30)], 3.0, 2.2, out, 0.5, 9)
        pot.rivet(out * 18.6 + (0, 0, 28), out + (0, 0, 0.5), 1.0)
    for k in range(3):
        a = np.radians(120 * k + 25)
        out = np.array((np.cos(a), np.sin(a), 0))
        pot.iron([out * 11 + (0, 0, 6), out * 18.5 + (0, 0, -0.5)], 4.4, 3.4, UP, 0.7, 12)
    pot.hoop((0, 0, 14.5), UP, 19.2, 1.4, 3.4, 22)
    for k in range(9):
        for row, up in enumerate((9.5, 21.0)):
            a = np.radians(40 * k + 20 + knives.rng.uniform(-5, 5))
            out = np.array((np.cos(a), np.sin(a), knives.rng.uniform(-0.05, 0.12) + 0.10 * row))
            start = out * (16.2 if row else 15.6) + (0, 0, up + knives.rng.uniform(-1.4, 1.4))
            knives.blade([start, start + out * knives.rng.uniform(9.5, 13.5)], (3.8, 3.4, 0.3), 0.9, np.cross(out, UP), 4, both=k % 3 > 0)
    lid.turned((0, 0, 33), UP, [(-0.6, 15.8), (1.2, 16.2), (2.2, 15), (4.0, 8), (4.6, 4.2), (5.6, 4), (6.2, 2.2)], around=20, dents=0.03)
    lid.rope([(0, 4.2 * np.cos(a), 41.2 + 3.6 * np.sin(a)) for a in np.linspace(0, 2 * np.pi, 11)[:-1]], 0.85, 5, surface="iron", closed=True)
    for k in range(6):
        a = np.radians(60 * k + 12)
        lid.rivet((12.6 * np.cos(a), 12.6 * np.sin(a), 35.5), (0.3 * np.cos(a), 0.3 * np.sin(a), 1), 1.2)
    lid.iron([(-14, 0, 34.5), (-19, 0, 33), (-20, 0, 28)], 5, 1.4, (-1, 0, 1), 0.3, 6)
    return {"pot": (pot, (0, 0, 0)), "knives": (knives, (0, 0, 15)), "lid": (lid, (-18, 0, 33))}


def blade_trap(seed=51):
    """A flat iron wheel on the floor, wide as a shield, with three hinged sickles."""
    base, wheel = Pile(seed), Pile(seed + 1)
    base.turned((0, 0, -1), UP, [(0, 15), (2.4, 15), (3.2, 13)], "rust", 14, 0.04)
    for k in range(4):
        out = turn(np.array(AHEAD, float), UP, 90 * k + 30)
        base.iron([out * 10 + (0, 0, 1.2), out * 27 + (0, 0, 0.8), out * 31 + (0, 0, -3)], 4, 1.8, UP, 0.3, 11)
    base.heap((0, 0, 0), 26, 1.6, clods=9)
    wheel.hoop((0, 0, 4.6), UP, 38, 6, 3.4, 26, rough=0.3)
    wheel.hoop((0, 0, 6.0), UP, 14.5, 3.4, 2.0, 16)
    wheel.turned((0, 0, 2.8), UP, [(0, 10.5), (4, 10.5), (5.4, 8.5), (5.8, 5), (8.6, 4.6), (9.6, 3)], around=14)
    for k in range(6):
        out = turn(np.array(AHEAD, float), UP, 60 * k + wheel.rng.uniform(-3, 3))
        wheel.iron([out * 9 + (0, 0, 5), out * 36.5 + (0, 0, 4.6)], (5, 3.6), 2.0, UP, 0.4, 10, 0.2)
        wheel.rivet(out * 38 + (0, 0, 6.3), UP, 1.3)
    parts = {"base": (base, (0, 0, 0)), "wheel": (wheel, (0, 0, 4))}
    for k in range(3):
        sickle = Pile(seed + 2 + k)
        a = 120.0 * k + 30
        hinge = turn(np.array((38.0, 0, 7.6)), UP, a)

        def there(p, a=a):
            return turn(np.asarray(p, float), UP, a)

        sickle.turned(hinge - (0, 0, 3.4), UP, [(0, 3.6), (4.6, 3.6), (5.0, 2.4), (6.4, 2.2)], around=8)
        sickle.iron([there((38, 0, 8)), there((47, -4, 8.2))], (5, 4.4), 1.9, UP, 0.4, 5)
        # OPEN, a sickle reaches out and back round the wheel, as wide again as half the wheel.
        sickle.blade([there(p) for p in ((44, -2.5, 8.4), (56, -5, 8.8), (66, 3, 9.2), (71, 17, 9.4), (70, 31, 9.4), (63, 43, 9.2))],
                     (4.4, 7.4, 8.2, 7.4, 5.0, 0.6), 1.3, there((-1, 0.2, 0)), 12, nicks=0.07)
        parts[f"sickle{k + 1}"] = (sickle, tuple(hinge))
    return parts


def banner(seed=71):
    """A rough pole, taller than you, with torn blue-grey cloth, earth heaped at its foot."""
    pole, cloth = Pile(seed), Pile(seed + 1)
    way = [(-1.5, 0, -8), (0.5, 1, 60), (-1.5, -1.5, 130), (1, 0.5, 200), (0, 0, 246)]
    pole.beam(way, (8.6, 7.8, 7.2, 6.4, 5.0), (8.2, 7.6, 7.0, 6.2, 5.0), AHEAD, cut=2.1, every=17, rough=0.6, chips=0.45)
    for up in (96, 171):
        pole.clod((3.4, pole.rng.uniform(-2, 2), up), 1.9, "oak", 1.4)
    pole.band((0, 0, 239), UP, 5.4, 5.4, 5, 0.6, AHEAD)
    pole.blade([(0, 0, 243), (0, 0, 251), (0, 0, 272)], (3.4, 6.6, 0.4), 1.8, LEFT, 6, both=True, surface="iron")
    pole.coil((-0.4, -0.4, 116), UP, 15, 4.9, 6, 1.0, 5, 9)
    z = 219.0
    pole.beam([(5.4, -55, z - 2), (5.4, 0, z), (5.4, 54, z + 3.5)], (4.2, 5.4, 4.0), (4.0, 5.2, 4.0), cut=1.3, every=14, rough=0.5, chips=0.45)
    for lean in (-1, 1):
        d = unit((0, lean, 1.0))
        pole.coil((2.6, 0, z + 0.5) - d * 5, d, 10, 0, 4, 1.05, 5, 9, wide=(11, 12.5), up=AHEAD)
    pole.heap((0, 0, 0), 27, 13, 20, 18, 3.5)
    for y in (-46, -24, 25, 46):
        a = np.linspace(0, 2 * np.pi, 10)[:-1]
        at = np.interp(y, (-55, 0, 54), (z - 2, z, z + 3.5))
        pole.rope(np.column_stack((5.4 + 3.4 * np.cos(a), y + 1.2 * np.sin(a + 1), at - 1.4 + 4.6 * np.sin(a))), 0.85, 5, closed=True)
    cloth.cloth((5.6, -49, z - 6), (5.6, 49, z - 3), 132, 7, 14)
    return {"pole": (pole, (0, 0, 0)), "cloth": (cloth, (5.6, 0, z - 4))}


def plain_sword(pile, hand, ahead, edge):
    """The plain copy of a sword that an arm holds when the player's own weapon has no model."""
    hand, ahead, edge = np.asarray(hand, float), unit(ahead), unit(edge)
    pile.rope([hand - ahead * 11, hand + ahead * 11], 1.5, 7, count=5, surface="leather")
    pile.turned(hand - ahead * 15.5, ahead, [(0, 1.4), (1.2, 2.8), (3.4, 2.8), (4.6, 1.5)], around=8)
    pile.iron([hand + ahead * 12 - edge * 10.5, hand + ahead * 12.6, hand + ahead * 12 + edge * 10.5], 2.4, 2.2, ahead, 0.5, 6)
    pile.blade([hand + ahead * 13, hand + ahead * 60, hand + ahead * 96], (8.8, 7.9, 6.6, 0.5), 1.4, edge, 12, both=True, nicks=0.04)


def gadget(seed=91):
    """A knee-high oak frame with rope and crank. An arm of oak and iron snaps out of its top with the weapon."""
    frame, arm, weapon = Pile(seed), Pile(seed + 1), Pile(seed + 2)
    feet = [(sx * 27.0, sy * 23.0) for sx in (-1, 1) for sy in (-1, 1)]
    for x, y in feet:
        frame.beam([(x, y, -2), (x * 0.74, y * 0.76, 49)], (8.6, 7.4), (8.6, 7.4), AHEAD, cut=1.4, every=13, chips=0.4)
        frame.band((x * 0.985, y * 0.985, 5), (-x * 0.26, -y * 0.24, 49), 8.4, 8.4, 5, 0.7, AHEAD)
    for z, k, size in ((44, 0.77, 7.6), (14, 0.93, 6.2)):
        for s in (-1, 1):
            frame.beam([(-27 * k - 7, s * (23 * k + 4.6), z), (27 * k + 7, s * (23 * k + 4.6), z + s)], 4.6, size, cut=1.0, every=14, chips=0.4)
            frame.beam([(s * (27 * k + 4.6), -23 * k - 8, z - 1), (s * (27 * k + 4.6), 23 * k + 8, z - 1)], 4.6, size, cut=1.0, every=14, chips=0.4)
    for s in (-1, 1):
        frame.beam([(-20, s * 24.4, 16), (17, s * 22.6, 41)], 2.8, 5, cut=0.7, every=16)
        for x in (-20.4, 20.4):
            frame.rivet((x, s * 24.9, 44), (0, s, 0), 1.7)
            frame.rivet((x * 1.2, s * 28.6, 14), (0, s, 0), 1.5)
    # THE TOP: four boards round an iron collar, out of which the arm comes.
    for x, y, long, wide in ((-17, 0, 38, 11), (17, 0.5, 40, 11), (0, -15, 24, 9.5), (0, 15, 23, 9.5)):
        d = (0, long / 2, 0) if long > 30 else (long / 2, 0, 0)
        frame.beam([np.array((x, y, 50.0)) - d, np.array((x, y, 50.6)) + d], wide, 2.8, cut=0.6, every=13, chips=0.45)
    frame.hoop((0, 0, 52), UP, 11.5, 3.2, 2.6, 16)
    # DRUM AND CRANK.
    frame.turned((0, -27, 28), LEFT, [(0, 2.0), (6, 2.0), (6.4, 8.4), (8.2, 8.4), (8.8, 5.4), (44, 5.4), (44.6, 8.4), (46.4, 8.4), (46.8, 2.0), (59, 1.9)],
                 "oak", 12)
    frame.coil((0, -15, 28), LEFT, 29, 6.8, 9, 1.5, 5, 9)
    frame.rope([(6.4, 4, 29), (5, 3, 42), (2, 1, 54)], 1.5, 5, count=4)
    frame.iron([(0, 31, 28), (13, 32, 17)], 3.0, 1.6, LEFT, 0.3, 9)
    frame.turned((12.4, 32, 17.4), LEFT, [(0, 1.7), (1, 2.2), (9, 2.0), (10, 1.4)], "oak", 8)
    frame.heap((0, 0, -1), 30, 2.5, clods=0)
    for _ in range(11):
        a, r = frame.rng.uniform(0, 2 * np.pi), frame.rng.uniform(20, 42)
        frame.clod((r * np.cos(a), r * np.sin(a), 0.6), frame.rng.uniform(1.4, 3.4))
    # TWO CORNERS HAVE BEEN MENDED WITH ROPE.
    for x, y in (feet[0], feet[3]):
        at = np.array((x * 0.79, y * 0.81, 39.0))
        frame.coil(at, (-x * 0.26, -y * 0.24, 49), 10.5, 0, 5, 1.15, 5, 8, wide=(13.4, 13.4), up=AHEAD)

    elbow, wrist = np.array((13.0, 2, 93)), np.array((54.0, 9, 101))
    arm.beam([(-1, 0, 34), (3, 0.5, 62), elbow - (1, 0, 1)], (9, 8.4, 7.4), (9, 8.6, 7.4), LEFT, cut=1.3, chips=0.4)
    for share in (0.42, 0.72):
        arm.band(np.array((-1, 0, 34)) + (elbow - (-1, 0, 34)) * share, (13, 1, 60), 8.6, 9, 4.6, 0.7, LEFT)
    for s in (-1, 1):
        arm.iron([elbow + (-5, s * 5.2, -16), elbow + (0, s * 5.4, 0), elbow + (17, s * 5.0 + 3, 3.4)], 1.5, 5.4, (-0.5, 0, 1), 0.35, 8)
    arm.turned(elbow + (0, -8, 0), LEFT, [(0, 2.2), (0.6, 3.4), (2.4, 3.4), (3, 2.4), (13, 2.4), (13.6, 3.4), (15.4, 3.4), (16, 2.0)], around=8)
    arm.beam([elbow + (1, 0, 0), wrist], (7, 5.4), (7.4, 5.8), cut=1.1, every=11, chips=0.4)
    arm.band(elbow + (wrist - elbow) * 0.66, wrist - elbow, 6.2, 6.6, 4.4, 0.6)
    # THE ROPE THAT JERKS IT ROUND runs up its back and over the joint.
    arm.rope([(-6.5, 0, 38), (-3.5, 0.5, 66), elbow + (-6.6, 0, -8), elbow + (-3, 0.4, 5.4), elbow + (14, 2.2, 7.6), elbow + (27, 5, 8.6)], 1.3, 5, count=12)
    # THE CLAMP that grips the handle: three iron fingers bent round it.
    hand = wrist + (8, 1.4, 1.6)
    ahead = unit((0.86, 0.5, -0.05))
    side = unit(np.cross(UP, ahead))
    for k in (-1, 0, 1):
        a = np.linspace(np.radians(160), np.radians(160 + 285), 8)
        arm.iron([hand + ahead * k * 4.4 + side * 3.1 * np.cos(t) + np.array(UP) * 3.1 * np.sin(t) for t in a], 3.4, 1.3, ahead, 0.25, 3.2)
    arm.iron([wrist - (6, 1, 1), hand - ahead * 3 + side * 2.6], 6.4, 4.4, UP, 0.8, 6)
    plain_sword(weapon, hand, ahead, side)
    return {"frame": (frame, (0, 0, 0)), "arm": (arm, (0, 0, 40)), "weapon": (weapon, tuple(hand))}


def plated_ballista():
    """Iron Fortress's ballista: another copy of the same one, with riveted iron plates at the front and on both sides."""
    return ballista(14, behind_plates=True) | {"plates": (iron_plates(), (0, 0, 49.5))}


MACHINES = {"Ballista": ballista, "KnifePot": knife_pot, "BladeTrap": blade_trap, "Banner": banner, "Gadget": gadget, "PlatedBallista": plated_ballista} | MORE
#: The most triangles each may have: a machine 8,000, a trap 3,000, a pot that lies about by the five 3,000 as well.
MOST = {"Ballista": 8000, "PlatedBallista": 8000, "KnifePot": 3000, "BladeTrap": 3000, "Banner": 8000, "Gadget": 8000} | MOST_OF_MORE


def count():
    for name, make in MACHINES.items():
        parts = make()
        low = np.min([p.size()[0] for p, _ in parts.values()], 0)
        high = np.max([p.size()[1] for p, _ in parts.values()], 0)
        each = {part: p.triangles() for part, (p, _) in parts.items()}
        print(f"{name}: {sum(each.values())} triangles of {MOST[name]} {each}, {np.round(high - low).astype(int)} cm, foot {low[2]:.0f}, top {high[2]:.0f}")


# From here on in Blender ---------------------------------------------------------------------------------------------


def surface(folder, both_sides=False, inner=None):
    """The preview's material; `inner` is the colour of the back of what is thin. In Unreal it is made anew from the same three pictures and the same corner colours."""
    import bpy
    from blender_kit import Nodes

    n = Nodes("cloth" if both_sides else "war")

    def shown(name, plain):
        node = n.tree.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(folder / f"war_{name}.png"), check_existing=True)
        node.image.colorspace_settings.name = "Non-Color" if plain else "sRGB"
        return node.outputs[0]

    def split(socket):
        node = n.tree.nodes.new("ShaderNodeSeparateColor")
        n.put(node.inputs[0], socket)
        return node.outputs

    corner = n.tree.nodes.new("ShaderNodeVertexColor")
    corner.layer_name = "Color"
    _, worn, shade = split(corner.outputs[0])[:3]
    _, rough, metal = split(shown("orm", True))[:3]
    colour = shown("colour", False)
    # EVERY PIECE A LITTLE LIGHTER OR DARKER than its neighbor; worn edges rubbed bright and broken up by noise.
    lit = n.mix((0.62, 0.62, 0.64), (1.22, 1.18, 1.12), shade)
    multiply = n.tree.nodes.new("ShaderNodeMix")
    multiply.data_type, multiply.blend_type = "RGBA", "MULTIPLY"
    for k, v in ((0, 1.0), (6, colour), (7, lit)):
        n.put(multiply.inputs[k], v)
    wear = n.math("MULTIPLY", worn, n.fit(n.noise(5, 4), 0.42, 0.62))
    bright = n.mix((0.165, 0.128, 0.092), (0.27, 0.265, 0.26), metal)
    shown_colour = n.mix(multiply.outputs[2], bright, n.math("MULTIPLY", wear, 0.62))
    if inner:
        grain = n.mix(tuple(0.45 * c for c in inner), inner, n.fit(n.noise(3, 4), 0.3, 0.6))
        shown_colour = n.mix(shown_colour, grain, n.tree.nodes.new("ShaderNodeNewGeometry").outputs["Backfacing"])
    n.set(Base_Color=shown_colour, Metallic=metal,
          Roughness=n.math("SUBTRACT", rough, n.math("MULTIPLY", wear, n.math("MULTIPLY", metal, 0.16))))
    turned = split(shown("normal", True))
    back = n.tree.nodes.new("ShaderNodeCombineColor")
    for k, v in enumerate((turned[0], n.math("SUBTRACT", 1.0, turned[1]), turned[2])):
        n.put(back.inputs[k], v)
    node = n.tree.nodes.new("ShaderNodeNormalMap")
    n.put(node.inputs["Strength"], 1.0)
    n.put(node.inputs["Color"], back.outputs[0])
    n.set(Normal=node.outputs[0])
    return n.material


def save_fbx(thing, folder):
    """One model as one file, its own middle at the file's zero."""
    import bpy

    bpy.ops.object.select_all(action="DESELECT")
    thing.select_set(True)
    bpy.context.view_layer.objects.active = thing
    home = thing.location.copy()
    thing.location = (0, 0, 0)
    bpy.ops.export_scene.fbx(filepath=str(folder / f"{thing.name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False,
                             mesh_smooth_type="FACE", colors_type="LINEAR", apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE")
    thing.location = home


def taken(folder, name, size):
    """One picture at three brightnesses, because nobody sees it before the turn with Blender is over."""
    import bpy
    from blender_kit import picture

    picture(folder / f"{name}.png", size)
    view = bpy.context.scene.view_settings
    for word, stops in (("darker", -1.2), ("brighter", 1.2)):
        view.exposure = stops
        bpy.data.images["Render Result"].save_render(str(folder / f"{name}_{word}.png"), scene=bpy.context.scene)
    view.exposure = 0


def two_lamps():
    from blender_kit import background, lamp

    background((0.55, 0.62, 0.75), 0.25)
    lamp((-420, -240, 560), (0, 0, 40), 160, 620, (1.0, 0.86, 0.70))
    lamp((520, 420, 420), (60, 0, 60), 220, 300, (0.62, 0.74, 1.0))


def build(name, pile, about, material, sharp=38):
    """A Blender model of one part, its own middle at the point it turns about."""
    import bmesh
    import bpy

    corners, faces, places, colours = pile.done()
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata((corners - about).tolist(), [], faces)
    mesh.uv_layers.new(name="UVMap").data.foreach_set("uv", np.vstack(places).astype(np.float32).ravel())
    layer = mesh.color_attributes.new("Color", "BYTE_COLOR", "CORNER")
    # Blender keeps these as sRGB; the numbers are meant as they are.
    layer.data.foreach_set("color_srgb", np.vstack(colours).astype(np.float32).ravel())
    if "cloth" in name.lower():
        work = bmesh.new()
        work.from_mesh(mesh)
        bmesh.ops.remove_doubles(work, verts=work.verts, dist=0.02)
        work.to_mesh(mesh)
        work.free()
    mesh.shade_smooth()
    mesh.set_sharp_from_angle(angle=np.radians(sharp))
    thing = bpy.data.objects.new(name, mesh)
    thing.location = about
    thing.data.materials.append(material)
    bpy.context.scene.collection.objects.link(thing)
    return thing


def dark_floor(seed=5):
    """Worn dark flagstones, only for the pictures."""
    import bpy
    from blender_kit import Nodes, new_mesh

    rng = np.random.default_rng(seed)
    ground = new_mesh("joints", [(-900, -900, -3), (900, -900, -3), (900, 900, -3), (-900, 900, -3)], [(0, 1, 2, 3)])
    n = Nodes("floor")
    grain = n.noise(9, 8, 0.65)
    stone = n.mix((0.012, 0.012, 0.013), (0.052, 0.050, 0.049), n.fit(grain, 0.3, 0.72))
    stone = n.mix(stone, (0.018, 0.015, 0.012), n.fit(n.noise(60, 4), 0.45, 0.7))
    n.set(Base_Color=stone, Roughness=n.fit(n.noise(30, 5), 0.3, 0.7, 0.55, 0.92), Normal=n.bump(n.math("ADD", n.noise(5, 6), n.noise(28, 3)), 1.6))
    ground.data.materials.append(n.material)
    y = -640.0
    while y < 720:
        deep = rng.uniform(70, 105)
        x = -760.0 + rng.uniform(-60, 0)
        while x < 760:
            wide = rng.uniform(80, 170)
            a, b, c, d = x + 1.4, x + wide - 1.4, y + 1.4, y + deep - 1.4
            edge = np.array([(a, c), (b, c), (b, d), (a, d)]) + rng.uniform(-1.5, 1.5, (4, 2))
            points = np.concatenate([edge[k] + (edge[(k + 1) % 4] - edge[k]) * np.linspace(0.02, 0.98, 9)[:, None] for k in range(4)])
            points += rng.normal(0, 0.5, points.shape)
            tilt, middle = rng.uniform(-0.006, 0.006, 2), points.mean(0)
            up = rng.uniform(-1.0, 0.0) + (points - middle) @ tilt
            inner = middle + (points - middle) * (1 - rng.uniform(0.012, 0.04, (len(points), 1)))
            m = len(points)
            corners = np.vstack((np.column_stack((points, up - 4)), np.column_stack((points, up - 1.2)), np.column_stack((inner, up))))
            faces = [(r * m + k, r * m + (k + 1) % m, (r + 1) * m + (k + 1) % m, (r + 1) * m + k) for r in range(2) for k in range(m)]
            slab = new_mesh("slab", corners, faces + [tuple(range(2 * m, 3 * m))])
            slab.data.set_sharp_from_angle(angle=np.radians(25))
            slab.data.materials.append(n.material)
            x += wide
        y += deep
    return bpy.data.objects


#: Where each stands in its picture, which way it looks in degrees from +x, and in which of the three pictures it is.
STAND = {
    "Ballista": ((-165, 5), -62, "first"), "Gadget": ((-10, 45), -118, "first"), "KnifePot": ((50, -50), -80, "first"), "BladeTrap": ((130, 25), -100, "first"),
    "Banner": ((250, 30), -78, "first"), "BoltTurret": ((-230, 60), -60, "second"), "SpikePost": ((-130, 70), -60, "second"),
    "StakePlate": ((-10, 20), -70, "second"), "Mine": ((110, -20), 0, "second"), "Winch": ((230, 50), -60, "second"), "TripMine": ((-180, -90), -40, "second"),
    "TailMine": ((-70, -90), 0, "second"), "BoltTrap": ((60, -110), -60, "second"), "TrapLid": ((180, -90), -80, "second"),
    "PlatedBallista": ((-250, 60), -62, "third"), "ShieldWall": ((120, 40), -90, "third"), "StandingSword": ((60, -120), -150, "third"),
    "DroppedAxe": ((-120, -110), -50, "third"), "GutWire": ((-220, -150), -90, "third"), "WhipPost": ((-330, -60), 60, "third"),
    "ShieldWallRound": ((-40, 60), -90, "fourth")}


def main():
    arguments = sys.argv[sys.argv.index("--") + 1:]
    folder = pathlib.Path(arguments.pop(0)).resolve()
    if "--kit" in arguments:
        k = arguments.index("--kit")
        sys.path.append(arguments[k + 1])
        del arguments[k:k + 2]
    import bpy
    from blender_kit import camera, fresh_scene, game_camera, person, use_graphics_card

    fresh_scene()
    material, cloth = surface(folder), surface(folder, True)
    shown = {}
    for name in arguments or MACHINES:
        made = [build(f"{name}_{part}", pile, np.asarray(about, float), cloth if part == "cloth" else material)
                for part, (pile, about) in MACHINES[name]().items()]
        for thing in made:
            save_fbx(thing, folder)
        (x, y), degrees, sheet = STAND[name]
        shown.setdefault(sheet, []).extend(made)
        whole = bpy.data.objects.new(name, None)
        bpy.context.scene.collection.objects.link(whole)
        for thing in made:
            thing.parent = whole
        whole.location, whole.rotation_euler = (x, y, 0), (0, 0, np.radians(degrees))
    dark_floor()
    person(place=(-70, 120, 0))
    use_graphics_card(96)
    two_lamps()
    for sheet, things in shown.items():
        for thing in (one for all_of_one in shown.values() for one in all_of_one):
            thing.hide_render = thing not in things
        game_camera(800, (10, 0, 90))
        taken(folder, f"{sheet}_game", (2560, 1440))
        camera((40, -560, 250), (22, 0, 78), 68)
        taken(folder, f"{sheet}_near", (2560, 1200))


if __name__ == "__main__":
    if "--" in sys.argv:
        main()
    else:
        count()
