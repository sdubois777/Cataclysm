"""The Rift's altar, the altar of Pact of Temptation and the Blood Altar: Demonic things of black stone, iron and what burns or bleeds.

Lengths are centimetres, z is up, a thing's zero lies on the floor in its middle and its front looks toward +x. The stone is thinned by Blender,
so the states can only be made there (`object_models.py`). They follow the page of looks the owner approved on 2026-12-23:
the Rift's altar is LOW AND SQUARE with fire in its middle, the pact's a LEANING STONE that holds out three iron hands, the Blood Altar a LONG TABLE.
"""

from __future__ import annotations

import numpy as np
from demon_parts import AHEAD, LEFT, UP, Block, Crack, Dark, Drum, Rock
from altar_heads import head as carved_head
from field import Ball, Cone, Tube
from war_parts import smooth_way, turn, unit

NOWHERE = (0.0, 0.0, 0.0)
#: How many triangles a state may have, all its parts together.
MOST = 15000


# the Rift's altar ------------------------------------------------------------------------------------------------------------

#: The middle of the bowl's rim, how wide the bowl is, and the three claws that hold it: at which turn each stands and how high it reaches.
RIM, WIDE = np.array((2.0, -1.0, 93.0)), 43.0
CLAWS = ((262, 131), (97, 125), (178, 138))
#: The two horned heads: on the two upper corners of the front, because the front looks to the camera. For each: at which turn it stands, how far out,
#: how high its middle is, how large it is. What they look like stands in `altar_heads.py`.
HEADS = ((43, 90, 84, 1.06), (-47, 92, 81, 1.12))


def head_axes(degrees, far, high):
    """Where a head's middle lies, and its directions in the world: out of its face, to its left, up its face."""
    ahead = turn(AHEAD, UP, degrees * 0.62)
    front, side = unit(ahead * 0.62 + UP * 0.78), np.cross(UP, ahead)
    return turn(AHEAD, UP, degrees) * far + UP * high, front, side, np.cross(front, side)


def head_in_place(number, middle=None, turned=None):
    """One of the two carved heads (`altar_heads.py`) as a part of its own: its pile, where its middle lies and the three angles it is turned by.

    It looks up and a little to the middle, so that the camera meets both faces. `middle` and `turned` (its three directions as columns) put it elsewhere."""
    degrees, far, high, size = HEADS[number]
    if turned is None:
        middle, front, side, up = head_axes(degrees, far, high)
        turned = np.column_stack((side, up, front))
    pile = carved_head(Dark(300 + number), number)
    pile.corners = [c * size for c in pile.corners]
    angles = np.degrees((np.arctan2(turned[2, 1], turned[2, 2]), np.arcsin(-turned[2, 0]), np.arctan2(turned[1, 0], turned[0, 0])))
    return pile, tuple(np.asarray(middle, float)), tuple(angles)


def heads():
    return {"head_left": head_in_place(0), "head_right": head_in_place(1)}


def claw(rock, degrees, high, seed, broken=False):
    """One of the three claws of stone that grow out of the block and close over the bowl's rim."""
    rng = np.random.default_rng(seed)
    out = turn(AHEAD, UP, degrees)
    side = np.cross(UP, out)
    way = [RIM * (1, 1, 0) + out * far + side * rng.uniform(-3, 3) + UP * up for far, up in ((60, 62), (70, 88), (69, 111), (58, high - 11), (38, high), (20, high - 13))]
    radii = [19, 15.5, 12.0, 9.6, 6.6, 1.6]
    if broken:
        way, radii = way[:3], [19, 15.5, 13.5]
    rock.field.add(Tube(way, radii), 3.0)
    # KNUCKLES where it bends, and a ridge down its back.
    for k in (1, 3) if not broken else (1,):
        rock.field.add(Ball(way[k] + out * 3, (radii[k] * 1.12,) * 3), 2.0)
    if not broken:
        for k in (1, 2, 3):
            rock.field.add(Cone(way[k] + out * radii[k] * 0.6, way[k] + out * (radii[k] + 6.5) + UP * 5, 4.6, 0.9), 1.2)


def altar_stone(seed=3, step=1.9):
    """A square block on a broken slab, its sides worn by grooves, the bowl's bed cut into its top."""
    rock = Rock((-142, -142, -6), (142, 142, 112), step, seed)
    rock.add(Block((-4, 3, 4), (218, 212, 24), UP, 3, (0.95, 0.94), 10, 21, 0.13), Block((64, -70, 4), (92, 86, 21), UP, 27, (0.9, 0.9), 6, 22), Block((-78, 66, 3), (76, 90, 19), UP, -18, (0.9, 0.9), 6, 23))
    rock.add(Block((0, 0, 48), (152, 148, 84), UP, -4, (0.88, 0.90), 6, 24, 0.07))
    # A HEAVY RIM above the faces, broken away at two corners.
    rock.add(Block((-2, 1, 84), (150, 146, 15), UP, -4, (0.95, 0.96), 8, 25, 0.12))
    # WORN GROOVES down its sides, no two alike.
    rng = np.random.default_rng(29)
    for degrees in (0, 90, 180, 270):
        out = turn(AHEAD, UP, degrees - 4)
        side = np.cross(UP, out)
        for s in (-34, -12, 11, 33):
            s, deep = s + rng.uniform(-4, 4), rng.uniform(76, 79)
            rock.field.cut(Cone(out * deep + side * s + UP * rng.uniform(16, 30), out * (deep - 5) + side * (s + rng.uniform(-3, 3)) + UP * 78, 4.6, 3.6), 1.2)
    rock.field.cut(Drum(RIM - (0, 0, 16), 24, WIDE - 6, WIDE + 6), 1.0)
    return rock


def claws(p, lost=(), only=None, step=1.9):
    """The three claws of a paler stone that hold the bowl, so that they stand out against the sooty block from above. `lost` is broken off."""
    for k, (degrees, high) in enumerate(CLAWS):
        if only is not None and k not in only:
            continue
        out = turn(AHEAD, UP, degrees) * 52 + RIM * (1, 1, 0)
        rock = Rock((*(out[:2] - 50), 46), (*(out[:2] + 50), high + 14), step, 80 + k)
        claw(rock, degrees, high, 70 + k, k in lost)
        p.stone(rock, 320 if k in lost else 520, rough=0.6, ash=1.0, shone=GLOW, pale=0.30)


#: The light of the bowl's coals on the stone round it and on the inner sides of the claws: from where, how far, how strong.
GLOW = (((*RIM[:2], RIM[2] + 9), 78.0, 1.0),)


#: The two sheets that split it: each runs through the middle, and together they part it in four.
def altar_cracks(wide=1.0):
    # THEY END AT THE RIM: the claws stand beside them and stay whole.
    return Crack((3, -4, 50), (1, 0.42, 0.10), 17.0 * wide, 172, 23, 51, 12, top=101), Crack((-3, 5, 48), (-0.38, 1, -0.08), 15.0 * wide, 172, 23, 52, 12, top=101)


