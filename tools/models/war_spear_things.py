"""Three things for War's Spear, in the style of War's machines: a plank shield for a machine, stakes with barbs, a wider bow for the Ballista.

    python war_spear_things.py                                     triangles and sizes, no Blender
    blender --background --factory-startup --python-exit-code 1 --python war_spear_things.py -- <folder> [names]    one FBX for each part

The building methods are those of War's machines (`war_parts.py`, `war_surfaces.py`), which came with another branch: until both are merged
CATACLYSM_WAR_PARTS names a folder with them. Lengths are centimeters, z is up, a thing looks along +x. EVERY PART IS MADE WHERE IT IS WHEN THE THING
STANDS OPEN, and turns about the middle that is given beside it.
"""

from __future__ import annotations

import os
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
if os.environ.get("CATACLYSM_WAR_PARTS"):
    sys.path.append(os.environ["CATACLYSM_WAR_PARTS"])
from war_parts import CUT, CUT_WEAR, Pile, frames, smooth_way, turn, unit  # noqa: E402
from war_surfaces import STRIPS  # noqa: E402

UP, AHEAD, LEFT, ZERO = np.array((0.0, 0, 1)), np.array((1.0, 0, 0)), np.array((0.0, 1, 0)), (0.0, 0.0, 0.0)
#: Where 19 cm of the rusty iron beside the steel are free of rust.
CLEAN = (0.06, 0.32, 0.505, 0.835)


