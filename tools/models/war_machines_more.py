"""The other fifteen of War's machines. The first five and all that concerns Blender are in `war_machines.py`; how each looks is in
`docs/Skill_Looks.md`, "The bodies of War's machines". Lengths are centimeters, z is up, a machine looks along +x.
"""

from __future__ import annotations

import numpy as np
from war_parts import Pile, turn, unit

UP, AHEAD, LEFT, ZERO = (0, 0, 1), (1, 0, 0), (0, 1, 0), (0, 0, 0)


def around(degrees, far=1.0, up=0.0):
    a = np.radians(degrees)
    return np.array((np.cos(a) * far, np.sin(a) * far, up))


def bolt_model(pile, back, tip, thick=2.4, head=9.0, vanes=2, surface="steel"):
    """A bolt from its back end to its point, lying along +x or standing."""
    back, tip = np.asarray(back, float), np.asarray(tip, float)
    ahead = unit(tip - back)
    neck = tip - ahead * head
    pile.beam([back, neck + ahead], thick, thick, (0.1, 0.2, 1), cut=thick * 0.3, every=30, rough=0.1)
    side = unit(np.cross((0.1, 0.2, 1), ahead))
    pile.blade([neck, neck + ahead * head * 0.35, tip], (thick * 1.3, thick * 2.1, 0.3), thick * 0.9, side, 4, both=True, surface=surface)
    for k in range(vanes):
        out = turn(side, ahead, 180 * k + 25)
        pile.beam([back + ahead * 1.5 + out * thick * 1.2, back + ahead * head * 1.3 + out * thick * 1.05], (thick * 1.8, thick * 1.1), 0.5, np.cross(ahead, out),
                  cut=0.12, every=30, rough=0.08)


def bolt_turret(seed=111):
    """Knee-high: three iron-shod legs, a small steel crossbow on a wooden swivel, a box of bolts at its side."""
    post, head, bolt = Pile(seed), Pile(seed + 1), Pile(seed + 2)
    post.turned((0, 0, 20), UP, [(0, 3.4), (1, 5.4), (6, 5.6), (7, 4.6), (12, 4.2), (13, 6.4), (15, 6.4)], around=10)
    post.beam([(0, 0, 3), (0, 0, 23)], (3.2, 5), (3.2, 5), AHEAD, cut=0.9, every=12)
    parts = {"post": (post, (0, 0, 20))}
    for k in range(3):
        leg = Pile(seed + 10 + k)
        a = 120 * k + 60
        hip, knee, foot = around(a, 4.6, 25), around(a, 17, 21), around(a + 3, 27, -1.5)
        leg.beam([hip, knee, foot], (5.0, 4.8, 3.6), (5.4, 5.0, 3.8), cut=0.9, every=10, chips=0.4)
        leg.iron([knee + (foot - knee) * 0.62, foot + (foot - knee) * 0.12], (5.2, 1.6), (5.4, 1.8), surface="iron", every=9)
        leg.band(hip + (knee - hip) * 0.55, knee - hip, 5.2, 5.6, 3.4, 0.5, nailed=(2,))
        parts[f"leg{k + 1}"] = (leg, tuple(hip))
    head.beam([(-21, 0, 41), (25, 0, 41.5)], (6.5, 5.4), (7.2, 5.4), cut=0.9, every=12, chips=0.35)
    head.turned((0, 0, 34.5), UP, [(0, 5.6), (2.6, 5.4), (3.4, 4)], "oak", 10)
    head.iron([(19, 0, 41.4), (24.5, 0, 41.4)], 7.4, 7.6, every=8)
    # A SHORT STEEL BOW, bent back by its string.
    head.iron([(12, -25, 44.6), (20.5, -13, 44.8), (23, 0, 45), (20.5, 13, 44.8), (12, 25, 44.6)], (1.0, 1.3, 1.6, 1.3, 1.0), (2.0, 3.4, 4.4, 3.4, 2.0), every=7,
              surface="steel")
    head.rope([(12.4, -24.4, 45), (-9, 0, 46)], 0.5, 4, count=2)
    head.rope([(-9, 0, 46), (12.4, 24.4, 45)], 0.5, 4, count=2)
    head.iron([(-11.5, 0, 45.5), (-7.5, 0, 46.4)], 4, 3, every=6)
    head.iron([(-12, 0, 38), (-20, 0, 31)], 1.6, 1.4, LEFT, every=7)
    # THE BOX OF BOLTS hangs at its left side.
    for x, y, w, h in ((-3, 6.6, 15, 1.0), (-3, 12.2, 15, 1.0)):
        head.beam([(x - w / 2, y, 41), (x + w / 2, y, 41)], h, 12, cut=0.25, every=20, rough=0.2)
    for x in (-10, 4):
        head.beam([(x, 6, 41), (x, 12.8, 41)], 1.0, 12, cut=0.25, every=20, rough=0.2)
    head.band((-3, 9.4, 41), AHEAD, 7.4, 12, 2.4, 0.4, nailed=())
    for k in range(6):
        at = np.array((-8 + 2.2 * k, 9 + head.rng.uniform(-1.4, 1.4), 38))
        head.beam([at, at + (head.rng.uniform(-1, 1), 0, 13 + head.rng.uniform(-2, 2))], 1.2, 1.2, AHEAD, cut=0.3, every=30, rough=0.1)
    bolt_model(bolt, (-8, 0, 46), (33, 0, 46.4), 1.9, 8)
    return parts | {"head": (head, (0, 0, 35)), "bolt": (bolt, (-8, 0, 46))}