def bowl(p, at, wide, burn=1.0):
    """A hammered bowl of black iron with a broad rim, nowhere quite round, with a dent in it, and coals in it."""
    at = np.asarray(at, float)
    k = wide / 35
    p.turned(at - (0, 0, 9), UP, [(0, 27 * k), (6, 32 * k), (11, 34.5 * k), (13, 35.6 * k), (13.4, 30.8 * k), (6, 27 * k)], "iron", 0, 0.006, ends=False)
    first, bare = p.piece(), len(p.faces)
    p.turned(at + (0, 0, 3.6), UP, [(-1.4, 35.2 * k), (-0.9, 36.3 * k), (0.5, 36.4 * k), (1.5, 35.2 * k), (1.8, 33.0 * k), (1.4, 31.2 * k), (-0.4, 30.4 * k)], "iron", 0, 0.004, ends=False)
    # THE SMITH'S BLOWS: it rises and falls a finger's breadth on its way round, and at one place something fell on it.
    for corners in p.corners[first:]:
        off = corners - at
        a, far = np.arctan2(off[:, 1], off[:, 0]), np.hypot(off[:, 0], off[:, 1])
        dent = np.exp(-(((a - 0.75 + np.pi) % (2 * np.pi) - np.pi) / 0.17) ** 2)
        far = far * (1 + 0.010 * np.sin(5 * a + 1) + 0.007 * np.sin(11 * a) - 0.075 * dent)
        corners[:, 0], corners[:, 1] = at[0] + np.cos(a) * far, at[1] + np.sin(a) * far
        corners[:, 2] += 0.5 * np.sin(3 * a + 2) + 0.35 * np.sin(8 * a) - 2.6 * dent
    # BLACK from the fire, here more and there less, and no edge of it is bright.
    for face, colour in zip(p.faces[bare:], p.colours[bare:], strict=True):
        spot = np.vstack(p.corners)[list(face)] - at
        colour[:, 1], colour[:, 2] = 0, 0.10 + 0.10 * np.sin(4 * np.arctan2(spot[:, 1], spot[:, 0]) + 1)
    p.embers(at + (0, 0, -4), 30.0 * k, 9, 28, 14, burn)


#: The three chains (a fourth would lie behind the altar, where the camera never sees it): where each leaves the altar, and where its stake stands in the floor. No two are equally long or tight.
TIES = (((68, 64, 44), (150, 118), 4), ((-64, 64, 58), (-96, 168), 9), ((64, -68, 42), (92, -170), 7))


def stake(p, at, lean, high=24):
    """A forged iron spike, four-sided, driven aslant into the floor; blows have spread its head and bent it over."""
    first = p.piece()
    p.iron([(0, 0, -5), (0.6, 0.3, high * 0.6), (-0.5, 0.8, high)], (7.4, 7.0, 6.4), (6.8, 6.4, 6.0), AHEAD, 1.3, 14, 0.4)
    p.iron([(-0.7, 0.6, high - 1.5), (-1.6, 1.4, high + 3.5)], (12.5, 9.5), (11, 9), AHEAD, 2.6, 9, 0.7)
    lean = unit(lean)
    p.lay(first, np.cross(UP, lean), np.degrees(np.arccos(lean[2])))
    p.lay(first, to=(*at, 0))


def altar_iron(p, rock, loose=()):
    for k, (root, foot, sag) in enumerate(TIES):
        root, foot = np.array(root, float), np.array((*foot, 14.0))
        out = unit(root * (1, 1, 0))
        p.ring(root + out * 3, np.cross(out, UP), 7, 1.9, 4, 10)
        if k in loose:
            # THIS CHAIN HAS BROKEN: one end lies on the floor beside the altar.
            p.chain([root + out * 9 - (0, 0, 5), root + out * 14 - (0, 0, root[2] - 6), root * (0.7, 0.7, 0) + foot * (0.36, 0.36, 0) + (0, 0, 3)], 34, 2.4)
        else:
            p.chain([root + out * 9 - (0, 0, 4), foot], 34, 2.4, sag=sag)
        stake(p, foot[:2] + out[:2] * 3, out + (0, 0, 1.8))
    # A HAMMER struck the stakes, and the first link of each chain rubs in its ring.
    p.rubbed(*[((*foot, 26.0), 10) for _, foot, _ in TIES], *[(np.array(root) + unit(np.array(root) * (1, 1, 0)) * 6, 10) for root, _, _ in TIES])


def rift_whole():
    p, rock = Dark(301), altar_stone()
    altar_iron(p, rock)
    p.stone(rock, 3100, ash=0.12, shone=GLOW, pale=-0.08)
    claws(p)
    bowl(p, RIM, WIDE)
    return {"whole": (p, NOWHERE, NOWHERE), **heads()}


def rift_cracked():
    """Two wide clefts burn through it from the rim down to the floor, a claw is off and lies before it, a chain has broken."""
    p, rock = Dark(301), altar_stone()
    altar_iron(p, rock, (0,))
    first = p.piece()
    p.sunk = False
    fallen = Rock((-40, -40, 60), (110, 40, 170), 1.9, 5)
    claw(fallen, 0, CLAWS[0][1], 70)
    p.stone(fallen.piece((Crack((60, 0, 104), (0, 0.1, 1), 1, 90, 1, 53, 5), 1)), 560, pale=0.30)
    p.lay(first, LEFT, 96, about=(60, 0, 110))
    p.lay(first, UP, -74, about=(60, 0, 110))
    p.lay(first, to=(6, -132, 0))
    p.on_floor(first, 2)
    p.sunk = True
    p.stone(rock.crack(*altar_cracks()), 3000, ash=0.12, shone=GLOW, pale=-0.08)
    claws(p, (0,))
    bowl(p, RIM, WIDE)
    return {"cracked": (p, NOWHERE, NOWHERE), **heads()}