class Things(Pile):
    fine = True  # no edge further than 2 mm from the true circle

    def bar(self, points, wide, high, up=UP, surface="iron", ends=None, cut=0.3, count=None, rough=0.08):
        """A bar with narrow cut edges and plain ends: half the triangles of `iron`, for what is thin or half hidden."""
        way = smooth_way(points, count or len(points))
        _, side, top = frames(way, up)
        at = np.linspace(0, 1, len(way))
        w, h = (np.interp(at, np.linspace(0, 1, np.size(a)), np.atleast_1d(np.asarray(a, float))) / 2 for a in (wide, high))
        bite = np.minimum(cut, 0.7 * np.minimum(w, h))[:, None]
        across = CUT[:, 0] * w[:, None] + CUT[:, 2] * bite + self.rng.uniform(-rough, rough, (len(way), 8))
        upward = CUT[:, 1] * h[:, None] + CUT[:, 3] * bite + self.rng.uniform(-rough, rough, (len(way), 8))
        self.loft(way[:, None] + across[..., None] * side[:, None] + upward[..., None] * top[:, None], surface, ends or surface, own_sides=True, wear=CUT_WEAR)

    # colour: War's own pictures and corner colours, only laid on with more care ---------------------------------------

    def rusty(self, first, along, start, up=0.0):
        """The faces from number `first` on wear the strip with the rust, laid on in its true size along `along`: from `start` (0 to 1, where in the picture), `up` cm over the strip's foot."""
        along, (low, tall) = unit(np.asarray(along, float)), self.strip("rust")
        corners, faces = np.vstack(self.corners), self.faces[first:]
        used = corners[np.unique([k for face in faces for k in face])]
        zero, middle = (used @ along).min(), used.mean(0)
        for number, face in enumerate(faces, first):
            at = corners[list(face)]
            across = np.cross(np.cross(at[1] - at[0], at[2] - at[0]), along)
            if np.linalg.norm(across) < 1e-3:
                continue
            across = unit(across)
            across = across * (1 if across @ (0.31, 0.52, 0.80) > 0 else -1)
            half = np.abs((used - middle) @ across).max()
            v = up + ((at - middle) @ across + half) * min(1.0, (tall - up) / (2 * half))
            self.places[number] = np.column_stack((start + (at @ along - zero) / 200, low + v / 200))
            self.colours[number][:, 2] = 0.12  # rust as brown as this picture can give it

    def keen(self, first_face, first_corner, rim=1.3):
        """A blade's two edges are rubbed bright, its ridge stays dark iron: in the picture the steel lies right over the rusty iron, so each side begins `rim` cm inside the steel."""
        corners, border = np.vstack(self.corners), STRIPS["steel"][0]
        root, tip = corners[first_corner:].reshape(-1, 4, 3).mean(1)[[0, -1]]
        way, start = unit(tip - root), self.rng.choice(CLEAN)
        for number, face in enumerate(self.faces[first_face:], first_face):
            sharp = np.array([(k - first_corner) % 4 in (0, 2) for k in face])
            self.colours[number][:, 1] = np.where(sharp, 1.0, 0.1)
            if sharp.sum() != 2 or face[-1] - face[0] == 3 or face[0] - face[-1] == 3:
                continue
            at = corners[list(face)]
            deep = [0.0 if s else np.linalg.norm(np.cross(at[k] - at[sharp][0], unit(at[sharp][1] - at[sharp][0]))) for k, s in enumerate(sharp)]
            self.places[number] = np.column_stack((start + (at - root) @ way / 200, border + (rim - np.minimum(deep, 14.0)) / 200))

    def darker(self, first, share=0.55):
        for colour in self.colours[first:]:
            colour[:, 2] *= share

    def barb(self, *where, **how):
        face, corner = len(self.faces), self.count
        self.blade(*where, both=True, surface="iron", **how)
        self.keen(face, corner)

    def plank(self, y, wide, low, high, slope, thick=3.4):
        """A split board that stands: wavy edges, a crooked upper end that was never sawn. `slope` cm higher on its +y side."""
        at = np.array((low, low + 0.45 * (high - low), high - 3.5, high))
        size = np.array((wide - 0.6, wide, wide - 0.5, wide - 2.6)) / 2
        bite, off = self.rng.uniform(0.5, 1.5, (4, 8)), self.rng.uniform(-0.45, 0.45, 4)
        deep = np.array((1.0, 1.0, 0.95, 0.55)) * thick / 2
        across = CUT[:, 1] * size[:, None] + CUT[:, 3] * bite + self.rng.uniform(-0.35, 0.35, (4, 8)) + off[:, None]
        ahead = -CUT[:, 0] * deep[:, None] - CUT[:, 2] * np.minimum(bite, 0.8) + self.rng.uniform(-0.2, 0.2, (4, 8))
        up = at[:, None] + np.array((0, 0, 0.8, 1.0))[:, None] * slope * across / wide + self.rng.uniform(-0.8, 0.8, (4, 8)) * np.array((1, 0, 0.5, 1))[:, None]
        rings = np.stack((ahead, y + across, up), -1)
        if np.cross(rings[0, 1] - rings[0, 0], rings[0, 3] - rings[0, 0])[2] < 0:
            rings = rings[:, ::-1]
        first = len(self.faces)
        self.loft(rings, "oak", "oak_end", own_sides=True, wear=CUT_WEAR)
        self.darker(first)


# the plank shield ----------------------------------------------------------------------------------------------------------------------

AXLE = 3.0  # how high the axle lies on which the shield turns
CLOTH_AT = (2.2, -17.3, 39.0)  # the middle of the line the torn strip hangs from, on the shield's front
CLOTH_SWINGS = 0.5  # of the banner's 9 cm: the strip is a fifth as long, and the planks are close behind it


