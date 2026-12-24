"""The Rift's altar, the altar of Pact of Temptation and the Blood Altar: Demonic things of black stone, iron and what burns or bleeds.

Lengths are centimetres, z is up, a thing's zero lies on the floor in its middle and its front looks toward +x. The stone is thinned by Blender,
so the states can only be made there (`object_models.py`). They follow the page of looks the owner approved on 2026-12-23:
the Rift's altar is LOW AND SQUARE with fire in its middle, the pact's a LEANING STONE that holds out three iron hands, the Blood Altar a LONG TABLE.
"""

from __future__ import annotations

import numpy as np
from demon_parts import AHEAD, LEFT, UP, Block, Crack, Dark, Drum, Rock
from field import Ball, Cone, Tube
from war_parts import turn, unit

NOWHERE = (0.0, 0.0, 0.0)
#: How many triangles a state may have, all its parts together.
MOST = 6000


# the Rift's altar ------------------------------------------------------------------------------------------------------------

#: The middle of the bowl's rim, how wide the bowl is, and the three claws that hold it: at which turn each stands and how high it reaches.
RIM, WIDE = np.array((2.0, -1.0, 93.0)), 43.0
CLAWS = ((-62, 134), (58, 125), (176, 138))
#: Of each side's horned face only a part is left: which half was struck off, and how far beyond the nose the break runs.
FACES = ((0, 1, 13), (90, -1, 16), (180, -1, 10), (270, 1, 17))


def horned_face(rock, degrees, gone, beyond, seed, big=1.32):
    """A devil's face as high as an arm is long, carved out of one side: brow, sunken eyes, snout, bared teeth, and a horn that curls out of the wall."""
    rng = np.random.default_rng(seed)
    out = turn(AHEAD, UP, degrees)
    side = np.cross(UP, out)
    start, _ = rock.field.hit(out * 130 + UP * 48, -out)
    rock.carved.append((start, 62.0))
    at = lambda s, up, deep: start + big * (side * s + UP * up + out * (deep - 0.07 * up))  # noqa: E731
    cone = lambda a, b, ra, rb: Cone(at(*a), at(*b), ra * big, rb * big)  # noqa: E731
    tube = lambda way, radii: Tube([at(*p) for p in way], [r * big for r in radii])  # noqa: E731
    # FIRST THE HOLLOW it was carved in, so that the face stands in a shadow of its own.
    for up, wide in ((-12, 27), (9, 36)):
        rock.field.cut(cone((-wide, up, 8), (wide, up, 8), 11, 11), 2)
    rock.field.add(cone((0, 7, -7), (0, -17, -5), 21, 14), 1.0)
    for k in (-1, 1):
        # THE BROW runs down to the nose: that is what makes it look angry from above.
        rock.field.add(tube([(1.5 * k, 8, 9), (11 * k, 14, 13), (22 * k, 22, 5)], [4.2, 5.0, 3.8]), 0.8)
        rock.field.add(tube([(18 * k, 2, 7), (13 * k, -6, 11), (9 * k, -13, 9)], [3.6, 4.0, 2.6]), 1.0)
        rock.field.cut(Ball(at(10 * k, 3.5, 13), (6.2 * big,) * 3), 0.4)
        if k != gone:
            rock.eyes.append(at(10 * k, 3.5, 9))
            rock.field.add(tube([(17 * k, 23, 0), (30 * k, 31, 8), (41 * k, 25, 14), (43 * k, 9, 13), (35 * k, 1, 9)], [6.2, 5.8, 4.8, 3.4, 1.2]), 1.0)
        else:
            rock.field.add(tube([(17 * k, 23, 0), (25 * k, 29, 5)], [6.2, 5.2]), 1.0)
    rock.field.add(tube([(0, 9, 11), (0, -1, 15), (0, -6, 16)], [3.0, 3.6, 5.0]), 0.8)
    rock.field.add(tube([(-14, -23, 6), (0, -28, 11), (14, -23, 6)], [3.6, 5.0, 3.6]), 1.0)
    rock.field.cut(tube([(-14, -13, 10), (0, -17, 13), (14, -13, 10)], [3.4, 5.0, 3.4]), 0.4)
    for s, long in ((-9.5, 10), (-3.6, 6), (3.6, 6), (9.5, 10)):
        rock.field.add(cone((s, -22, 11.5 - 0.25 * abs(s)), (s * 1.04, -22 + long, 12.5 - 0.25 * abs(s)), 2.4, 0.6), 0.3)
    # A PART WAS STRUCK OFF: one slanting blow, beside the nose.
    blow = Block(at(gone * (beyond + 24), rng.uniform(-6, 6), 13), (30 * big, 48 * big, 80 * big), UP, degrees, (0.9, 0.9), 3, seed + 7, 0.1)
    blow.normals = turn(blow.normals, out, gone * rng.uniform(8, 20))
    rock.field.cut(blow, 0.6)