def rift_broken():
    """Split in four, cold. The floor slab stays where it was; each quarter of the block lies on its flattest side beside the others.

    The bowl has rolled off to the front and lies on its rim, its dead coals before it."""
    p, rock, (one, two) = Dark(321), altar_stone(), altar_cracks()
    ground = Crack((0, 0, 21), (0.03, 0.02, 1), 1, 200, 1, 55, 2)
    p.stone(rock.piece((ground, -1)).crack(one, two), 1300)
    # EACH QUARTER: on which side of both sheets, where it lies, how far it is turned and how deep it sits between the slabs.
    for a, b, to, spun, deep in ((1, 1, (84, 80), 24, 6), (-1, 1, (-72, 90), -31, 9), (-1, -1, (-88, -62), 12, 4), (1, -1, (66, -90), -20, 11)):
        part, first = rock.piece((one, a), (two, b), (ground, 1), gap=1.5), p.piece()
        spots = part.points[part.field.d < 0]
        middle = spots.mean(0)
        p.sunk = False
        p.stone(part, 1150, ash=0.3, pale=-0.04)
        # ITS FLATTEST WAY is turned up, so that it lies as low as it can.
        flat = np.linalg.eigh(np.cov((spots - middle)[::7].T))[1][:, 0]
        flat = flat * np.sign(flat[2])
        p.lay(first, np.cross(flat, UP) + (1e-6, 0, 0), np.degrees(np.arccos(np.clip(flat[2], -1, 1))) + 6, about=middle)
        p.lay(first, UP, spun, about=middle)
        p.lay(first, to=(to[0] - middle[0], to[1] - middle[1], 0))
        p.on_floor(first, deep)
    # ONE HEAD lies before it and looks up, dark; the other burst.
    # Its left, up its face, out of it: on its back, and a little to the player's side.
    turned = turn(turn(np.array(((0.0, 1, 0), (-1, 0, 0), (0, 0, 1))), LEFT, 14), UP, -34).T
    fallen, *_ = head_in_place(1, NOWHERE, turned)
    low = (np.vstack(fallen.corners) @ turned.T)[:, 2].min()
    lying = head_in_place(1, (142, -86, -low - 7), turned)
    # TWO CLAWS lie apart, broken off; the third burst with the stone under it.
    for k, to, spun in ((0, (120, 92), 40), (2, (-138, 18), 160)):
        first = p.piece()
        p.sunk = False
        claws(p, only=(k,))
        p.lay(first, turn(LEFT, UP, CLAWS[k][0]), 98)
        middle = np.vstack(p.corners[first:]).mean(0)
        p.lay(first, to=-middle)
        p.lay(first, UP, spun)
        p.lay(first, to=(*to, 0))
        p.on_floor(first, 2)
        p.cool(first)
    first = p.piece()
    bowl(p, NOWHERE, WIDE, 0.6)
    p.lay(first, (0.35, 1, 0), 63)
    p.lay(first, to=(148, -8, 0))
    p.on_floor(first, 3)
    p.embers((172, -18, -1.5), 24, 6, 11, 6, 0.6, 1.3)
    for root, foot, _ in TIES:
        foot = np.array((*foot, 14.0))
        out = unit(np.array(root, float) * (1, 1, 0))
        stake(p, foot[:2] + out[:2] * 3, out * 1.6 + (0, 0, 1.3), 18)
        side = np.cross(UP, out) * p.rng.uniform(-30, 30)
        p.chain([foot * (1, 1, 0) + (0, 0, 9), foot * (0.86, 0.86, 0) + side * 0.8 + (0, 0, 2.5), foot * (0.72, 0.72, 0) + side + (0, 0, 2.5)], 15, 2.0)
    return {"broken": (p, NOWHERE, NOWHERE), "head_right": lying}


RIFT = {"whole": (rift_whole, 0.6), "cracked": (rift_cracked, 1.0), "broken": (rift_broken, 0.0)}


# the altar of Pact of Temptation ---------------------------------------------------------------------------------------------

#: The three hands: where the arm leaves the stone, where the palm's middle lies, which way the palm looks, and how large the hand is.
#: The page of looks gives it three, one for each pact the game offers (`PactsOffered`).
HANDS = (((4, -36, 78), (62, -66, 122), (0.16, -0.10, 1), 1.85), ((2, 4, 118), (56, 14, 172), (0.20, 0.02, 1), 2.05), ((6, 44, 54), (70, 78, 88), (0.18, 0.12, 1), 1.75))


def pact_stone(seed=7, step=1.9):
    """A leaning stone, broad and torn at its top, wedged into a split floor slab; chips lie at its foot."""
    rock = Rock((-88, -96, -6), (96, 96, 186), step, seed)
    rock.add(Block((4, 0, 2), (150, 158, 20), UP, -8, (0.93, 0.93), 10, 71, 0.14), Block((36, 56, 4), (64, 60, 20), UP, 30, (0.9, 0.85), 6, 72))
    lean = 13.0
    for k, (at, size, spun, taper) in enumerate((((-16, -2, 42), (62, 116, 92), 4, (0.92, 0.95)), ((-21, 8, 96), (54, 100, 78), -5, (0.86, 0.92)), ((-30, -14, 136), (44, 68, 76), 9, (0.55, 0.34)), ((-24, 36, 118), (40, 40, 44), -14, (0.5, 0.42)))):
        block = Block(at, size, UP, spun, taper, 7, 74 + k, 0.12)
        block.normals = turn(block.normals, LEFT, -lean)
        rock.add(block)
    for at, size, about, degrees, k in (((-46, 44, 20), (30, 34, 46), LEFT, 24, 81), ((-40, -50, 16), (34, 30, 40), LEFT, 31, 82)):
        rock.add(Block(at, size, about, degrees, (0.6, 0.6), 5, k, 0.13))
    return rock


def ahead_of(palm, looks, arm):
    """The way a hand's fingers point: away from its arm, square to where the palm looks."""
    way = np.asarray(palm, float) - np.asarray(arm, float)
    return unit(way - unit(looks) * (way @ unit(looks)))


def hand(palm, looks, arm, size, seed, left):
    """An open hand of black iron, its palm up: a rock of its own in place."""
    rng = np.random.default_rng(seed)
    palm, looks = np.asarray(palm, float), unit(looks)
    ahead = ahead_of(palm, looks, arm)
    side = np.cross(looks, ahead) * (1 if left else -1)
    rock = Rock(palm - 34 * size, palm + 34 * size, 1.15, seed)
    at = lambda a, s, u: palm + size * (a * ahead + s * side + u * looks)  # noqa: E731
    # THE WRIST is bent: the forearm's two bars come from below, the palm lies flat on them like a dish.
    for s in (-3.0, 3.0):
        rock.field.add(Tube([at(-15, s * 0.9, -20), at(-13.5, s, -9), at(-7, s, -4.2)], [2.5 * size, 2.9 * size, 2.5 * size]), 0.5)
    # THE PALM is four bars with gaps between them, held by a plate behind.
    for s in (-7.2, -2.4, 2.4, 7.0):
        rock.field.add(Cone(at(-9, s * 0.62, -3.6), at(9, s * 1.24, -2.2), 2.5 * size, 2.7 * size), 0.6)
    rock.field.add(Cone(at(-5, -4.0, -4.8), at(-3, 4.0, -4.8), 3.6 * size, 3.6 * size), 1.0)
    # FOUR FINGERS and a thumb, bony: thin between the joints, thick at them, a pointed claw at the end.
    for k, s in enumerate((-9.6, -3.2, 3.2, 9.4)):
        long = (0.98, 1.16, 1.08, 0.86)[k] * rng.uniform(0.94, 1.06)
        spread, bend = s * 0.058, np.array((16, 52, 88)) + rng.uniform(-11, 11, 3)
        here = at(10, s, -1.6)
        for part, (length, thick) in enumerate(((12.0, 2.5), (9.6, 2.15), (9.4, 1.9))):
            b = np.radians(bend[part])
            way = unit(np.cos(b) * (ahead + spread * side) + np.sin(b) * looks)
            there = here + way * length * long * size
            rock.field.add(Ball(here, (thick * 1.32 * size,) * 3), 0.6)
            rock.field.add(Cone(here, there, thick * size, thick * (0.80 if part < 2 else 0.20) * size), 0.6)
            here = there
    here = at(-3, -8.5, -1.6)
    for length, thick, way in ((11, 2.9, (0.35, -0.95, 0.30)), (9.5, 2.4, (0.55, -0.60, 0.70)), (8.5, 2.0, (0.55, 0.0, 0.95))):
        way = unit(way[0] * ahead + way[1] * side + way[2] * looks)
        there = here + way * length * size
        rock.field.add(Ball(here, (thick * 1.25 * size,) * 3), 0.6)
        rock.field.add(Cone(here, there, thick * size, thick * (0.7 if thick > 2 else 0.2) * size), 0.6)
        here = there
    return rock