def plank_shield(seed=401, tall=48.0):
    """Knee high: rough planks, two iron bands. It turns on an axle that two iron pins hold in the floor; an iron prop with a spike holds it upright from behind."""
    foot, shield, prop, cloth = (Things(seed + k) for k in range(4))
    for y in (-19.5, 19.5):
        lean = foot.rng.uniform(-1.2, 1.2)
        foot.bar([(lean, y, -9), (0, y, AXLE + 2.4)], (1.2, 4.6), (0.8, 1.7), AHEAD, cut=0.35)
    foot.turned((0, -22.5, AXLE), LEFT, [(0, 1.3), (45, 1.3)], around=7, dents=0.01)
    # FOUR PLANKS, no two of a width or a height, each a little out of the upright.
    y, tops = -23.0, (0.90, 1.0, 0.94, 0.83)
    for wide, top, slope in zip((11.6, 12.6, 10.4, 11.4), tops, (3.5, -2.0, 5.0, -4.5), strict=True):
        shield.plank(y + wide / 2, wide - 0.4, 1.2 + shield.rng.uniform(-0.9, 0.9), tall * top, slope)
        y += wide
    for z, nails, rust in ((13.0, (-17.5, -5.5, 17.5), (0.36, 3.0)), (34.5, (-17, 6.5, 17.5), (0.60, 11.0))):
        rise = shield.rng.uniform(-0.012, 0.012)
        first = len(shield.faces)
        shield.band((0, 0, z), (0, rise, 1), 45.4, 3.7, 4.6, 0.75, AHEAD, nailed=())
        shield.rusty(first, LEFT, *rust)
        for at in nails:
            shield.rivet((2.6, at, z + shield.rng.uniform(-0.5, 0.5)), AHEAD, 1.35)
    # TWO STRAPS come down behind from the lower band and close round the axle.
    for at in (-12.5, 12.5):
        shield.bar([(-2.5, at, 15.6), (-2.5, at, AXLE - 0.4)], 4.4, 0.9, AHEAD)
        shield.turned((-0.2, at - 2.3, AXLE), LEFT, [(0, 2.6), (4.6, 2.6)], around=8, dents=0.015)
    # THE EYE for the prop, on the upper band.
    shield.bar([(-2.4, 0.6, 34.5), (-5.6, 0.6, 34.5)], 6.0, 2.2, UP)
    prop.bar([(-5.0, 0.6, 35.6), (-15, 0.9, 17), (-24.5, 0.6, 1.0)], (3.2, 2.6, 2.4), (1.9, 1.7, 1.7), UP, cut=0.4)
    # THE LOWER END IS RUBBED BRIGHT by the floor.
    for face, colour in zip(prop.faces, prop.colours, strict=True):
        colour[:, 1] = np.maximum(colour[:, 1], np.clip((9 - np.vstack(prop.corners)[list(face), 2]) / 6, 0, 1))
    prop.barb([(-24.0, 0.6, 1.9), (-29.0, 0.6, -8)], (2.6, 0.3), 1.9, LEFT, 2)
    # ONE TORN STRIP of the banner's cloth, held by two nails at the upper corner. It hangs over the band and drifts out past the edge.
    cloth.cloth((0, -22.3, CLOTH_AT[2]), (0, -12.3, CLOTH_AT[2] + 0.5), 29, strips=3, rows=6, sag=0.8, folds=2.2, ragged=0.65)
    for part in cloth.corners:
        down = CLOTH_AT[2] - part[:, 2]
        step = np.clip(down / 3.5, 0, 1)
        part[:, 0] = CLOTH_AT[0] + 2.0 * step * step * (3 - 2 * step) + step * np.sqrt(part[:, 0] ** 2 + 0.3) + 0.05 * down
        part[:, 1] -= 0.012 * np.maximum(down, 0) ** 2
    for colour in cloth.colours:
        colour[:, 0] *= CLOTH_SWINGS
    for y in (-20.4, -14.2):
        shield.rivet((CLOTH_AT[0] - 0.1, y, CLOTH_AT[2] - 1.0), AHEAD, 1.7)
    shield.drop_unseen(foot, prop, step=0.8)
    return {"foot": (foot, ZERO), "shield": (shield, (0, 0, AXLE)), "prop": (prop, (-5.0, 0.6, 34.5)), "cloth": (cloth, CLOTH_AT)}


# the stakes with barbs ------------------------------------------------------------------------------------------------------------------