def eyes(p, rock):
    """What burns in the eyes that are left: the only light on its walls while it is whole."""
    for at in rock.eyes:
        p.coal(at, 5.2, 1.0)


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
    """A square block on a broken slab, a horned face carved in each side, the bowl's bed cut into its top."""
    rock = Rock((-142, -142, -6), (142, 142, 112), step, seed)
    rock.add(Block((-4, 3, 4), (218, 212, 24), UP, 3, (0.95, 0.94), 10, 21, 0.13), Block((64, -70, 4), (92, 86, 21), UP, 27, (0.9, 0.9), 6, 22), Block((-78, 66, 3), (76, 90, 19), UP, -18, (0.9, 0.9), 6, 23))
    rock.add(Block((0, 0, 48), (152, 148, 84), UP, -4, (0.88, 0.90), 6, 24, 0.07))
    # A HEAVY RIM above the faces, broken away at two corners.
    rock.add(Block((-2, 1, 84), (150, 146, 15), UP, -4, (0.95, 0.96), 8, 25, 0.12))
    for k, (degrees, gone, beyond) in enumerate(FACES):
        horned_face(rock, degrees - 4, gone, beyond, 60 + k)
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
        p.stone(rock, 130 if k in lost else 260, rough=0.6, ash=1.0, shone=GLOW, pale=0.30)


#: The light of the bowl's coals on the stone round it and on the inner sides of the claws: from where, how far, how strong.
GLOW = (((*RIM[:2], RIM[2] + 9), 78.0, 1.0),)


def light_of(rock):
    return (*GLOW, *(((at + unit(at * (1, 1, 0)) * 6), 21.0, 0.9) for at in rock.eyes))


#: The two sheets that split it: each runs through the middle, and together they part it in four.
def altar_cracks(wide=1.0):
    # THEY END AT THE RIM: the claws stand beside them and stay whole.
    return Crack((3, -4, 50), (1, 0.42, 0.10), 17.0 * wide, 172, 23, 51, 12, top=101), Crack((-3, 5, 48), (-0.38, 1, -0.08), 15.0 * wide, 172, 23, 52, 12, top=101)


def bowl(p, at, wide, burn=1.0):
    """An iron bowl with a broad rim that hands have worn bright, and coals in it."""
    at = np.asarray(at, float)
    k = wide / 35
    p.turned(at - (0, 0, 9), UP, [(0, 27 * k), (6, 32 * k), (11, 34.5 * k), (13, 35.6 * k), (13.4, 30.8 * k), (6, 27 * k)], "iron", 16, 0.03, ends=False)
    p.turned(at + (0, 0, 3.6), UP, [(0, 35.8 * k), (1.6, 34.4 * k), (1.7, 32.4 * k), (0.4, 30.8 * k)], "worn", 16, 0.03, ends=False)
    p.embers(at + (0, 0, -4), 29.5 * k, 9, 13, 9, burn)


#: The four chains: where each leaves the altar, and where its stake stands in the floor. No two are equally long or tight.
TIES = (((66, 62, 66), (150, 118), 5), ((-64, 64, 58), (-96, 168), 9), ((-68, -60, 68), (-158, -110), 4), ((62, -66, 52), (92, -170), 12))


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
        p.ring(root + out * 3, np.cross(out, UP), 7, 1.9, 4, 8)
        if k in loose:
            # THIS CHAIN HAS BROKEN: one end lies on the floor beside the altar.
            p.chain([root + out * 9 - (0, 0, 5), root + out * 14 - (0, 0, root[2] - 6), root * (0.7, 0.7, 0) + foot * (0.36, 0.36, 0) + (0, 0, 2.5)], 18, 2.2)
        else:
            p.chain([root + out * 9 - (0, 0, 4), foot], 18, 2.2, sag=sag)
        stake(p, foot[:2] + out[:2] * 3, out + (0, 0, 1.8))


