"""The Rift's altar, the altar of Pact of Temptation and the Blood Altar: Demonic things of black stone, iron and what burns or bleeds.

Lengths are centimetres, z is up, a thing's zero lies on the floor in its middle and its front looks toward +x. The stone is thinned by Blender,
so the states can only be made there (`object_models.py`). They follow the page of looks the owner approved on 2026-12-23:
the Rift's altar is LOW AND SQUARE with fire in its middle, the pact's a LEANING STONE that holds out three iron hands, the Blood Altar a LONG TABLE.
"""

from __future__ import annotations

import numpy as np
from demon_parts import AHEAD, LEFT, UP, Block, Crack, Dark, Drum, Rock
from field import Cone
from war_parts import turn, unit

NOWHERE = (0.0, 0.0, 0.0)
#: How many triangles a state may have, all its parts together.
MOST = 6000


# the Rift's altar ------------------------------------------------------------------------------------------------------------

#: The middle of the bowl's rim, how wide the bowl is, and the four corners that stand up like horns: where, how high, how they lean.
RIM, WIDE = np.array((2.0, -1.0, 93.0)), 43.0
CORNERS = (((62, 58), 132, (9, 11)), ((-60, 60), 118, (-13, 8)), ((-62, -57), 128, (-7, -12)), ((60, -60), 103, (10, -6)))


def altar_stone(seed=3, step=1.9):
    """A square block on a broken slab, its four corners drawn up; the bowl's bed is cut into its top."""
    rock = Rock((-142, -142, -6), (142, 142, 146), step, seed)
    rock.add(Block((-4, 3, 4), (218, 212, 24), UP, 3, (0.95, 0.94), 10, 21, 0.13), Block((64, -70, 4), (92, 86, 21), UP, 27, (0.9, 0.9), 6, 22), Block((-78, 66, 3), (76, 90, 19), UP, -18, (0.9, 0.9), 6, 23))
    rock.add(Block((0, 0, 48), (152, 148, 84), UP, -4, (0.88, 0.90), 7, 24, 0.09))
    for k, ((x, y), high, lean) in enumerate(CORNERS):
        for part, (low, up, wide) in enumerate(((60, 104, 40), (92, high, 25))):
            middle = np.array((x * (1 - 0.06 * part) + lean[0] * part, y * (1 - 0.06 * part) + lean[1] * part, (low + up) / 2))
            block = Block(middle, (wide, wide * 0.92, up - low), UP, 20 * k + 24 * part, (0.62, 0.55) if part else (0.8, 0.82), 5, 30 + 2 * k + part, 0.13)
            block.normals = turn(turn(block.normals, LEFT, lean[0] * 0.9), AHEAD, -lean[1] * 0.9)
            rock.add(block)
    rock.field.cut(Drum(RIM - (0, 0, 16), 90, WIDE - 6, WIDE + 24), 1.0)
    return rock


#: The two sheets that split it: each runs through the middle, and together they part it in four.
def altar_cracks(wide=1.0):
    return Crack((3, -4, 60), (1, 0.42, 0.10), 11.5 * wide, 128, 17, 51, 12), Crack((-3, 5, 58), (-0.38, 1, -0.08), 10.0 * wide, 128, 17, 52, 12)


def bowl(p, at, wide, burn=1.0):
    """An iron bowl with a broad rim that hands have worn bright, and coals in it."""
    at = np.asarray(at, float)
    k = wide / 35
    p.turned(at - (0, 0, 9), UP, [(0, 27 * k), (6, 32 * k), (11, 34.5 * k), (13, 35.6 * k), (13.4, 30.8 * k), (6, 27 * k)], "iron", 16, 0.03, ends=False)
    p.turned(at + (0, 0, 3.6), UP, [(0, 35.8 * k), (1.6, 34.4 * k), (1.7, 32.4 * k), (0.4, 30.8 * k)], "worn", 16, 0.03, ends=False)
    p.embers(at + (0, 0, -4), 29.5 * k, 9, 13, 9, burn)