def barbed_stake(seed=431, which=0):
    """The stake of the Impaler's plate, 114 cm out of the floor and slanting, with six barbs that point back down the shaft."""
    p = Things(seed + which)
    bow = (-3.0, 2.5, 0.5)[which]
    p.beam([(0, 0, -20), (14, bow, 32), (31, 0, 84)], (8.6, 8.0, 5.6), (8.6, 8.0, 5.6), LEFT, cut=2.0, every=30, rough=0.6, chips=0.5)
    p.darker(0)
    ahead = unit((8, 0, 24))
    # AN IRON SLEEVE is nailed on the shaft; the point and the four upper barbs are forged to it.
    face = len(p.faces)
    p.band((27.4, 0.3, 74.5), (17, 0, 52), 6.6, 6.6, 13, 0.7, LEFT, nailed=())
    p.rusty(face, (17, 0, 52), (0.695, 0.805, 0.945)[which], (7.0, 3.0, 6.0)[which])
    p.barb([(29.6, 0, 80), (33, 0, 91), (41, 0, 114)], (5.8, 7.0, 0.4), 4.6, LEFT, 3)
    root, first = np.array((29.6, 0.1, 80.5)), 20 + 25 * which
    for k in range(4):
        out = turn(np.cross(ahead, LEFT), ahead, first + 90 * k + p.rng.uniform(-9, 9))
        low = (0.0, 7.5)[k % 2]
        at, long = root - ahead * low + out * 2.2, p.rng.uniform(15.5, 19) * (1.0, 0.85)[k % 2]
        p.barb([at + ahead * 5.0, at + out * long * 0.27 - ahead * long * 0.28, at + out * long * 0.55 - ahead * long * 0.95], (4.0, 6.2, 0.3), 3.2, ahead, 3, nicks=0.03)
    for side in (1, -1):
        out = turn(np.cross(ahead, LEFT), ahead, first + 45 + 90 * side)
        p.rivet(np.array((26.0, 0.3, 70.3)) + out * 4.3, out, 1.3)
    # TWO MORE lower down, driven through the wood under a band.
    way = unit((17, 0.0, 52))
    middle = np.array((18.6, bow * 0.62, 46.0))
    face = len(p.faces)
    p.band(middle, way, 7.4, 7.4, 4.6, 0.7, LEFT, nailed=())
    p.rusty(face, way, (0.28, 0.45, 0.17)[which], 1.0)
    for side in (1, -1):
        out = turn(np.cross(way, LEFT), way, first + 45 + 90 * side + p.rng.uniform(-10, 10))
        at, long = middle + out * 2.8, p.rng.uniform(13, 15.5)
        p.barb([at + way * 3.0, at + out * long * 0.30 - way * long * 0.26, at + out * long * 0.60 - way * long * 0.95], (3.6, 5.4, 0.3), 2.8, way, 3, nicks=0.03)
    p.heap(ZERO, 15, 5, 5, 5, 4)
    return {"stake": (p, ZERO)}


# the wider bow --------------------------------------------------------------------------------------------------------------------------

HIGH = 62.0  # the middle of today's beam
STRING, APART, FAN = -34.0, 15.5, 5.0  # where the bolts end, how far apart they lie there, how many degrees each turns from the next
BOLT_UP = HIGH + 15.6  # as today's bolt


def bolt_place(k):
    """Where the bolt number k (-2 to 2) lies: the place of its end and its turn about z."""
    return (STRING, APART * k, BOLT_UP), FAN * k


def in_groove(k, x, z):
    return np.array((x, APART * k + (x - STRING) * np.tan(np.radians(FAN * k)), z))