def rift_whole():
    p, rock = Dark(301), altar_stone()
    altar_iron(p, rock)
    p.stone(rock, 2700, ash=0.3, shone=light_of(rock), pale=-0.06)
    claws(p)
    eyes(p, rock)
    bowl(p, RIM, WIDE)
    return {"whole": (p, NOWHERE, NOWHERE)}


def rift_cracked():
    """Two wide clefts burn through it from the rim down to the floor, a claw is off and lies before it, a chain has broken."""
    p, rock = Dark(301), altar_stone()
    altar_iron(p, rock, (0,))
    first = p.piece()
    p.sunk = False
    fallen = Rock((-40, -40, 60), (110, 40, 170), 1.9, 5)
    claw(fallen, 0, CLAWS[0][1], 70)
    p.stone(fallen.piece((Crack((60, 0, 104), (0, 0.1, 1), 1, 90, 1, 53, 5), 1)), 210, pale=0.30)
    p.lay(first, LEFT, 96, about=(60, 0, 110))
    p.lay(first, UP, -74, about=(60, 0, 110))
    p.lay(first, to=(6, -132, 0))
    p.on_floor(first, 2)
    p.sunk = True
    p.stone(rock.crack(*altar_cracks()), 2540, ash=0.3, shone=light_of(rock), pale=-0.06)
    claws(p, (0,))
    eyes(p, rock)
    bowl(p, RIM, WIDE)
    return {"cracked": (p, NOWHERE, NOWHERE)}


def rift_broken():
    """Split in four, cold. The floor slab stays where it was; each quarter of the block lies on its flattest side beside the others.

    The bowl has rolled off to the front and lies on its rim, its dead coals before it."""
    p, rock, (one, two) = Dark(321), altar_stone(), altar_cracks()
    ground = Crack((0, 0, 21), (0.03, 0.02, 1), 1, 200, 1, 55, 2)
    p.stone(rock.piece((ground, -1)).crack(one, two), 520)
    # EACH QUARTER: on which side of both sheets, where it lies, how far it is turned and how deep it sits between the slabs.
    for a, b, to, spun, deep in ((1, 1, (84, 80), 24, 6), (-1, 1, (-72, 90), -31, 9), (-1, -1, (-88, -62), 12, 4), (1, -1, (66, -90), -20, 11)):
        part, first = rock.piece((one, a), (two, b), (ground, 1), gap=1.5), p.piece()
        spots = part.points[part.field.d < 0]
        middle = spots.mean(0)
        p.sunk = False
        p.stone(part, 560, ash=0.3, pale=-0.04)
        # ITS FLATTEST WAY is turned up, so that it lies as low as it can.
        flat = np.linalg.eigh(np.cov((spots - middle)[::7].T))[1][:, 0]
        flat = flat * np.sign(flat[2])
        p.lay(first, np.cross(flat, UP) + (1e-6, 0, 0), np.degrees(np.arccos(np.clip(flat[2], -1, 1))) + 6, about=middle)
        p.lay(first, UP, spun, about=middle)
        p.lay(first, to=(to[0] - middle[0], to[1] - middle[1], 0))
        p.on_floor(first, deep)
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
    return {"broken": (p, NOWHERE, NOWHERE)}


RIFT = {"whole": (rift_whole, 1.0), "cracked": (rift_cracked, 1.0), "broken": (rift_broken, 0.0)}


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


def hand(palm, looks, arm, size, closed, seed, left):
    """A hand of black iron in plates, its palm up: a rock of its own in place. `closed`: a fist, its fingers drawn over the palm."""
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
        long = (0.98, 1.16, 1.08, 0.86)[k] * (0.84 if closed else 1.0) * rng.uniform(0.94, 1.06)
        spread, bend = s * (0.020 if closed else 0.058), np.array((68, 158, 238) if closed else (16, 52, 88)) + rng.uniform(-11, 11, 3)
        here = at(10, s, -1.6)
        for part, (length, thick) in enumerate(((12.0, 3.1), (9.6, 2.9), (9.4, 2.4)) if closed else ((12.0, 2.5), (9.6, 2.15), (9.4, 1.9))):
            b = np.radians(bend[part])
            way = unit(np.cos(b) * (ahead + spread * side) + np.sin(b) * looks)
            there = here + way * length * long * size
            rock.field.add(Ball(here, (thick * 1.32 * size,) * 3), 0.6)
            rock.field.add(Cone(here, there, thick * size, thick * (0.80 if part < 2 else 0.20) * size), 0.6)
            here = there
    here = at(-3, -8.5, -1.6)
    for length, thick, way in ((11, 2.9, (0.35, -0.95, 0.30)) if not closed else (9, 2.9, (0.55, -0.35, 0.8)), (9.5, 2.4, (0.55, -0.60, 0.70)) if not closed else (9.5, 2.4, (0.55, 0.75, 0.40)), (8.5, 2.0, (0.55, 0.0, 0.95)) if not closed else (7, 2.0, (0.15, 1.0, 0.05))):
        way = unit(way[0] * ahead + way[1] * side + way[2] * looks)
        there = here + way * length * size
        rock.field.add(Ball(here, (thick * 1.25 * size,) * 3), 0.6)
        rock.field.add(Cone(here, there, thick * size, thick * (0.7 if thick > 2 else 0.2) * size), 0.6)
        here = there
    return rock