#: The four chains: where each leaves the altar, and where its stake stands in the floor. No two are equally long or tight.
TIES = (((78, 14, 58), (176, 34), 5), ((12, 78, 50), (44, 170), 9), ((-80, -8, 62), (-168, -38), 4), ((-16, -78, 46), (-6, -186), 12))


def stake(p, at, lean, high=24):
    """A forged iron spike, four-sided, driven aslant into the floor; blows have spread its head and bent it over."""
    first = p.piece()
    p.iron([(0, 0, -5), (0.6, 0.3, high * 0.6), (-0.5, 0.8, high)], (7.4, 7.0, 6.4), (6.8, 6.4, 6.0), AHEAD, 1.3, 14, 0.4)
    p.iron([(-0.7, 0.6, high - 1.5), (-1.6, 1.4, high + 3.5)], (12.5, 9.5), (11, 9), AHEAD, 2.6, 9, 0.7, "worn")
    lean = unit(lean)
    p.lay(first, np.cross(UP, lean), np.degrees(np.arccos(lean[2])))
    p.lay(first, to=(*at, 0))


def altar_iron(p, rock, loose=()):
    p.girdle(rock, (0, 0, 57), (0.03, -0.02, 1), 9, 2.2, 12)
    for k, (root, foot, sag) in enumerate(TIES):
        root, foot = np.array(root, float), np.array((*foot, 14.0))
        out = unit(root * (1, 1, 0))
        p.ring(root + out * 3, np.cross(out, UP), 7, 1.9, 4, 8)
        if k in loose:
            # THIS CHAIN HAS BROKEN: one end lies on the floor beside the altar.
            p.chain([root + out * 9 - (0, 0, 5), root + out * 14 - (0, 0, root[2] - 6), root * (0.7, 0.7, 0) + foot * (0.36, 0.36, 0) + (0, 0, 2.5)], 15, 2.0)
        else:
            p.chain([root + out * 9 - (0, 0, 4), foot], 15, 2.0, sag=sag)
        stake(p, foot[:2] + out[:2] * 3, out + (0, 0, 1.8))


def rift_whole():
    p, rock = Dark(301), altar_stone()
    altar_iron(p, rock)
    p.stone(rock, 2500)
    bowl(p, RIM, WIDE)
    return {"whole": (p, NOWHERE, NOWHERE)}


def rift_cracked():
    """Two deep cracks burn through it from rim to floor, a corner is off, a chain has broken."""
    p, rock = Dark(301), altar_stone()
    altar_iron(p, rock, (0,))
    off = Crack((60, 56, 96), (0.55, 0.3, 1), 1, 90, 1, 53, 6)
    corner = Crack((46, 44, 96), (1, 1, 0.3), 1, 90, 1, 54, 4)
    first = p.piece()
    p.sunk = False
    p.stone(rock.piece((off, 1), (corner, 1)), 170)
    p.lay(first, (1, -1, 0), 104, about=(66, 64, 112))
    p.lay(first, UP, 40, about=(66, 64, 112))
    p.lay(first, to=(62, 34, 0))
    p.on_floor(first, 2)
    p.sunk = True
    # THE CORNER IS TAKEN OUT where both sheets agree.
    rock.field.d = np.maximum(rock.field.d, np.minimum(off.side(rock.points), corner.side(rock.points)) + 0.6).astype(np.float32)
    p.stone(rock.crack(*altar_cracks()), 2650)
    bowl(p, RIM, WIDE)
    p.lay(first, to=NOWHERE)
    return {"cracked": (p, NOWHERE, NOWHERE)}