def wide_bow(seed=461):
    """It takes the place of `Ballista_head`: the same beam and winch, a deck with five grooves, a frame half as wide again."""
    p, z = Things(seed), HIGH
    p.beam([(-72, 0, z), (86, 0, z + 0.5)], 15, (17, 13), cut=1.8, every=80, chips=0.35)
    # TWO SLEEPERS across the beam, iron-strapped to it, carry the deck.
    for x, half in ((-26, 37), (72, 49)):
        p.beam([(x, -half, z + 6.2), (x, half, z + 6.0)], 9, 5.2, UP, cut=1.0, every=99, chips=0.4)
    p.band((-14, 0, z), AHEAD, 15, 17, 5, 0.8, nailed=(0, 1))
    # THE GROOVES: a board under each bolt, a rail between them. The rails begin ahead of the feathers.
    deck = len(p.faces)
    for k in range(-2, 3):
        p.bar([in_groove(k, -32, z + 10.2), in_groove(k, 84 - 2.5 * abs(k) + p.rng.uniform(-2, 2), z + 10.2)], (14.3, 23.5), 2.8, UP, "oak", "oak_end", cut=0.6, rough=0.3)
    for k in np.arange(-2.5, 3):
        p.bar([in_groove(k, 9, z + 12.4), in_groove(k, 78 - 2 * abs(k) + p.rng.uniform(-2, 2), z + 12.4)], (3.4, 4.4), 4.4, UP, "oak", "oak_end", cut=0.7, rough=0.25)
    p.darker(deck)
    # THE FRAME that holds the two thick twists of rope.
    x, inner, rope_at, outer = 46.0, 53.0, 64.0, 75.0
    for up, thick in ((z - 2.0, 9), (z + 33, 8)):
        p.beam([(x, -81, up), (x, 0, up + p.rng.uniform(-0.8, 0.8)), (x, 81, up)], 17, thick, cut=1.6, chips=0.4, every=40)
    for y in (-outer, -inner, inner, outer):
        p.beam([(x, y, z + 1.5), (x, y, z + 30)], 11, 6.5, LEFT, cut=1.0, every=60)
        for up in (z - 2.0, z + 33):
            face = len(p.faces)
            p.band((x, y, up), LEFT, 17, 8.6, 4.6, 0.8, nailed=(0,))
            if (y, up) in ((-outer, z + 33), (inner, z - 2.0)):
                p.rusty(face, AHEAD, (0.64, 0.92)[y > 0], 6.0)
    p.band((x, 0, z - 1), AHEAD, 15.4, 20, 5, 0.8, nailed=(0, 1))
    for side in (-1, 1):
        y = side * rope_at
        for k in range(4):
            a = np.radians(90 * k + 20)
            b = a + np.radians(80)
            p.rope([(x + 3.6 * np.cos(a), y + 3.6 * np.sin(a), z + 1), (x + 2.7 * np.cos((a + b) / 2), y + 2.7 * np.sin((a + b) / 2), z + 15.5),
                    (x + 3.6 * np.cos(b), y + 3.6 * np.sin(b), z + 30)], 2.7, 6, count=3)
        p.turned((x, y, z + 37), UP, [(-0.5, 7.4), (2.0, 7.0), (2.8, 5.4)], around=12)
        p.bar([(x - 7, y + 1, z + 40.4), (x + 7, y - 1, z + 40.4)], 2.2, 1.8)
        # THE ARMS ARE DRAWN BACK, as they stand before the shot.
        root, elbow, tip = np.array((x + 4, y - side * 4, z + 15.5)), np.array((x - 14, side * (rope_at + 18), z + 16)), np.array((x - 42, side * (rope_at + 37), z + 15))
        p.beam([root, elbow, tip], (8.4, 8, 4.8), (9.4, 8.4, 5.2), cut=1.1, every=28, chips=0.4)
        for share, size in ((0.62, 7.6), (0.9, 5.8)):
            p.band(elbow + (tip - elbow) * (share * 2 - 1), tip - elbow, size, size + 0.8, 4, 0.55, nailed=())
        p.band(tip - unit(tip - elbow) * 2.5, tip - elbow, 5.0, 5.4, 3.0, 1.3, nailed=(), surface="rope")
        p.rope([tip, (-17, side * 68, z + 14.8), (STRING - 3.4, side * 34, z + 14.4)], 1.3, 6, count=4, soft=0.05)
    # THE SHOE: an iron bar across all five bolts. The string pulls at its two ends, the claw holds it in the middle.
    face = len(p.faces)
    p.iron([(STRING - 2.6, -37.5, z + 14.6), (STRING - 2.6, 37.5, z + 14.6)], 3.6, 5.6, UP, every=80)
    p.rusty(face, LEFT, 0.60, 9.0)
    p.bar([(-49, 0, z + 12), (STRING - 1, 0, z + 12.4)], 8, 5.4, cut=0.8)
    p.bar([(STRING - 1.6, 0, z + 15), (STRING - 1.6, 0, z + 21)], 5, 2.4, LEFT)
    # THE WINCH, as today.
    p.turned((-61, -15, z + 12), LEFT, [(0, 8.6), (1.6, 8.6), (2.2, 5), (27.8, 5), (28.4, 8.6), (30, 8.6)], "oak", 12)
    p.coil((-61, -8, z + 12), LEFT, 15, 6.2, 2.5, 2.2, 4, 9)
    p.rope([(-61, 2, z + 18.8), (-48, 1, z + 13.5)], 1.5, 6, count=2)
    for side in (-1, 1):
        p.bar([(-61, side * 12.4, z + 4), (-61, side * 12.4, z + 19)], 6, 2.2, LEFT)
        for k in range(2):
            d = turn(np.array((24.0, 0, 0)), LEFT, 38 + 90 * k + 17 * side)
            p.bar([(-61, side * 19, z + 12) - d, (-61, side * 19, z + 12) + d], 2.8, 2.8, LEFT, "oak", "oak_end", cut=0.6)
        p.turned((-61, side * 15, z + 12), (0, side, 0), [(0, 3), (6.5, 2.8)], around=8)
    p.drop_unseen()
    return {"head": (p, (0, 0, 49.5))}