def hands(closed):
    p = Dark(402 + closed)
    for k, (root, palm, looks, size) in enumerate(HANDS):
        p.sunk = False
        rock = hand(palm, looks, root, size, closed, 420 + k, k != 0)
        root, palm, up, ahead = np.asarray(root, float), np.asarray(palm, float), unit(looks), ahead_of(palm, looks, root)
        # THE FLAME'S LIGHT on the inside of the fingers; on a fist only the knuckles still glow, as iron does that was just let go.
        light = ((palm + ahead * 5 * size + up * 7 * size, 24 * size, 0.62),) if not closed else ((palm + ahead * 19 * size + up * 1.5 * size, 11 * size, 0.55),)
        p.stone(rock, 830, rough=0.22, chips=3.0, ash=0.35, surface="iron", shone=light)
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
        p.ring(root + unit(elbow - root) * 7, elbow - root, 12.5, 2.6, 4, 8, "iron")
        if not closed:
            # A HANDFUL OF EMBERS, one large piece in the middle of smaller ones.
            for a, off, size_, hot in ((0, 0, 5.4, 1.0), (0.4, 6.2, 3.5, 0.8), (2.0, 5.6, 4.0, 1.0), (3.4, 6.4, 3.2, 0.6), (4.9, 5.6, 3.7, 0.9)):
                p.coal(palm + ahead * 5.0 * size + up * (4.6 if a == 0 else 2.6) * size + off * size * 0.9 * (np.cos(a) * ahead + np.sin(a) * side), size_ * size, hot)
    return p


def pact_base():
    p, rock = Dark(401), pact_stone()
    p.girdle(rock, (-14, 2, 64), (-0.22, 0.05, 1), 8, 2.0, 11)
    # AN OLD CHAIN over its shoulder that holds nothing any more.
    p.stone(rock, 1980, ash=0.5)
    p.chain([(-2, -56, 66), (10, -66, 34), (30, -74, 3), (62, -78, 2.5)], 14, 1.9)
    return p


def pact_offering():
    return {"stone": (pact_base(), NOWHERE, NOWHERE), "hands_open": (hands(False), NOWHERE, NOWHERE)}


def pact_taken():
    return {"stone": (pact_base(), NOWHERE, NOWHERE), "hands_closed": (hands(True), NOWHERE, NOWHERE)}


PACT = {"offering": (pact_offering, 1.0), "taken": (pact_taken, 1.0)}


# the Blood Altar -------------------------------------------------------------------------------------------------------------

#: The basin: its middle at the table's top, how wide it is, and how deep. The blood's surface is a part of its own that rises from DRY to FULL.
BASIN, ROUND, DEEP = np.array((0.0, 0.0, 96.0)), 47.0, 21.0
WET = "blood"
DRY, HALF_FULL, FULL = BASIN[2] - DEEP - 4, BASIN[2] - 11.0, BASIN[2] - 2.0