#: How far each wrist bends as its hand closes, in degrees, and which way each part of a finger then points: 0 ahead, 90 out of the palm, 180 back to the wrist.
WRISTS, FOLDS = (16, 26, 20), (84, 182, 262)
#: Where the last line of light in a fist is broken, along its length from 0 to 1.
LINE_GAPS = (0.35, 0.75)
#: Where the four knuckles of a fist lie across the hand, and how long each finger is beside the others.
KNUCKLES, FINGERS_LONG = (-9.3, -3.1, 3.1, 9.0), (0.96, 1.08, 1.02, 0.86)


def fist(palm, looks, arm, size, seed, left, bend):
    """The same hand closed: every finger bent at all three joints, the thumb over the first two, the wrist bent. The rock and a line for the last of the light."""
    rng = np.random.default_rng(seed)
    palm, looks = np.asarray(palm, float), unit(looks)
    ahead = ahead_of(palm, looks, arm)
    side = np.cross(looks, ahead) * (1 if left else -1)
    # THE FOREARM STAYS where the open hand has it, and the hand turns about the wrist.
    wrist, b = palm - size * (12 * ahead + 5 * looks), np.radians(bend)
    below = [palm + size * (-15 * ahead + s * 0.9 * side - 20 * looks) for s in (-3.0, 3.0)]
    ahead, looks = np.cos(b) * ahead + np.sin(b) * looks, np.cos(b) * looks - np.sin(b) * ahead
    middle = wrist + size * (12.5 * ahead + 2.5 * looks)
    at = lambda a, s, u: middle + size * (a * ahead + s * side + u * looks)  # noqa: E731
    rock = Rock(middle - 32 * size, middle + 32 * size, 1.0, seed)

    def egg(where, along, across, high, soft):
        one = Ball(where, np.array((along, across, high)) * size)
        one.m = np.stack((ahead, side, looks), 1)
        rock.field.add(one, soft)

    for s, foot in zip((-3.0, 3.0), below, strict=True):
        rock.field.add(Tube([foot, wrist + size * (s * side - 2 * looks), at(-6, s, -3.0)], [2.5 * size, 2.9 * size, 2.7 * size]), 0.5)
    # THE PALM AND ITS BACK, one bar behind each finger, and what the fingers are pressed into.
    for s in KNUCKLES:
        rock.field.add(Cone(at(-9, s * 0.62, -2.8), at(8.5, s, -1.8), 2.9 * size, 2.9 * size), 0.8)
    rock.field.add(Cone(at(-5, -4.0, -3.4), at(-3, 4.0, -3.4), 4.0 * size, 4.0 * size), 1.2)
    egg(at(1, 0, 1.6), 9.5, 9.6, 4.6, 1.0)
    egg(at(-5.5, 6.0, 1.0), 6, 4.2, 4, 1.5)
    ways = []
    for k, s in enumerate(KNUCKLES):
        folds = np.radians(np.array(FOLDS) + rng.uniform(-4, 4, 3))
        here = at(10.0 + (0, 1.0, 0.5, -1.0)[k], s, -1.8)
        way = [here]
        # A KNUCKLE stands out ahead and above, and leaves a groove to the next one.
        egg(here, 3.8, 2.95, 3.8, 0.4)
        for part, (length, thick) in enumerate(((11.2, 2.85), (9.8, 2.75), (8.6, 2.4))):
            there = here + size * FINGERS_LONG[k] * length * (np.cos(folds[part]) * ahead + np.sin(folds[part]) * looks)
            if part:
                egg(here, 3.2, 2.9, 3.2, 0.5)
            rock.field.add(Cone(here, there, thick * size, thick * (0.94 if part < 2 else 0.4) * size), 0.4)
            way.append(there)
            here = there
        ways.append(way)
    # THE THUMB comes up beside the first finger and lies over it and the second.
    thumb = [at(-6, -8.2, -0.4), at(1.5, -13.0, 5.6), at(5.6, -9.6, 13.4), at(4.4, -1.2, 14.4)]
    egg(thumb[0], 5.6, 4.2, 4.2, 1.4)
    for k, (thick, end, joint) in enumerate(((3.7, 3.0, 0), (3.0, 2.7, 3.4), (2.75, 1.35, 3.1))):
        if joint:
            rock.field.add(Ball(thumb[k], (joint * size,) * 3), 0.5)
        rock.field.add(Cone(thumb[k], thumb[k + 1], thick * size, end * size), 0.4)
    # BETWEEN THE SECOND FINGER AND THE THIRD, a little out from the bones' middle.
    out = (ahead * 0.7 - looks * 0.4, ahead * 0.75 + looks * 0.75, looks * 0.7 - ahead * 0.8)
    line = [(a + b) / 2 + o * size for a, b, o in zip(ways[1], ways[2], out, strict=False)]
    return rock, line