def rift_broken():
    """Split in four, cold. The floor slab stays where it was; each quarter of the block lies on its flattest side beside the others.

    The bowl has rolled off to the front and lies on its rim, its dead coals before it."""
    p, rock, (one, two) = Dark(321), altar_stone(), altar_cracks()
    ground = Crack((0, 0, 21), (0.03, 0.02, 1), 1, 200, 1, 55, 2)
    p.stone(rock.piece((ground, -1)).crack(one, two), 620)
    # EACH QUARTER: on which side of both sheets, where it lies, how far it is turned and how deep it sits between the slabs.
    for a, b, to, spun, deep in ((1, 1, (84, 80), 24, 6), (-1, 1, (-72, 90), -31, 9), (-1, -1, (-88, -62), 12, 4), (1, -1, (66, -90), -20, 11)):
        part, first = rock.piece((one, a), (two, b), (ground, 1), gap=1.5), p.piece()
        spots = part.points[part.field.d < 0]
        middle = spots.mean(0)
        p.sunk = False
        p.stone(part, 520)
        # ITS FLATTEST WAY is turned up, so that it lies as low as it can.
        flat = np.linalg.eigh(np.cov((spots - middle)[::7].T))[1][:, 0]
        flat = flat * np.sign(flat[2])
        p.lay(first, np.cross(flat, UP) + (1e-6, 0, 0), np.degrees(np.arccos(np.clip(flat[2], -1, 1))) + 6, about=middle)
        p.lay(first, UP, spun, about=middle)
        p.lay(first, to=(to[0] - middle[0], to[1] - middle[1], 0))
        p.on_floor(first, deep)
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
HANDS = (((8, -30, 84), (66, -66, 104), (0.30, -0.12, 1), 1.30), ((8, 8, 116), (78, 2, 134), (0.42, 0.05, 1), 1.42), ((10, 42, 62), (66, 66, 76), (0.26, 0.2, 1), 1.24))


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
    # THE ARM: two cuffs over each other, and a wrist.
    rock.field.add(Cone(at(-27, 0, -7), at(-12, 0, -4), 6.4 * size, 5.4 * size), 0.8)
    # EACH CUFF is a short funnel that opens toward the fingers.
    for a, wide in ((-29, 6.2), (-21, 5.8)):
        rock.field.add(Cone(at(a, 0, -7.4), at(a + 5.5, 0, -6.2), wide * size, (wide + 2.4) * size), 0.4)
    for s in (-6.5, -2.2, 2.2, 6.5):
        rock.field.add(Cone(at(-9, s * 0.8, -3.6), at(8, s * 1.12, -2.4), 4.0 * size, 4.3 * size), 1.2)
    # FOUR FINGERS and a thumb, each of three plates that overlap: thick at the near end, thinner where the next one begins.
    for k, s in enumerate((-9.0, -3.1, 3.0, 8.8)):
        long = (0.92, 1.06, 1.0, 0.80)[k] * rng.uniform(0.95, 1.05)
        spread, bend = s * (0.020 if closed else 0.034), np.array((68, 158, 238) if closed else (14, 46, 84)) + rng.uniform(-9, 9, 3)
        here = at(10, s, -1.6)
        for part, (length, thick) in enumerate(((11.5, 3.5), (9.0, 3.05), (7.6, 2.6))):
            b = np.radians(bend[part])
            way = unit(np.cos(b) * (ahead + spread * side) + np.sin(b) * looks)
            there = here + way * length * long * size
            rock.field.add(Cone(here - way * 1.2 * size, there, thick * size, thick * (0.74 if part < 2 else 0.28) * size), 0.5)
            here = there
    here = at(-3, -9.5, -1.0)
    for length, thick, way in ((10, 3.9, (0.45, -0.8, 0.45)) if not closed else (9, 3.9, (0.55, -0.35, 0.8)), (8.5, 3.2, (0.62, -0.42, 0.75)) if not closed else (9.5, 3.2, (0.55, 0.75, 0.40)), (7, 2.7, (0.60, 0.05, 0.95)) if not closed else (7, 2.7, (0.15, 1.0, 0.05))):
        way = unit(way[0] * ahead + way[1] * side + way[2] * looks)
        there = here + way * length * size
        rock.field.add(Cone(here - way * size, there, thick * size, thick * 0.6 * size), 0.5)
        here = there
    return rock