def iron_plates(seed=131):
    """The riveted plates of Iron Fortress's ballista, to be put on `Ballista_head`: at the front and on both sides."""
    p = Pile(seed)
    for s in (-1, 1):
        p.sheet((57.5, s * 28.5, 75), (0, 1, 0), (-0.10, 0, 1), 33, 50, 1.4, (3, 3))
        p.sheet((60, s * 28, 66), (0, 1, 0), (-0.06, 0, 1), 20, 17, 1.0, (2, 2), "rust")
        one = unit((-s * 1.0, s * 0.16 * s, 0))
        p.sheet((29, s * 47.5, 74), one, UP, 46, 44, 1.4, (3, 3))
        p.iron([(56, s * 45.5, 60), (50, s * 48.5, 60)], 3, 1.2, UP, every=9)
    p.sheet((58, 0, 98), (0, 1, 0), (-0.3, 0, 1), 92, 9, 1.4, (6, 1))
    return p


def worn_pale(pile, first, last=None):
    """The faces from number `first` on, up to `last`, are rubbed bright and as light as the picture gives them: the tip of the Spear's pale bolt is so."""
    for colour in pile.colours[first:last]:
        colour[:, 1] = 1.0
        colour[:, 2] = pile.rng.uniform(0.9, 1.0)


def spike_post(seed=151):
    """A hip-high iron post with long slots. One spike stabs out of it at an enemy and slides back.

    ALL OF ONE DARK IRON it was read as a black bollard from the game's camera (the coordinating session, 2026-12-30). Three of its bands, the ring on its head and
    its tip are worn steel now, rubbed bright, and so is the blade; the corner irons, the rusted band and the post between them stay dark."""
    post, spike = Pile(seed), Pile(seed + 1)
    post.beam([(0, 0, -4), (0, 0, 88)], 9, 9, AHEAD, cut=0.8, every=30)
    for sx in (-1, 1):
        for sy in (-1, 1):
            post.iron([(sx * 8.4, sy * 8.4, -5), (sx * 7.6, sy * 7.6, 90)], 4.6, 4.6, AHEAD, 0.7, 19, 0.25)
    worn = []
    for z in (6, 34, 64, 88):
        first = len(post.faces)
        post.band((0, 0, z), UP, 20.5 - z * 0.02, 20.5 - z * 0.02, 5.5, 0.9, AHEAD, surface="rust" if z == 34 else "steel")
        worn += [(first, len(post.faces))] * (z != 34)
    first = len(post.faces)
    post.turned((0, 0, 90), UP, [(0, 11.6), (2.4, 12), (4, 9.5), (13, 1.2)], surface="steel", around=8)
    worn.append((first, len(post.faces)))
    post.heap(ZERO, 25, 7, 14, 10, 9)
    spike.iron([(-9, 0, 50), (56, 0, 50)], 3.4, 3.4, every=22, surface="iron")
    first = len(spike.faces)
    spike.blade([(55, 0, 50), (61, 0, 50), (84, 0, 50)], (4.0, 6.2, 0.3), 3.2, LEFT, 5, both=True)
    # LAST, so that no shape draws another number than it did.
    for some in worn:
        worn_pale(post, *some)
    worn_pale(spike, first)
    return {"post": (post, ZERO), "spike": (spike, (0, 0, 50))}