def hands(closed):
    p = Dark(402 + closed)
    for k, (root, palm, looks, size) in enumerate(HANDS):
        p.sunk = False
        rock, line = fist(palm, looks, root, size, 420 + k, k != 0, WRISTS[k]) if closed else (hand(palm, looks, root, size, 420 + k, k != 0), ())
        root, palm, up, ahead = np.asarray(root, float), np.asarray(palm, float), unit(looks), ahead_of(palm, looks, root)
        # THE FLAME'S LIGHT on the inside of the fingers.
        light = () if closed else ((palm + ahead * 5 * size + up * 7 * size, 24 * size, 0.62),)
        p.stone(rock, 2300 if closed else 830, rough=0.13 if closed else 0.22, chips=3.0, ash=0.35, surface="iron", shone=light)
        if closed:
            # NO LIGHT IS LEFT but one dull red line between two fingers: what the hand took still burns in it.
            first = len(p.faces)
            way = smooth_way(line, 21)
            p.rope(way, 0.70 * size, 5, count=21, surface="iron", soft=0.0)
            points = np.vstack(p.corners)
            for face, colour in zip(p.faces[first:], p.colours[first:], strict=True):
                # IT DIES AWAY toward both its ends, and in two dark gaps: three pieces, none as long as another.
                along = np.linalg.norm(points[list(face)][:, None] - way, axis=-1).argmin(1) / 20
                whole = np.clip(np.min([np.abs(along - gap) for gap in LINE_GAPS], 0) * 10 - 0.5, 0, 1)
                colour[:, 3] = 1 - 0.95 * whole * np.sin(np.pi * np.clip(along, 0.06, 0.94)) ** 0.8
        # THE ARM rises steeply out of the stone: two forged bars like the bones of a forearm, a torn cuff where they end in the wrist.
        side = unit(np.cross(up, ahead))
        wrist = palm - ahead * 15 * size - up * 19 * size
        elbow = root * 0.45 + wrist * 0.55 + (wrist - root) * (1, 1, 0) * 0.28 - (0, 0, 12)
        before = len(p.colours)
        for s in (-1, 1):
            p.iron([root - unit(elbow - root) * 14 + side * 4 * s, elbow + side * 6.5 * s, wrist + side * 2.8 * s * size], (8.0, 7.0, 6.6), (7.6, 6.6, 6.4), AHEAD, 1.4, 22, 0.4)
        for colour in p.colours[before:]:
            colour[:, 1] *= 0.3
        along = unit(wrist - elbow)
        p.turned(wrist - along * 15, along, [(0, 6.6 * size), (7, 6.0 * size), (18, 8.8 * size), (17, 8.0 * size), (7, 5.2 * size)], "iron", 9, 0.09, ends=False, wear=0.25)
        p.ring(root + unit(elbow - root) * 7, elbow - root, 12.5, 2.6, 4, 12, "iron")
        if not closed:
            # A HANDFUL OF EMBERS, one large piece in the middle of smaller ones.
            for a, off, size_, hot in ((0, 0, 5.4, 1.0), (0.4, 6.2, 3.5, 0.8), (2.0, 5.6, 4.0, 1.0), (3.4, 6.4, 3.2, 0.6), (4.9, 5.6, 3.7, 0.9)):
                p.coal(palm + ahead * 5.0 * size + up * (4.6 if a == 0 else 2.6) * size + off * size * 0.9 * (np.cos(a) * ahead + np.sin(a) * side), size_ * size, hot)
    return p


def pact_base():
    p, rock = Dark(401), pact_stone()
    p.girdle(rock, (-14, 2, 64), (-0.22, 0.05, 1), 8, 2.0, 11)
    # AN OLD CHAIN over its shoulder that holds nothing any more.
    p.stone(rock, 1930, ash=0.5)
    p.chain([(-2, -56, 66), (10, -66, 34), (30, -74, 3), (62, -78, 2.5)], 18, 2.2)
    return p


def pact_offering():
    return {"stone": (pact_base(), NOWHERE, NOWHERE), "hands_open": (hands(False), NOWHERE, NOWHERE)}


def pact_taken():
    return {"stone": (pact_base(), NOWHERE, NOWHERE), "hands_closed": (hands(True), NOWHERE, NOWHERE)}


PACT = {"offering": (pact_offering, 1.0), "taken": (pact_taken, 0.15)}


# the Blood Altar -------------------------------------------------------------------------------------------------------------

#: The basin: its middle at the table's top, how wide it is, and how deep. The blood's surface is a part of its own that rises from DRY to FULL.
BASIN, ROUND, DEEP = np.array((0.0, 0.0, 96.0)), 47.0, 21.0
WET = "blood"
#: Where along the table the gutter leaves the basin, toward its front.
GUTTER = -25.0
#: Full, it stands a hand higher than half full: at the table's top, above the gutter's bottom.
DRY, HALF_FULL, FULL = BASIN[2] - DEEP - 4, BASIN[2] - 7.0, BASIN[2]


def blood_stone(seed=11, step=1.9):
    """A long table: a thick slab on two uneven feet, a round basin in it, two channels that lead there from its ends, and a gutter from it over the edge."""
    rock = Rock((-76, -146, -6), (76, 146, 122), step, seed)
    rock.add(Block((2, 0, 2), (112, 236, 16), UP, 2, (0.93, 0.95), 10, 91, 0.12))
    rock.add(Block((0, -72, 42), (74, 56, 78), UP, 6, (1.08, 0.86), 6, 92, 0.12), Block((2, 74, 42), (70, 62, 72), UP, -9, (1.1, 0.84), 6, 93, 0.12), Block((-4, 0, 44), (52, 104, 70), UP, 2, (1.0, 1.0), 5, 94, 0.1))
    rock.add(Block((0, 4, 84), (116, 258, 27), UP, -1, (1.05, 1.02), 12, 95, 0.09))
    # A RAISED REST at one end and a broken one at the other: on this table somebody lay.
    rock.add(Block((-4, 113, 101), (84, 25, 24), UP, 3, (0.86, 0.7), 5, 96, 0.13), Block((26, -116, 98), (40, 22, 16), UP, -6, (0.7, 0.6), 4, 97, 0.14))
    rock.field.cut(Drum(BASIN - (0, 0, DEEP), 60, ROUND - 4, ROUND + 6), 2.5)
    for way in (((0, 40, 97), (-3, 74, 99.5), (3, 99, 102)), ((0, -40, 97), (5, -78, 99.5), (-6, -112, 102)), ((2, 88, 100.5), (24, 101, 101.5)), ((4, -84, 100), (-24, -104, 101.5)), ((36, GUTTER, 95.5), (74, GUTTER + 2, 91.5))):
        for a, b in zip(way[:-1], way[1:], strict=True):
            rock.field.cut(Cone(a, b, 5.4, 4.6), 1.5)
    # THE GUTTER is open above all the way to the edge; two shallow hollows in the rim are where it runs over besides.
    for a, b, ra, rb in (((37, GUTTER, 101.5), (80, GUTTER + 2, 98.0), 6.0, 6.4), ((36, 15, 100.0), (80, 16, 98.4), 5.6, 6.2), ((-36, -4, 99.4), (-80, -6, 97.6), 5.8, 6.4)):
        rock.field.cut(Cone(a, b, ra, rb), 1.5)
    return rock


def worn_smooth(corners, away):
    """How much bodies have rubbed the table's top: most in its middle, not at all at its sides."""
    far = np.hypot(corners[:, 0] / 56, corners[:, 1] / 108)
    return np.clip(2.4 - 2.0 * far, 0, 1) * np.clip(away[:, 2] * 3 - 1.2, 0, 1) * (corners[:, 2] > 70)