def blood_stone(seed=11, step=1.9):
    """A long table: a thick slab on two uneven feet, a round basin in it, and two channels that lead there from its ends."""
    rock = Rock((-76, -146, -6), (76, 146, 122), step, seed)
    rock.add(Block((2, 0, 2), (112, 236, 16), UP, 2, (0.93, 0.95), 10, 91, 0.12))
    rock.add(Block((0, -72, 42), (74, 56, 78), UP, 6, (1.08, 0.86), 6, 92, 0.12), Block((2, 74, 42), (70, 62, 72), UP, -9, (1.1, 0.84), 6, 93, 0.12), Block((-4, 0, 44), (52, 104, 70), UP, 2, (1.0, 1.0), 5, 94, 0.1))
    rock.add(Block((0, 4, 84), (116, 258, 27), UP, -1, (1.05, 1.02), 12, 95, 0.09))
    # A RAISED REST at one end and a broken one at the other: on this table somebody lay.
    rock.add(Block((-4, 113, 101), (84, 25, 24), UP, 3, (0.86, 0.7), 5, 96, 0.13), Block((26, -116, 98), (40, 22, 16), UP, -6, (0.7, 0.6), 4, 97, 0.14))
    rock.field.cut(Drum(BASIN - (0, 0, DEEP), 60, ROUND - 4, ROUND + 6), 2.5)
    for way in (((0, 40, 97), (-3, 74, 99.5), (3, 99, 102)), ((0, -40, 97), (5, -78, 99.5), (-6, -112, 102)), ((2, 88, 100.5), (24, 101, 101.5)), ((4, -84, 100), (-24, -104, 101.5))):
        for a, b in zip(way[:-1], way[1:], strict=True):
            rock.field.cut(Cone(a, b, 5.4, 4.6), 1.5)
    return rock


def surface_of_blood(p, radius=ROUND + 3):
    """The blood itself, a hand's breadth thick at the edge so that no gap shows: flat, a little raised at the stone as thick liquid is."""
    a = np.arange(18) / 18 * 2 * np.pi
    corners = [np.array((0, 0, 0.0))]
    for share, up in ((0.55, 0.0), (0.94, 0.1), (1.0, 0.9)):
        corners += list(np.stack((np.cos(a) * radius * share, np.sin(a) * radius * share, 0 * a + up), 1))
    corners = np.array(corners)
    faces = [(0, 1 + k, 1 + (k + 1) % 18) for k in range(18)]
    for i in range(2):
        faces += [(1 + i * 18 + k, 19 + i * 18 + k, 19 + i * 18 + (k + 1) % 18, 1 + i * 18 + (k + 1) % 18) for k in range(18)]
    low, tall = p.strip(WET)
    # THE STRIP IS TOO LOW for the whole round: it is laid on five times smaller across than along would show, so it is folded back.
    v = low + (tall - np.abs((corners[:, 1] + 200) % (2 * tall) - tall)) / 200
    p.add(corners, faces, [np.stack(((corners[list(f), 0] + 70) / 200, v[list(f)]), 1) for f in faces], shade=np.full(len(corners), 0.6))


def on_stone(rock, start, towards):
    """The first place where the stone is met on the way from `start`, or None."""
    way = np.asarray(start, float) + unit(towards) * np.linspace(0, 130, 260)[:, None]
    inside = rock.field.at(way) < 0
    return way[np.argmax(inside)] if inside.any() else None


def pool(p, middle, size, seed, around=38):
    """A wet pool on the floor: a round of uneven lobes, a finger high at its rim, calm in its middle."""
    rng = np.random.default_rng(seed)
    a = np.arange(around) / around * 2 * np.pi
    lobes = 1 + sum(k * np.sin(n * a + rng.uniform(0, 6)) for n, k in ((2, 0.13), (3, 0.10), (5, 0.055), (8, 0.03)))
    rings = [np.column_stack((np.cos(a) * size[0] * lobes * share, np.sin(a) * size[1] * lobes * share, np.full(around, up))) for share, up in ((1.0, 0.3), (0.965, 1.5), (0.7, 1.8))]
    corners = np.vstack((*rings, [(0, 0, 1.8)])) + (*middle, 0)
    faces = [(i * around + k, i * around + (k + 1) % around, (i + 1) * around + (k + 1) % around, (i + 1) * around + k) for i in range(2) for k in range(around)]
    faces += [(2 * around + k, 2 * around + (k + 1) % around, 3 * around) for k in range(around)]
    low, tall = p.strip(WET)
    v = low + (tall - np.abs((corners[:, 1] + 400) % (2 * tall) - tall)) / 200
    p.add(corners, faces, [np.stack(((corners[list(f), 0] + 200) / 200, v[list(f)]), 1) for f in faces], shade=np.full(len(corners), 0.45))


#: Where it runs over: at which place along the table, to which side, how wide each stream is.
STREAMS = ((-22, 1, 8.5), (17, 1, 6.5), (-3, -1, 7.5))