def hands(closed):
    p = Dark(402 + closed)
    for k, (root, palm, looks, size) in enumerate(HANDS):
        p.sunk = False
        rock = hand(palm, looks, root, size, closed, 420 + k, k != 0)
        p.stone(rock, 640, rough=0.28, chips=4.0, ash=0.35, surface="iron")
        # THE ARM: a square forged bar out of the stone, twisted once, into the cuff.
        wrist = np.asarray(palm, float) - ahead_of(palm, looks, root) * 31 * size - unit(looks) * 7.6 * size
        p.iron([np.asarray(root, float) - unit(wrist - root) * 10, root, wrist], 9.5, 8.5, UP, 1.6, 15, 0.4)
        p.ring(np.asarray(root, float) + unit(wrist - root) * 7, wrist - root, 8.6, 2.4, 4, 8, "iron")
        if not closed:
            up = unit(looks)
            for a, size_ in ((0, 5.6), (2.3, 3.6), (4.4, 3.2)):
                p.coal(np.asarray(palm, float) + ahead_of(palm, looks, root) * 6.5 * size + up * (3.4 + (a == 0) * 2.0) + (a > 0) * 4.6 * np.array((np.cos(a), np.sin(a), 0)), size_ * size, 0.95 if a == 0 else 0.6)
    return p


def pact_base():
    p, rock = Dark(401), pact_stone()
    p.girdle(rock, (-14, 2, 64), (-0.22, 0.05, 1), 8, 2.0, 11)
    # AN OLD CHAIN over its shoulder that holds nothing any more.
    p.stone(rock, 2300)
    p.chain([(-2, -56, 66), (10, -66, 34), (30, -74, 3), (62, -78, 2.5)], 14, 1.9)
    return p


def pact_offering():
    return {"stone": (pact_base(), NOWHERE, NOWHERE), "hands_open": (hands(False), NOWHERE, NOWHERE)}


def pact_taken():
    return {"stone": (pact_base(), NOWHERE, NOWHERE), "hands_closed": (hands(True), NOWHERE, NOWHERE)}


PACT = {"offering": (pact_offering, 1.0), "taken": (pact_taken, 0.0)}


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


def overflow(p, rock):
    """When it is full it runs over: in thick threads across the table's edge and down its side, one of them to the floor."""
    for y, sign, thick, down in ((-18, 1, 4.6, 8), (-7, 1, 3.4, 46), (12, 1, 3.9, 30), (27, -1, 4.2, 16), (-34, 1, 2.8, 60), (-20, -1, 3.2, 50)):
        way, seen = [], np.linspace(118, 60, 120)
        for x in np.linspace(36, 84, 25) * sign:
            inside = rock.field.at(np.column_stack((np.full(120, x), np.full(120, y), seen))) < 0
            if inside.any():
                way.append((x, y, seen[np.argmax(inside)]))
        edge = way[-1]
        way = way[::5] + [edge]
        for z in np.linspace(edge[2] - 6, down, 6):
            x = np.linspace(90, 10, 160) * sign
            on = x[np.argmax(rock.field.at(np.column_stack((x, np.full(160, y), np.full(160, z)))) < 0)]
            way.append((on, y + p.rng.uniform(-1.6, 1.6), z))
        # HALF SUNK into the stone, so that no thread hovers over it.
        p.rope(np.array(way), thick, 5, count=11, surface=WET, soft=0.22)
        if down < 10:
            a = np.arange(9) / 9 * 2 * np.pi
            pool = np.column_stack((way[-1][0] + sign * 8 + np.cos(a) * p.rng.uniform(12, 20, 9), y + np.sin(a) * p.rng.uniform(15, 26, 9), np.full(9, 9.5)))
            corners = np.vstack((pool, pool.mean(0) + (0, 0, 2.6)))
            low, _ = p.strip(WET)
            spots = np.column_stack(((corners[:, 0] + 90) / 200, low + ((corners[:, 1] - corners[:, 1].min()) % 14) / 200))
            p.add(corners, [(k, (k + 1) % 9, 9) for k in range(9)], [spots[[k, (k + 1) % 9, 9]] for k in range(9)], shade=np.full(10, 0.6))


def blood_table():
    p, rock = Dark(501), blood_stone()
    p.stone(rock, 3700)
    # IRON FOR WRISTS AND ANKLES at the corners, worn bright inside, and a band that keeps the cracked end together.
    p.girdle(rock, (0, -98, 84), LEFT, 9, 2.0, 10)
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