def old_blood(corners, away):
    """Where blood has dried into the stone: in and round the basin, along the channels, in the gutter and down the side below it."""
    x, y, z = corners.T
    top = np.clip(1.75 - 1.35 * np.hypot(x / 44, y / 82), 0, 1) * np.clip(away[:, 2] * 2.5 - 0.4, 0, 1)
    basin = (np.hypot(x, y) < ROUND + 9) * 1.0
    along = np.clip(1.6 - np.abs(x) / 11, 0, 1) * (np.abs(y) < 112) * np.clip(away[:, 2] * 2.5, 0, 1)
    gutter = np.clip(1.7 - np.abs(y - GUTTER) / 10, 0, 1) * (x > 30)
    return np.max((top, basin, along, gutter), 0) * (z > 62)


def wet_places(p, corners):
    """Where a pool's corners lie in the picture: laid on from above, and so much larger that the strip holds the whole pool. Its waves are broad and calm by that."""
    low, tall = p.strip(WET)
    wide = np.ptp(corners[:, 1])
    return np.column_stack(((corners[:, 0] - corners[:, 0].min()) / wide * tall / 200, low + (corners[:, 1] - corners[:, 1].min()) / wide * tall / 200))


def surface_of_blood(p, radius=ROUND + 3, rock=None, wet=0.0):
    """The blood itself, a hand's breadth thick at the edge so that no gap shows: flat, a little raised at the stone as thick liquid is.

    ONE DARK RED at every height: a brighter one read as a warning on the floor. That the altar is full is said by the height, the streams and the pools.
    `rock`: where the basin's rim is lower than the blood, its edge bends down to the stone there. `wet`: 1 is the wettest."""
    n = p.sides(radius)
    a = np.arange(n) / n * 2 * np.pi
    corners = [np.array((0, 0, 0.0))]
    for share, up in ((0.62, 0.0), (0.86, 0.03), (0.95, 0.15), (1.0, 0.4)):
        corners += list(np.stack((np.cos(a) * radius * share, np.sin(a) * radius * share, 0 * a + up), 1))
    corners = np.array(corners)
    if rock is not None:
        for corner in corners[-n:]:
            on = on_stone(rock, corner + (*BASIN[:2], FULL), -UP)
            if rock.field.at((corner + (*BASIN[:2], FULL))[None])[0] > 0 and on is not None:
                corner[2] = on[2] - FULL - 0.5
    faces = [(0, 1 + k, 1 + (k + 1) % n) for k in range(n)]
    for i in range(3):
        faces += [(1 + i * n + k, 1 + (i + 1) * n + k, 1 + (i + 1) * n + (k + 1) % n, 1 + i * n + (k + 1) % n) for k in range(n)]
    places = wet_places(p, corners)
    of_ring = lambda values: np.repeat(values, (1, *[n] * 4))  # noqa: E731
    p.add(corners, faces, [places[list(f)] for f in faces], of_ring((0.0, 0.02, 0.02, 0.05, 0.42)), wear=np.full(len(faces), wet), shade=0.78 * of_ring((0.62, 0.72, 0.82, 0.84, 0.45)))


def on_stone(rock, start, towards):
    """The first place where the stone is met on the way from `start`, or None."""
    way = np.asarray(start, float) + unit(towards) * np.linspace(0, 130, 260)[:, None]
    inside = rock.field.at(way) < 0
    return way[np.argmax(inside)] if inside.any() else None


def pool(p, middle, size, seed, fresh=False):
    """A wet pool on the floor, thin as a leaf at its edge and nowhere thicker than half a centimetre. Slabs lie under it: it stands back a little on each of them and
    has run on in the joints between two, so that its rim is not one smooth curve. Returns its outline and which way is out."""
    rng = np.random.default_rng(seed)
    around = 3 * p.sides(max(size) * 1.25) if max(size) > 40 else 44
    a = np.arange(around) / around * 2 * np.pi
    small = min(1.0, min(size) / 45)
    lobes = 1 + sum(k * np.sin(n * a + rng.uniform(0, 6)) for n, k in ((2, 0.13), (3, 0.10), (5, 0.055), (8, 0.03 * small)))
    edge = np.column_stack((np.cos(a) * size[0] * lobes, np.sin(a) * size[1] * lobes))
    # SLABS as wide as the floor's: how far a place of the rim lies from the nearest joint.
    slabs = np.stack(np.meshgrid(np.arange(-4, 5), np.arange(-4, 5)), -1).reshape(-1, 2) * 46.0 * max(small, 0.6)
    slabs = slabs + rng.uniform(-15, 15, slabs.shape)
    far_off = np.linalg.norm(edge[:, None] - slabs[None], axis=2)
    two = np.argsort(far_off, axis=1)[:, :2]
    joint = (np.take_along_axis(far_off, two[:, 1:], 1) - np.take_along_axis(far_off, two[:, :1], 1))[:, 0] / 2
    # NOT EVERY JOINT is as deep: in some it ran far, in others hardly.
    ran = rng.uniform(0.5, 9.5, len(slabs))[two.min(1)] * rng.uniform(0.6, 1.1, len(slabs))[two.max(1)]
    out = 1.0 + ran * np.exp(-((joint / 3.6) ** 2)) - 2.2 * np.clip(joint / 16, 0, 1)
    out = (np.roll(out, 1) + 2 * out + np.roll(out, -1)) / 4 * small
    way = np.roll(edge, -1, 0) - np.roll(edge, 1, 0)
    inward = unit(np.column_stack((-way[:, 1], way[:, 0])))
    # HOW FAR IN from the outline, how high, and how much of the run in a joint reaches there.
    profile = ((0.0, 0.03, 1.0), (0.6, 0.16, 0.95), (2.4, 0.32, 0.7), (8.0, 0.42, 0.25))
    rings = [np.column_stack((edge + inward * (far * small - out * share)[:, None], np.full(around, up))) for far, up, share in profile]
    last = len(profile) - 1
    corners = np.vstack((*rings, [(0, 0, 0.45)])) + (*middle, 0)
    faces = [(i * around + k, i * around + (k + 1) % around, (i + 1) * around + (k + 1) % around, (i + 1) * around + k) for i in range(last) for k in range(around)]
    faces += [(last * around + k, last * around + (k + 1) % around, (last + 1) * around) for k in range(around)]
    places = wet_places(p, corners)
    # A SMALL FRESH ONE is red all over: it lies in the table's shadow and has to be seen there.
    dry, light = ((0.30, 0.12, 0.05, 0.0, 0.0), (0.75, 0.95, 1.0, 1.0, 1.0)) if fresh else ((0.65, 0.45, 0.18, 0.10, 0.25), (0.30, 0.42, 0.44, 0.24, 0.12))
    p.add(corners, faces, [places[list(f)] for f in faces], np.repeat(dry, (*[around] * 4, 1)), shade=np.repeat(light, (*[around] * 4, 1)))
    return rings[0][:, :2] + middle, -inward