def light_bolt(seed=481):
    """Half the triangles of `Ballista_bolt`, the same length, thickness, head and three feathers: for a bow that carries three bolts or more."""
    p, z = Things(seed), BOLT_UP
    p.bar([(STRING, 0, z), (40, 0.4, z + 0.3), (113, 0, z)], (4.6, 5.6, 4.6), (4.6, 5.6, 4.6), UP, "oak", "oak", cut=1.35, rough=0.2)
    a = np.radians((0, 60, 120, 180, 240, 300))
    p.loft([np.column_stack((np.full(6, at), r * np.cos(a), z + r * k * np.sin(a))) for at, r, k in ((106, 3.4, 1), (115, 3.4, 1), (117.5, 6.2, 0.55), (127, 3.6, 0.6), (137.5, 0.5, 1))],
           "steel", "steel", own_sides=True, wear=[1] * 6)
    p.band((103, 0, z), AHEAD, 5, 5, 3.4, 0.5, nailed=())
    p.band((-24, 0, z), AHEAD, 4.8, 4.8, 4.0, 0.6, nailed=(), surface="rope")
    for degrees in (90, 215, 325):
        out = np.array((0, np.cos(np.radians(degrees)), np.sin(np.radians(degrees))))
        p.bar([np.array((-22.0, 0, z)) + out * 5.6, np.array((6.0, 0, z)) + out * 4.6], (7.4, 4.2), 0.9, np.cross(AHEAD, out), "oak", cut=0.25, rough=0.15)
    return {"bolt": (p, (STRING, 0, z))}


THINGS = {"PlankShield": plank_shield, "BarbedStake1": lambda: barbed_stake(which=0), "BarbedStake2": lambda: barbed_stake(which=1), "BarbedStake3": lambda: barbed_stake(which=2), "WideBallista": wide_bow, "LightBolt": light_bolt}
#: What the coordinator asked for, "about", and a tenth more.
MOST = {"PlankShield": 810, "BarbedStake1": 550, "BarbedStake2": 550, "BarbedStake3": 550, "WideBallista": 3900, "LightBolt": 400}


def count():
    for name, make in THINGS.items():
        parts = make()
        each = {part: p.triangles() for part, (p, _) in parts.items()}
        low, high = np.min([p.size()[0] for p, _ in parts.values()], 0), np.max([p.size()[1] for p, _ in parts.values()], 0)
        print(f"{name}: {sum(each.values())} triangles of {MOST[name]} {each}, {np.round(high - low).astype(int)} cm, from {np.round(low).astype(int)} to {np.round(high).astype(int)}")


def main():
    import war_machines

    folder, *names = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    from blender_kit import fresh_scene, plain

    fresh_scene()
    grey = plain("grey", (0.2, 0.2, 0.2))  # Unreal puts on M_War, and M_War_Cloth on what is called cloth
    for name in names or THINGS:
        for part, (pile, about) in THINGS[name]().items():
            war_machines.save_fbx(war_machines.build(f"{name}_{part}", pile, np.asarray(about, float), grey), folder)
            print("SM1 file", f"{name}_{part}.fbx", pile.triangles())


if __name__ == "__main__":
    if "--" in sys.argv:
        main()
    else:
        count()