def overflow(p, rock):
    """When it is full it runs over the rim in three thick streams, down both long sides, and stands on the floor in a pool of two metres."""
    for y, sign, wide in STREAMS:
        way = [np.array((sign * 38.0, y, FULL + 0.6))]
        for x in np.linspace(46, 76, 7) * sign:
            on = on_stone(rock, (x, y + p.rng.uniform(-1.5, 1.5), 125), -UP)
            if on is not None and on[2] > 70:
                way.append(on)
        for z in np.linspace(way[-1][2] - 9, 2, 8):
            y += p.rng.uniform(-3.2, 3.2)
            on = on_stone(rock, (sign * 100, y, z), -AHEAD * sign)
            if on is not None:
                way.append(on)
        out = way[-1] + (sign * 14, 0, 0)
        way.append(np.array((out[0], out[1], 1.0)))
        # A STREAM IS FLAT: broad where it comes over the edge, narrower as it falls, broad again where it stands.
        way = np.array(way)
        far = np.linspace(0, 1, len(way))
        broad = wide * np.interp(far, (0, 0.3, 0.75, 1), (1.35, 1.1, 0.75, 1.5)) * p.rng.uniform(0.85, 1.15, len(way))
        rings = []
        for k in range(len(way)):
            along = unit(way[min(k + 1, len(way) - 1)] - way[max(k - 1, 0)])
            off = unit(np.cross(along, LEFT) * sign)
            rings.append([way[k] + LEFT * s * broad[k] * sign + off * up for s, up in ((-1, -1.6), (-0.62, 1.7), (0, 2.6), (0.62, 1.7), (1, -1.6))])
        rings = np.array(rings)[:, ::-1]
        n = len(rings)
        low, tall = p.strip(WET)
        down = [(np.linalg.norm(at - way[0]) / 200, low + (0.1 + 0.8 * j / 4) * min(tall, 2 * wide) / 200) for at in way for j in range(5)]
        faces = [((i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j)) for i in range(n - 1) for j in range(4)]
        a, b, c = rings[0, 0], rings[0, 1], rings[1, 1]
        if np.cross(b - a, c - b) @ (UP + AHEAD * sign * 0.2) < 0:
            faces = [f[::-1] for f in faces]
        p.add(rings.reshape(-1, 3), [tuple(i * 5 + j for i, j in f) for f in faces], [[down[i * 5 + j] for i, j in f] for f in faces], shade=np.full(5 * n, 0.55))
    pool(p, (88, -4), (78, 98), 61)
    pool(p, (-84, -6), (52, 58), 62, 24)


def blood_table():
    p, rock = Dark(501), blood_stone()
    p.stone(rock, 3700)
    # IRON FOR WRISTS AND ANKLES at the corners, worn bright inside, and a band that keeps the cracked end together.
    strap = [on_stone(rock, (sign * 100, -98, z), -AHEAD * sign) for sign, zs in ((-1, (74, 84, 92)), (1, (92, 84, 74))) for z in zs]
    over = [on_stone(rock, (x, -98, 130), -UP) for x in (-44, -20, 6, 30, 46)]
    way = np.array([*strap[:3], *over, *strap[3:]])
    middle = np.array((0, -98, 84.0))
    before = len(p.colours)
    p.iron(way + 1.4 * np.array([unit((at - middle) * (1, 0, 1.6)) for at in way]), 9, 2.2, UP, 0.4, 16, 0.3)
    for colour in p.colours[before:]:
        colour[:, 1] *= 0.3
    for at, foot in (((47, 100, 98), (74, 112, 60)), ((-49, 97, 98), (-72, 92, 52)), ((48, -84, 98), (75, -92, 44)), ((-50, -78, 98), (-73, -70, 66))):
        side = np.sign(at[0])
        p.ring(np.array(at) + (side * 7, 0, 0.5), UP, 6.5, 1.8, 4, 8)
        p.chain([np.array(at) + (side * 13, 0, -2), np.array(foot, float)], 12, 1.6)
        p.ring(np.array(foot) - (0, 0, 9), (0.3, 1, 0.1), 8, 2.1, 5, 8)
    return p, rock


def blood_state(level, runs=False):
    def made():
        p, rock = blood_table()
        fill = Dark(502)
        surface_of_blood(fill)
        parts = {"table": (p, NOWHERE, NOWHERE)}
        if level > DRY:
            parts["blood"] = (fill, (*BASIN[:2], level), NOWHERE)
        if runs:
            over = Dark(503)
            overflow(over, rock)
            parts["overflow"] = (over, NOWHERE, NOWHERE)
        return parts

    return made


BLOOD = {"dry": (blood_state(DRY), 1.0), "half": (blood_state(HALF_FULL), 1.0), "full": (blood_state(FULL, True), 1.0)}