#: Where it runs over: at which place along the table, to which side, half as wide as each stream is.
STREAMS = ((GUTTER, 1, 4.6), (15, 1, 4.4), (-4, -1, 5.0))


#: The pools of the full altar: middle, half as wide each way, seed, how many drops lie round it.
POOLS = (((84, -5), (74, 98), 61, 40), ((-82, -6), (54, 62), 62, 24))


def drop(p, at, size, long=1.0, degrees=0.0):
    """One drop on the floor, a flat bead, round to egg-shaped: its blunt end lies ahead, where it was going."""
    n = max(7, p.sides(size * long))
    a = np.arange(n) / n * 2 * np.pi
    high, egg = min(0.5, size * 0.2), 0.35 * (long - 1)
    shares = ((1.0, 0.05), (0.72, 0.85 * high)) if size > 1.3 else ((1.0, 0.05),)
    rings = [turn(np.column_stack((np.cos(a) * size * long * share, np.sin(a) * size * share * (1 + egg * np.cos(a)), 0 * a + up)), UP, degrees) for share, up in shares]
    corners = np.vstack((*rings, [(0, 0, high)])) + (*at, 0)
    last = len(rings) - 1
    faces = [(i * n + k, i * n + (k + 1) % n, (i + 1) * n + (k + 1) % n, (i + 1) * n + k) for i in range(last) for k in range(n)] + [(last * n + k, last * n + (k + 1) % n, (last + 1) * n) for k in range(n)]
    low, tall = p.strip(WET)
    p.add(corners, faces, [np.stack((0.4 + (corners[list(f), 0] - at[0]) / 200, low + tall / 400 + (corners[list(f), 1] - at[1]) / 200), 1) for f in faces], shade=np.full(len(corners), 0.62))


def splashes(p, edge, out, count, seed):
    """Drops round a pool: many small ones close to it, few large ones, and the further out the fewer. None lies under the table."""
    rng, lie = np.random.default_rng(seed), []
    for size in np.sort(np.concatenate((rng.uniform(0.5, 1.2, round(count * 0.7)), rng.uniform(1.3, 3.0, round(count * 0.22)), rng.uniform(4.2, 6.0, max(1, round(count * 0.06))))))[::-1]:
        for _ in range(60):
            k = rng.integers(len(edge))
            far = size + 1.5 + rng.exponential(13)
            at = edge[k] + out[k] * far + rng.uniform(-3, 3, 2)
            if (abs(at[0]) > 66 or abs(at[1]) > 140) and np.linalg.norm(edge - at, axis=1).min() > size * 1.5 + 0.8 and all(np.linalg.norm(at - other) > size * 1.5 + s * 1.5 + 0.5 for other, s in lie):
                drop(p, at, size, 1 + min(far / 90, 0.45) * rng.uniform(0.3, 1), np.degrees(np.arctan2(out[k][1], out[k][0])) + rng.uniform(-20, 20))
                lie.append((at, size))
                break


def overflow(p, rock, streams=STREAMS, pools=POOLS, level=FULL):
    """When it is full it runs over the rim in three streams, over the table's edge and down its side, and from there it falls into the pool. Half full it has run
    only through the gutter, and a small puddle lies there: from above the player reads dry, half and full by what is on the floor."""
    for y, sign, wide in streams:
        # UNDER THE SURFACE it begins, so that nobody sees where.
        way = [np.array((sign * 31.0, y, level - 3.2))]
        edge = max((on for z in np.linspace(68, 96, 15) if (on := on_stone(rock, (sign * 100, y, z), -AHEAD * sign)) is not None), key=lambda on: on[0] * sign)
        for x in np.linspace(46, abs(edge[0]) - 3, 5) * sign:
            on = on_stone(rock, (x, y + p.rng.uniform(-1.2, 1.2), 125), -UP)
            if on is not None and on[2] > 80:
                way.append(on)
        # DOWN THE SLAB'S SIDE it lies on the stone; where the slab ends it does not follow the stone inward but falls.
        for z in np.linspace(way[-1][2] - 7, 70, 4):
            y += p.rng.uniform(-1.5, 1.5)
            on = on_stone(rock, (sign * 100, y, z), -AHEAD * sign)
            way.append(np.array((max(abs(on[0]) if on is not None else 0, abs(edge[0]) - 1) * sign, y, z)))
        for z in (52, 34, 17, 5):
            way.append(np.array((way[-1][0] + sign * 0.8, y + p.rng.uniform(-1.0, 1.0), z)))
        way.append(np.array((way[-1][0] + sign * 9, y, 0.3)))
        # A STREAM IS FLAT: broad where it comes over the edge, narrower as it falls, broad again where it stands.
        way = np.array(way)
        far = np.linspace(0, 1, len(way))
        broad = wide * np.interp(far, (0, 0.35, 0.6, 0.85, 1), (1.15, 1.2, 1.1, 0.7, 1.6)) * p.rng.uniform(0.9, 1.1, len(way))
        # AND THIN: a finger on the stone, less where it runs out on the floor.
        thick = np.interp(far, (0, 0.15, 0.5, 0.9, 1), (0.3, 0.45, 0.8, 0.9, 0.25))
        rings = []
        for k in range(len(way)):
            along = unit(way[min(k + 1, len(way) - 1)] - way[max(k - 1, 0)])
            off = unit(np.cross(along, LEFT) * sign)
            rings.append([way[k] + LEFT * s * broad[k] * sign + off * up * thick[k] for s, up in ((-1, -0.8), (-0.68, 1.3), (0, 1.9), (0.68, 1.3), (1, -0.8))])
        rings = np.array(rings)[:, ::-1]
        n = len(rings)
        low, tall = p.strip(WET)
        down = [(np.linalg.norm(at - way[0]) / 200, low + (0.1 + 0.8 * j / 4) * min(tall, 2 * wide) / 200) for at in way for j in range(5)]
        faces = [((i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j)) for i in range(n - 1) for j in range(4)]
        a, b, c = rings[0, 0], rings[0, 1], rings[1, 1]
        if np.cross(b - a, c - b) @ (UP + AHEAD * sign * 0.2) < 0:
            faces = [f[::-1] for f in faces]
        p.add(rings.reshape(-1, 3), [tuple(i * 5 + j for i, j in f) for f in faces], [[down[i * 5 + j] for i, j in f] for f in faces], np.tile((0.5, 0.2, 0.05, 0.2, 0.5), n), shade=np.tile((0.35, 0.45, 0.40, 0.45, 0.35), n))
    for middle, size, seed, drops in pools:
        edge, out = pool(p, middle, size, seed, fresh=level < FULL)
        splashes(p, edge, out, drops, seed)


#: What has run over when it is half full: only through the gutter, into a puddle as wide as two hands.
FIRST = dict(streams=STREAMS[:1], pools=(((84, GUTTER - 1), (19, 21), 63, 9),), level=HALF_FULL)