def stake_plate(seed=171):
    """A flat, dented iron plate in broken earth, the points of the stakes just showing. The stakes stand by themselves: they rise round the enemy."""
    plate = Pile(seed)
    for k in range(4):
        y = -31.5 + 21 * k
        plate.iron([(-41 + plate.rng.uniform(-3, 3), y, 1.6), (0, y, 1.6 + plate.rng.uniform(-0.9, 0.5)), (41 + plate.rng.uniform(-3, 3), y, 1.6)], 20.4, 1.6, UP, 0.5, 11, 0.35,
                   surface="rust" if k == 2 else "iron")
    for x in (-27, 27):
        plate.iron([(x, -44, 2.8), (x + 1.5, 44, 2.8)], 6, 1.4, UP, 0.4, 14, 0.25)
        for y in (-36, -13, 13, 36):
            plate.rivet((x + 0.7, y, 3.4), UP, 1.7, 3)
    for k in range(9):
        x, y = (k % 3 - 1) * 17 + plate.rng.uniform(-3, 3), (k // 3 - 1) * 24 + plate.rng.uniform(-3, 3)
        lean = plate.rng.uniform(-1.2, 1.2, 2)
        plate.turned((x, y, 1), UP, [(0, 3.8), (1.8, 3.6)], around=7)
        plate.blade([(x, y, 1), (x + lean[0], y + lean[1], plate.rng.uniform(6, 9.5))], (3.8, 0.4), 2.6, AHEAD, 2, both=True, surface="iron")
    for k in range(20):
        plate.clod(around(k * 18 + plate.rng.uniform(-6, 6), 47 + plate.rng.uniform(-4, 9), 0.3), plate.rng.uniform(1.6, 6.0))
    parts = {"plate": (plate, ZERO)}
    for k in range(3):
        stake = Pile(seed + 5 + k)
        bow = stake.rng.uniform(-4, 4)
        stake.beam([(0, 0, -20), (14, bow, 32), (31, 0, 84)], (8.6, 8.0, 5.6), (8.6, 8.0, 5.6), LEFT, cut=2.0, every=17, rough=0.6, chips=0.5)
        stake.band((28, 0.4, 76), (17, 0, 52), 6.2, 6.2, 5, 0.6, LEFT, nailed=(0, 2))
        stake.blade([(30.5, 0, 82), (33, 0, 90), (41, 0, 114)], (5.6, 6.4, 0.4), 4.4, LEFT, 4, both=True, surface="iron")
        stake.heap(ZERO, 15, 5, 12, 5, 4)
        parts[f"stake{k + 1}"] = (stake, ZERO)
    return parts


def gut_wire(seed=191):
    """Two crooked iron pegs and a thin steel wire between them, 3 m long and hip-high."""
    parts = {}
    for k, y in enumerate((-150.0, 150.0)):
        peg = Pile(seed + k)
        s = np.sign(y)
        peg.iron([(0, y, -8), (1.5, y + s * 2.5, 30), (-1.5, y + s * 0.5, 58), (2, y + s * 5, 88)], (4.2, 3.8, 3.4, 2.6), (4.2, 3.8, 3.4, 2.6), AHEAD, 0.7, 12, 0.3)
        a = np.linspace(0, 2 * np.pi, 9)[:-1]
        peg.rope(np.column_stack((2.6 * np.cos(a), y - s * 1.4 + 0 * a, 82 + 2.6 * np.sin(a))), 0.7, 5, surface="iron", closed=True)
        peg.coil((0.4, y + s * 1.6, 70), UP, 5, 2.3, 5, 0.35, 4, 7)
        peg.heap((0, y, 0), 13, 4, 12, 8, 2)
        parts[f"peg{k + 1}"] = (peg, (0, y, 0))
    wire = Pile(seed + 2)
    wire.rope([(0, -148, 81), (2, -60, 78), (1, 40, 77.4), (0, 148, 81)], 0.42, 4, count=16, surface="steel", sway=True)
    return parts | {"wire": (wire, (0, 0, 80))}


def mine(seed=211):
    """An iron pot sunk in the earth, only its flat lid showing. It jumps up before it bursts, so the pot is whole."""
    earth, pot, lid = Pile(seed), Pile(seed + 1), Pile(seed + 2)
    for k in range(30):
        earth.clod(around(k * 12 + earth.rng.uniform(-7, 7), 21 + earth.rng.uniform(-2, 8), 0.2), earth.rng.uniform(1.4, 4.6))
    pot.turned((0, 0, -29), UP, [(0, 11), (3, 14.5), (9, 17), (16, 17.4), (23, 15.6), (27, 13.6), (28.6, 13.2), (29, 14.6), (30, 14.6)], "iron", 20, 0.035)
    for h in (8.5, 21):
        pot.hoop((0, 0, -29 + h), UP, 17.6 if h < 10 else 17.0, 1.4, 3.2, 20)
    for k in range(6):
        out = around(60 * k + pot.rng.uniform(-5, 5))
        pot.rivet(out * 18.3 + (0, 0, -20.5), out)
    lid.turned((0, 0, 0.8), UP, [(0, 16.4), (1.6, 16.8), (2.4, 16), (2.8, 9), (3.3, 8.6), (3.5, 3)], around=20, dents=0.025)
    for k in range(5):
        lid.rivet(around(72 * k + 9, 12.8, 3.3), UP, 1.3)
    a = np.linspace(0, np.pi, 6)
    lid.rope(np.column_stack((4.6 * np.cos(a), 0 * a, 4.0 + 1.6 * np.sin(a))), 0.8, 5, count=6, surface="iron")
    return {"earth": (earth, ZERO), "pot": (pot, (0, 0, -14)), "lid": (lid, (0, 0, 1))}


def winch(seed=231):
    """Squat and wooden, with a crank, the leather lash wound on it, and iron barbs around its foot."""
    frame, drum = Pile(seed), Pile(seed + 1)
    for s in (-1, 1):
        frame.beam([(-33, s * 19, 4.5), (35, s * 19, 4.5)], 9, 9, cut=1.4, every=13, chips=0.4)
        for x in (-19, 19):
            frame.beam([(x, s * 19, 6), (x * 0.18, s * 18.4, 48)], (7, 6), (7.4, 6.4), LEFT, cut=1.1, every=13, chips=0.4)
        frame.band((0, s * 18.6, 45), UP, 13, 7, 7, 0.9, AHEAD, nailed=(0, 1))
        frame.turned((0, s * 14.8, 36), (0, s, 0), [(0, 5.2), (8.4, 5.2), (9.2, 3.6)], around=9)
        for x in (-27, 28):
            frame.band((x, s * 19, 4.5), AHEAD, 9, 9, 4.6, 0.7, nailed=(2,))
    for x in (-24, 25):
        frame.beam([(x, -25, 11), (x, 25, 11.4)], 8, 5, cut=1.0, every=13, chips=0.4)
    # THE BARBS: hooked iron points round its foot, all bent outward and up.
    for k in range(12):
        a = 30 * k + frame.rng.uniform(-7, 7)
        far = 37 + 7 * abs(np.cos(np.radians(a)))
        foot = around(a, far - 7, 0.5)
        frame.blade([foot, around(a, far + 4, 3), around(a, far + 11, 11 + frame.rng.uniform(-2, 3)), around(a, far + 9.5, 20 + frame.rng.uniform(-2, 3))],
                    (4.4, 4.0, 3.0, 0.3), 2.0, around(a, 1, 0.3), 6, surface="iron")
    frame.hoop((0, 0, 1.0), UP, 36, 5, 2.2, 20)
    frame.heap((0, 0, -1), 38, 2.0, clods=8)
    drum.turned((0, -15, 36), LEFT, [(0, 12.5), (2.2, 12.8), (3, 7), (27, 7), (27.8, 12.8), (30, 12.5)], "oak", 12, 0.03)
    drum.coil((0, -11, 36), LEFT, 22, 8.4, 8, 1.5, 5, 9)
    # THE LASH is leather, laid over the rope that holds the drum.
    way = [(9.5, -6, 37), (3, -2, 46), (-8, 2, 41), (-6, 5, 28), (7, 8, 28), (11, 9, 38), (13.5, 10, 46), (24, 11, 45), (34, 9, 32)]
    drum.rope(way, 1.5, 6, count=22, surface="leather", sway=True)
    drum.turned((0, 15, 36), LEFT, [(0, 2.4), (12, 2.4)], around=8)
    drum.turned((0, -15, 36), (0, -1, 0), [(0, 2.4), (12, 2.4)], around=8)
    for s in (-1, 1):
        drum.iron([(0, s * 26.5, 36), (13 * s, s * 27.5, 36 + 13)], 3.6, 1.8, LEFT, 0.35, 9)
        drum.turned((13 * s, s * 27.5, 49), (0, s, 0), [(-1, 1.6), (1, 2.3), (12, 2.0), (13, 1.3)], "oak", 8)
    return {"frame": (frame, ZERO), "drum": (drum, (0, 0, 36))}


def trip_mine(seed=251):
    """A low iron box on four bent pegs that ram into the floor."""
    box, pegs = Pile(seed), Pile(seed + 1)
    box.iron([(-18, 0, 14), (18, 0, 14)], 26, 13, every=12, cut=0.9, rough=0.35)
    for x in (-12, 12):
        box.band((x, 0, 14), AHEAD, 26, 13, 4.4, 0.8, rivets=2, nailed=(0, 1, 2))
    box.sheet((0, 0, 21.4), AHEAD, LEFT, 15, 17, 1.0, (2, 2), "rust")
    a = np.linspace(0, np.pi, 7)
    box.rope(np.column_stack((0 * a, 5.6 * np.cos(a), 21.8 + 5.4 * np.sin(a))), 0.9, 5, count=7, surface="iron")
    box.turned((18, 0, 14), AHEAD, [(0, 4), (3, 3.6), (3.6, 2)], around=9)
    box.coil((21, 0, 14), AHEAD, 3, 2.4, 4, 0.6, 4, 8)
    for x, y in ((16, 12), (-16, 12), (-16, -12), (16, -12)):
        out = np.array((np.sign(x) * 0.75, np.sign(y) * 0.66, 0))
        at = np.array((x, y, 0.0))
        pegs.iron([at + (0, 0, 15), at + out * 9 + (0, 0, 19), at + out * 16 + (0, 0, 10), at + out * 19 + (0, 0, -7)], (4.2, 4.2, 3.6, 1.0), (3.4, 3.4, 3.0, 1.0), out + (0, 0, 0.4), 0.6, 8)
        for _ in range(3):
            pegs.clod(at + out * (19 + pegs.rng.uniform(-3, 3)) + (pegs.rng.uniform(-3, 3), pegs.rng.uniform(-3, 3), 0.3), pegs.rng.uniform(1.2, 2.8))
        box.rivet(at + (0, 0, 20.6), UP, 1.5)
    # LOW, with the box just over the floor: higher up, it looked like an animal on four legs.
    for pile in (box, pegs):
        pile.corners = [corners - (0, 0, 5.5) for corners in pile.corners]
    return {"box": (box, (0, 0, 8.5)), "pegs": (pegs, (0, 0, 6.5))}


def tail_mine(seed=271):
    """The thick tail of the bolt, open on three short legs, the iron shaft standing up in the middle. Light: eighteen and more stand at once."""
    tail = Pile(seed)
    tail.turned((0, 0, 9), UP, [(0, 4), (1.5, 6.6), (9, 7.2), (15, 6.0), (16, 4.0)], "oak", 9, 0.04)
    for z in (13, 22):
        tail.hoop((0, 0, z), UP, 7.2 if z < 20 else 6.8, 1.2, 2.6, 10)
    tail.iron([(0, 0, 24), (0.8, 0.4, 66)], (3.4, 2.6), (3.4, 2.6), AHEAD, 0.6, 21, 0.2)
    tail.blade([(0.8, 0.4, 65), (0.8, 0.4, 70), (0.8, 0.4, 80)], (3.6, 5.2, 0.3), 2.2, AHEAD, 4, both=True)
    parts = {"tail": (tail, (0, 0, 9))}
    for k in range(3):
        leg = Pile(seed + 1 + k)
        a = 120 * k + 20
        hinge, knee, foot = around(a, 6.2, 22), around(a, 17, 17), around(a, 23, -1)
        # A LEG IS A PIECE OF THE TAIL'S OWN SHELL: wide, thin, of wood with an iron tip.
        leg.beam([hinge, knee, foot], (6.4, 6.6, 3.0), (2.2, 2.2, 1.8), cut=0.6, every=9, chips=0.45)
        leg.iron([knee + (foot - knee) * 0.55, foot + (foot - knee) * 0.1], (5.4, 1.2), (3.0, 1.4), every=12)
        parts[f"leg{k + 1}"] = (leg, tuple(hinge))
    return parts


def bolt_trap(seed=291):
    """A flat wooden turntable with one cocked steel bow, earth over its rim, the bolt pointing outward."""
    base, table, bow, bolt = Pile(seed), Pile(seed + 1), Pile(seed + 2), Pile(seed + 3)
    base.hoop((0, 0, 2.2), UP, 43, 4.4, 4.6, 24, "rust", 0.35)
    base.turned((0, 0, 0), UP, [(0, 9), (4, 9)], around=10)
    for k in range(34):
        base.clod(around(k * 10.6 + base.rng.uniform(-5, 5), 45 + base.rng.uniform(-4, 9), 1.2), base.rng.uniform(1.6, 5.4))
    for k in range(7):
        y = -33 + 11 * k
        half = np.sqrt(max(40.0**2 - y**2, 0))
        table.beam([(-half + table.rng.uniform(-1.5, 1), y, 5.6), (half + table.rng.uniform(-1, 1.5), y, 5.6)], 10.6, 3.4, cut=0.6, every=15, chips=0.45)
    for x in (-19, 19):
        table.iron([(x, -34, 7.8), (x, 34, 7.8)], 5, 1.2, UP, 0.3, 14)
        for y in (-29, -10, 10, 29):
            table.rivet((x, y, 8.4), UP, 1.4)
    table.beam([(-30, 0, 11), (33, 0, 11.4)], 8.4, 7.4, cut=1.1, every=13, chips=0.35)
    table.iron([(-17, 0, 14.8), (-11, 0, 15.8)], 5.4, 3.6, every=6)
    table.iron([(26, 0, 11.4), (32, 0, 11.4)], 9.6, 8.6, every=9)
    bow.iron([(8, -39, 15), (22, -21, 15.4), (28, 0, 15.6), (22, 21, 15.4), (8, 39, 15)], (1.2, 1.7, 2.2, 1.7, 1.2), (3.0, 5.0, 6.6, 5.0, 3.0), every=8, surface="steel")
    bow.rope([(8.6, -38.4, 15.4), (-12, 0, 17)], 0.75, 5, count=2)
    bow.rope([(-12, 0, 17), (8.6, 38.4, 15.4)], 0.75, 5, count=2)
    bolt_model(bolt, (-11, 0, 17), (47, 0, 17.4), 2.6, 11)
    return {"base": (base, ZERO), "table": (table, (0, 0, 4)), "bow": (bow, (28, 0, 15)), "bolt": (bolt, (-11, 0, 17))}


def standing_sword(seed=311):
    """A plain greatsword, slanting in its rut, iron splinters 2 meters around it. The sword is shown when the player's own has no model."""
    sword, rut, splinters = Pile(seed), Pile(seed + 1), Pile(seed + 2)
    ahead, edge = unit((0.42, 0, -1)), LEFT
    foot = np.array((6.0, 0, -14))

    def up(far):
        return foot - ahead * far

    sword.blade([up(118), up(60), up(8), up(-4)], (9.4, 8.8, 7.6, 1.0), 1.8, edge, 12, both=True, nicks=0.05)
    sword.iron([up(119) + (0, -16, 1), up(120.5), up(119) + (0, 16, 1)], 3.4, 3.0, ahead, 0.7, 8)
    sword.rope([up(121), up(158)], 1.9, 7, count=6, surface="leather")
    sword.turned(up(157), -ahead, [(0, 2.0), (1.4, 3.8), (4.4, 3.8), (6, 2.0)], around=9)
    for k in range(30):
        x = -120 + 4.3 * k
        for s in (-1, 1):
            rut.clod((x + rut.rng.uniform(-3, 3), s * (8 + rut.rng.uniform(-2, 5)), 0.6), rut.rng.uniform(2.0, 5.2))
    rut.heap((8, 0, 0), 22, 8, 14, 8, 3)
    for k in range(46):
        a, far = 360 * k / 46 * 7 + splinters.rng.uniform(-9, 9), 200 * np.sqrt(splinters.rng.uniform(0.03, 0.97))
        at, lean = around(a, far, -3), unit(around(a + splinters.rng.uniform(-60, 60), 0.75, 1))
        long, wide = splinters.rng.uniform(14, 34), splinters.rng.uniform(2.6, 5.6)
        splinters.blade([at, at + lean * long * 0.5 + around(a, splinters.rng.uniform(-2, 2)), at + lean * long], (wide, wide * 0.8, 0.3), 1.2, around(a + 90), 4,
                        nicks=0.16, surface="iron" if k % 3 else "steel")
    return {"sword": (sword, tuple(foot)), "rut": (rut, ZERO), "splinters": (splinters, ZERO)}


def shield_wall(seed=331):
    """An iron shield in the middle, rough oak boards with iron bands on both sides, chest-high and 4 meters wide, ropes and struts behind."""
    shield = Pile(seed)
    for k in range(5):
        y = -24 + 12 * k
        low = 4 + 0.028 * y * y
        shield.iron([(9 - 0.011 * y * y, y, low), (11 - 0.011 * y * y, y, 70), (9 - 0.011 * y * y, y, 128 - 0.006 * y * y)], (9.0 if abs(y) > 20 else 12.4, 12.6, 12.4), 1.5,
                    (1, y * 0.022, 0), 0.4, 14, 0.25)
    rim = [(2.4, -31, 126), (1.6, -32, 80), (2.6, -29.5, 32), (6.5, -16, 9), (9, 0, 1), (6.5, 16, 9), (2.6, 29.5, 32), (1.6, 32, 80), (2.4, 31, 126)]
    shield.iron(rim, 3.4, 3.4, AHEAD, 0.7, 14, 0.25)
    shield.iron([(2.4, -31, 126), (9, -12, 130), (9, 12, 130), (2.4, 31, 126)], 3.4, 3.4, AHEAD, 0.7, 14, 0.25)
    shield.turned((11, 0, 76), AHEAD, [(0, 12), (1.6, 12), (2.4, 9), (7, 6), (9, 2)], around=12)
    for z in (40, 110):
        shield.iron([(2.6, -29, z), (12.4, 0, z), (2.6, 29, z)], 5, 1.4, AHEAD, 0.4, 12)
        for y in (-22, -8, 8, 22):
            shield.rivet((13.4 - 0.0115 * y * y, y, z), AHEAD, 1.6)
    shield.heap((6, 0, 0), 22, 6, 14, 8, 3)
    parts = {"shield": (shield, (8, 0, 0))}
    for s, name in ((1, "left"), (-1, "right")):
        wall = Pile(seed + 2 + s)
        y = 38.0
        while y < 196:
            wide = min(wall.rng.uniform(15, 24), 200 - y)
            if wide < 8:
                break
            top = wall.rng.uniform(117, 134)
            lean = wall.rng.uniform(-1.5, 1.5)
            wall.beam([(0, s * (y + wide / 2), 1), (wall.rng.uniform(-0.8, 0.8), s * (y + wide / 2) + lean * 0.5, 60), (0, s * (y + wide / 2) + lean, top)], wide - 0.8, 4.6,
                      AHEAD, cut=1.0, every=23, rough=0.5, chips=0.5)
            y += wide
        for z in (27, 98):
            wall.iron([(3.2, s * 36, z), (3.2, s * 118, z + 1), (3.2, s * 198, z)], 7, 1.2, AHEAD, 0.4, 20)
            for k in range(7):
                wall.rivet((3.9, s * (47 + 23.5 * k), z + 0.4), AHEAD, 1.8, 3)
            wall.beam([(-4.8, s * 40, z), (-4.8, s * 197, z)], 8, 4.4, AHEAD, cut=1.0, every=26, chips=0.4)
        for k in (78, 158):
            wall.beam([(-7, s * k, 104), (-62, s * (k + 5), -3)], 6.6, 6.6, LEFT, cut=1.2, every=22, chips=0.45)
            wall.coil((-10.5, s * k, 96), (-55, 0, -107), 8, 0, 4, 1.0, 5, 8, wide=(8.4, 8.4), up=LEFT)
            wall.rope([(-9, s * k, 30), (-28, s * (k + 2), 38), (-41, s * (k + 3), 41)], 1.1, 5, count=5)
            wall.clod((-62, s * (k + 5), 0.5), 5.5)
        # THE HINGE beside the shield, round which it folds out.
        wall.turned((-2, s * 36, 18), UP, [(0, 2.8), (92, 2.8)], around=7)
        parts[name] = (wall, (-2, s * 36, 0))
    return parts


#: SHIELD WALL AS A HALF CIRCLE (WAR-SHD-S-3) is 8 meters long and bends round the caster, who stands at 0, 0 and looks along +x.
ROUND_CM = 800.0 / np.pi
PANELS = 3
#: From the shield's edge to the open end, for each side.
FIRST = float(np.degrees(np.arcsin(36.0 / ROUND_CM)))
STEP = (90.0 - FIRST) / PANELS
PANEL_CM = float(2.0 * ROUND_CM * np.sin(np.radians(STEP / 2.0)))


def hinges(side):
    """Where each panel's hinge stands and which way the panel lies, in degrees from +y (or -y) round the z axis, when it is open."""
    corner = [np.radians(side * (FIRST + STEP * k)) for k in range(PANELS + 1)]
    at = [np.array((np.cos(a), np.sin(a))) * ROUND_CM for a in corner]
    lies = []
    for k in range(PANELS):
        way = at[k + 1] - at[k]
        lies.append(float(np.degrees(np.arctan2(way[1], way[0])) - side * 90.0))
    return at[:PANELS], lies


def panel(seed, side):
    """One panel, its hinge at 0, 0, lying along +y (or -y): boards of uneven height with two iron bands, no struts, since the bend holds it up."""
    wall = Pile(seed)
    y = 2.0
    while y < PANEL_CM - 2:
        wide = min(wall.rng.uniform(19, 28), PANEL_CM - y)
        if PANEL_CM - y - wide < 8:
            wide = PANEL_CM - y
        top, lean = wall.rng.uniform(117, 134), wall.rng.uniform(-1.5, 1.5)
        middle = side * (y + wide / 2)
        wall.beam([(0, middle, 1), (wall.rng.uniform(-0.8, 0.8), middle + lean * 0.5, 60), (0, middle + lean, top)], wide - 0.8, 5.0, AHEAD, cut=1.0, every=60,
                  rough=0.5, chips=0.5)
        y += wide
    for z in (27, 98):
        wall.iron([(3.2, side * 1, z), (3.2, side * PANEL_CM / 2, z + 1), (3.2, side * (PANEL_CM - 1), z)], 7, 1.2, AHEAD, 0.4, 60)
        for k in range(3):
            wall.rivet((3.9, side * (10 + (PANEL_CM - 20) / 2 * k), z + 0.4), AHEAD, 1.8, 3)
        wall.beam([(-4.8, side * 5, z), (-4.8, side * (PANEL_CM - 4), z)], 8, 4.4, AHEAD, cut=1.0, every=60, chips=0.4)
    wall.turned((-2, 0, 18), UP, [(0, 2.8), (92, 2.8)], around=7)
    return wall


def put(pile, at, degrees=0.0):
    """The whole pile turned round the z axis and set down there."""
    a = np.radians(degrees)
    turned = np.array(((np.cos(a), np.sin(a), 0), (-np.sin(a), np.cos(a), 0), (0, 0, 1)))
    pile.corners = [corners @ turned + np.asarray(at, float) for corners in pile.corners]
    return pile


def shield_wall_round(seed=331):
    """The same iron shield in the middle and three panels of boards on each side, hinge after hinge."""
    parts = {"shield": (put(shield_wall(seed)["shield"][0], (ROUND_CM, 0, 0)), (ROUND_CM + 8, 0, 0))}
    for side, name in ((1, "left"), (-1, "right")):
        for k, (at, lies) in enumerate(zip(*hinges(side), strict=True)):
            hinge = (*at, 0)
            parts[f"{name}{k + 1}"] = (put(panel(seed + 6 + k + (10 if side < 0 else 0), side), hinge, lies), hinge)
    return parts


def dropped_axe(seed=351):
    """The axe where it fell. The loose leather strap on its shaft moves, so that the player finds it again."""
    axe, strap = Pile(seed), Pile(seed + 1)
    axe.beam([(-34, 0, 3), (0, 1.8, 3.6), (38, 0, 4.4)], (3.0, 3.4, 3.6), (4.2, 4.4, 4.8), cut=0.9, every=13, rough=0.2)
    axe.iron([(30, -4.5, 4.4), (30, 5, 4.4)], 9, 5.4, UP, 0.8, 6)
    # THE EDGE IS ROUND and longer than the iron behind it.
    way = [(12, 23, 4.2), (17, 25.5, 4.3), (24, 28, 4.4), (30, 28.8, 4.4), (36, 28.2, 4.4), (43, 26, 4.3), (49, 23.5, 4.2)]
    axe.blade([(x, y - w / 2, z) for (x, y, z), w in zip(way, (1, 9, 15, 17, 15, 9, 1), strict=True)], (1, 9, 15, 17, 15, 9, 1), 2.4, LEFT, 7, nicks=0.03)
    axe.iron([(30, 4, 4.4), (30, 15, 4.4)], (8, 15), (5, 2.6), UP, 0.5, 6)
    axe.iron([(30, -4, 4.4), (30, -10, 4.4)], (6, 3.6), (5, 3), UP, 0.6, 6)
    axe.turned((-36, 0, 3), AHEAD, [(-1, 2.2), (0.5, 3.0), (4, 2.7)], around=8)
    axe.rope([(-31, 0.1, 3), (-8, 1.4, 3.4)], 2.7, 7, count=4, surface="leather")
    strap.coil((-9, 1.3, 3.4), AHEAD, 5, 3.4, 3, 0.8, 4, 8)
    for k in range(2):
        way = [(-6, 2, 6.5), (-9 - 8 * k, 11, 7), (-15 - 9 * k, 22, 3), (-24 - 4 * k, 31 - 7 * k, 1.5), (-36 + 3 * k, 38 - 12 * k, 1.2)]
        strap.beam(way, (2.8, 2.6, 2.2), 0.5, surface="leather", ends="leather", cut=0.12, every=6, rough=0.08)
    return {"axe": (axe, (30, 0, 4)), "strap": (strap, (-6, 2, 5))}


def whip_post(seed=371):
    """The whip's handle, rammed upright into the floor, the bladed lash turning round its top. The lash is 7 m long and turns as one."""
    post, lash = Pile(seed), Pile(seed + 1)
    post.iron([(0, 0, -10), (0, 0, 9)], (1.4, 5), (1.4, 5), AHEAD, 0.6, 9)
    post.turned((0, 0, 8), UP, [(0, 3.6), (1.5, 4.6), (4, 4.4), (5, 3.2)], around=10)
    post.rope([(0, 0, 12), (0.6, 0.3, 32), (0, 0, 54)], 2.7, 8, count=6, surface="leather")
    for z in (22, 41):
        post.coil((0.4, 0.2, z), UP, 3.5, 3.2, 4, 0.5, 4, 8)
    post.turned((0, 0, 53), UP, [(0, 3.0), (1, 4.4), (4, 4.4), (5, 3.0), (6, 2.0)], around=10)
    post.heap(ZERO, 17, 6, 12, 9, 3)
    a = np.linspace(0, 1, 15)
    way = np.column_stack((700 * a * np.cos(0.75 * a), -700 * a * np.sin(0.75 * a), 58 - 26 * a**1.5))
    lash.rope(way, 1.7, 5, count=46, surface="leather", sway=True)
    fine = np.column_stack([np.interp(np.linspace(0.12, 1, 14), a, way[:, k]) for k in range(3)])
    ahead = unit(np.gradient(fine, axis=0))
    for k in range(14):
        # A NARROW BLADE LIES ALONG THE LASH, point outward: blades that stood off to the sides looked like leaves on a branch.
        root, side = fine[k], unit(np.cross(UP, ahead[k]))
        lash.blade([root - ahead[k] * 13, root - ahead[k] * 5, root + ahead[k] * 21], (3.6, 7.4, 0.3), 2.0, side, 5, both=True, nicks=0.05, surface="iron" if k % 3 else "steel")
        lash.band(root - ahead[k] * 9, ahead[k], 4.4, 3.6, 5, 0.6, nailed=())
    lash.hoop((0, 0, 58), UP, 5.6, 1.8, 2.4, 10)
    return {"post": (post, ZERO), "lash": (lash, (0, 0, 58))}


def trap_lid(seed=391):
    """An iron-bound wooden lid, flat in the floor. Armed, its two bolts stand open; set off, the lid flies up."""
    frame, lid, bolts = Pile(seed), Pile(seed + 1), Pile(seed + 2)
    for s in (-1, 1):
        frame.beam([(-42, s * 38, 0.6), (42, s * 38, 0.6)], 7, 7, cut=1.1, every=15, chips=0.45)
        frame.beam([(s * 38, -35, 0.4), (s * 38, 35, 0.4)], 7, 7, cut=1.1, every=15, chips=0.45)
        for y in (-38, 38):
            frame.sheet((s * 37, y, 4.6), AHEAD, LEFT, 13, 9, 1.0, (2, 1))
    # WHAT IS UNDER THE LID: dark earth, half a meter down.
    frame.heap((0, 0, -26), 30, 8, 12, 2)
    for k in range(14):
        a = 26 * k + frame.rng.uniform(-6, 6)
        far = 45 / max(abs(np.cos(np.radians(a))), abs(np.sin(np.radians(a)))) + frame.rng.uniform(-1, 7)
        frame.clod(around(a, far, 0.2), frame.rng.uniform(1.4, 4.4))
    for k in range(5):
        y = -27.4 + 13.7 * k
        lid.beam([(-34 + lid.rng.uniform(-0.6, 0.6), y, 2.6 + lid.rng.uniform(-0.4, 0.4)), (34, y, 2.6)], 13.3, 4.2, cut=0.8, every=20, rough=0.45, chips=0.5)
    for x in (-21, 21):
        lid.iron([(x, -34, 5.3), (x + 0.8, 34, 5.3)], 7.4, 1.3, UP, 0.4, 17, 0.25)
        for k in range(5):
            lid.rivet((x + 0.4, -27.4 + 13.7 * k, 6.0), UP, 1.9, 3)
    a = np.linspace(0, 2 * np.pi, 13)[:-1]
    lid.rope(np.column_stack((6.4 * np.cos(a), 6.4 * np.sin(a), 6.2 + 0.5 * np.cos(a))), 1.0, 5, surface="iron", closed=True)
    lid.turned((-6.4, 0, 4.6), UP, [(0, 3), (2.4, 2.8), (3, 1.6)], around=8)
    for y in (-20, 20):
        lid.turned((-37, y - 7, 4.6), LEFT, [(0, 2.6), (14, 2.6)], around=8)
        bolts.iron([(27, y, 7.6), (45, y, 7.6)], 3.4, 3.0, UP, 0.5, 9)
        bolts.iron([(33, y, 9), (33, y + 1, 14)], 2.4, 2.0, AHEAD, 0.4, 6)
        for x in (28.5, 38):
            lid.hoop((x if x < 34 else 31, y, 7.6), AHEAD, 3.0, 1.0, 1.8, 8)
    return {"frame": (frame, ZERO), "lid": (lid, (-37, 0, 4.6)), "bolts": (bolts, (36, 0, 7.6))}


MORE = {"BoltTurret": bolt_turret, "SpikePost": spike_post, "StakePlate": stake_plate, "GutWire": gut_wire, "Mine": mine, "Winch": winch,
        "TripMine": trip_mine, "TailMine": tail_mine, "BoltTrap": bolt_trap, "StandingSword": standing_sword, "ShieldWall": shield_wall, "ShieldWallRound": shield_wall_round,
        "DroppedAxe": dropped_axe, "WhipPost": whip_post, "TrapLid": trap_lid}
MOST_OF_MORE = {"BoltTurret": 5000, "SpikePost": 3000, "StakePlate": 3000, "GutWire": 3000, "Mine": 3000, "Winch": 6000, "TripMine": 3000,
                "TailMine": 1200, "BoltTrap": 3000, "StandingSword": 5000, "ShieldWall": 8000, "ShieldWallRound": 8000, "DroppedAxe": 3000, "WhipPost": 4000, "TrapLid": 3000}