def half_cuff(p, middle, axis, side, start, stop, radius, wide, thick=1.4):
    """Half of an iron cuff: a flat band bent round, its edges struck round. From `start` to `stop` degrees, counted from `side` upward."""
    axis = unit(axis)
    up = np.cross(axis, side)
    a = np.radians(np.linspace(start, stop, max(5, int(np.ceil(p.sides(radius + thick) * (stop - start) / 360)) + 1)))
    out = np.cos(a)[:, None] * side + np.sin(a)[:, None] * up
    b = 0.28
    band = ((b - wide / 2, 0), (wide / 2 - b, 0), (wide / 2, b), (wide / 2, thick - b), (wide / 2 - b, thick), (b - wide / 2, thick), (-wide / 2, thick - b), (-wide / 2, b))
    p.loft([[middle + axis * x + one * (radius + h) for x, h in band] for one in out], "iron", "iron", own_sides=True, wear=(0.2, 0.5, 0.3, 0.6, 0.3, 0.6, 0.3, 0.5))
    return out


def cuff(p, at, along, side, radius, opened):
    """An iron cuff on the table for a wrist or an ankle: the lower half stands in the stone, the upper one turns about its hinge. One was left shut, the others stand open."""
    along, wide = unit(along), radius * 0.80
    middle = np.asarray(at, float) + UP * radius * 0.86
    side = unit(np.asarray(side, float) - along * (side @ along))
    if np.cross(along, side) @ UP < 0:
        along = -along
    half_cuff(p, middle, along, side, 180, 360, radius, wide)
    first = p.piece()
    half_cuff(p, middle, along, side, 0, 180, radius, wide)
    # THE LUG through which the bolt went, at the end that lies free.
    p.iron([middle - side * (radius + 0.4) + UP * 0.8, middle - side * (radius + 5.0) + UP * 0.8], wide * 0.62, 1.1, UP)
    hinge = middle + side * (radius + 1.0)
    p.lay(first, along, -opened, about=hinge)
    p.iron([middle - side * (radius + 0.4) - UP * 0.6, middle - side * (radius + 5.0) - UP * 0.6], wide * 0.62, 1.1, UP)
    p.turned(hinge - along * wide * 0.58, along, [(0, 1.5), (wide * 1.16, 1.5)], "iron", 0, 0.01)


#: The four cuffs: where each stands on the table, which way the arm or the leg lay, how large it is, how far it stands open, and where its chain ends at the table's side.
CUFFS = (((45, 80), (0.75, 0.6), 8.0, 64, (76, 100, 62)), ((-45, 77), (-0.75, 0.6), 8.0, 0, (-74, 96, 54)), ((29, -79), (0.15, 1), 9.4, 88, (75, -90, 46)), ((-28, -74), (-0.12, 1), 9.4, 41, (-73, -70, 66)))
#: The old runs below the gutter: how far beside it, half as wide as each is, and down to which height it reaches.
OLD_RUNS = ((0.5, 3.6, 71), (7.0, 1.4, 79), (-6.0, 1.9, 73), (-11.5, 0.9, 82), (12.5, 1.0, 76))


def old_runs(p, rock):
    """What ran down the table's side below the gutter and dried there black, each run as thin as a coat of paint."""
    low, tall = p.strip(WET)
    for beside, wide, down in OLD_RUNS:
        way = []
        for z in np.linspace(94 if abs(beside) < 2 else 91, down, 9):
            on = on_stone(rock, (100, GUTTER + beside + p.rng.uniform(-0.4, 0.4), z), -AHEAD)
            if on is not None:
                way.append(on)
        way = np.array(way)
        s = np.linspace(0, 1, len(way))
        # A DROP hangs at its lower end.
        broad = wide * (0.85 + 0.30 * np.exp(-(((s - 0.94) / 0.08) ** 2)) - 0.35 * np.exp(-(((s - 0.72) / 0.2) ** 2))) * np.where(s == 1, 0.35, 1)
        rings = way[:, None] + LEFT * np.array((-1, 0, 1))[None, :, None] * broad[:, None, None] + AHEAD * np.array((0.25, 0.75, 0.25))[None, :, None]
        n = len(way)
        faces = [(i * 3 + j, (i + 1) * 3 + j, (i + 1) * 3 + j + 1, i * 3 + j + 1) for i in range(n - 1) for j in range(2)]
        spots = rings.reshape(-1, 3)
        places = np.column_stack((spots[:, 2] / 200 + 0.3, low + tall / 400 + (spots[:, 1] - GUTTER) / 400))
        p.add(spots, faces, [places[list(f)] for f in faces], shade=np.zeros(len(spots)))


def blood_table():
    p, rock = Dark(501), blood_stone()
    p.stone(rock, 5450, smooth=worn_smooth, old=old_blood)
    old_runs(p, rock)
    # IRON FOR WRISTS AND ANKLES at the corners, worn bright inside, and a band that keeps the cracked end together.
    strap = [on_stone(rock, (sign * 100, -98, z), -AHEAD * sign) for sign, zs in ((-1, (74, 84, 92)), (1, (92, 84, 74))) for z in zs]
    over = [on_stone(rock, (x, -98, 130), -UP) for x in (-44, -20, 6, 30, 46)]
    way = np.array([*strap[:3], *over, *strap[3:]])
    middle = np.array((0, -98, 84.0))
    before = len(p.colours)
    p.iron(way + 1.4 * np.array([unit((at - middle) * (1, 0, 1.6)) for at in way]), 9, 2.2, UP, 0.4, 16, 0.3)
    for colour in p.colours[before:]:
        colour[:, 1] *= 0.3
    for (x, y), along, radius, opened, foot in CUFFS:
        side = np.array((np.sign(x), 0.0, 0.0))
        at = on_stone(rock, (x, y, 130), -UP)
        cuff(p, at, (*along, 0.0), side, radius, opened)
        p.chain([at + side * (radius + 3) + (0, 0, 2.5), np.array(foot, float)], 13.0, 1.7)
        p.ring(np.array(foot) - (0, 0, 9), (0.3, 1, 0.1), 7, 2.0, 4, 12)
    return p, rock


def blood_state(level, runs=None):
    def made():
        p, rock = blood_table()
        fill = Dark(502)
        surface_of_blood(fill, rock=rock if level == FULL else None, wet=1.0 if level == FULL else 0.0)
        parts = {"table": (p, NOWHERE, NOWHERE)}
        if level > DRY:
            parts["blood_full" if level == FULL else "blood"] = (fill, (*BASIN[:2], level), NOWHERE)
        if runs is not None:
            over = Dark(503)
            overflow(over, rock, **runs)
            parts["overflow" if runs else "overflow_full"] = (over, NOWHERE, NOWHERE)
        return parts

    return made


BLOOD = {"dry": (blood_state(DRY), 1.0), "half": (blood_state(HALF_FULL, FIRST), 1.0), "full": (blood_state(FULL, {}), 1.0)}
