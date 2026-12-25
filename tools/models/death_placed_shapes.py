"""Four things that Death's rules place: the Grim Totem, the Necrotic Bloom, the Obsidian Sarcophagus and the bone pyre.

Lengths are centimetres, z is up, a thing's zero lies on the floor in its middle and its front looks toward +x. After the page of looks the owner approved on
2026-12-23. All of it is DRY: old bone, black earth, grey linen, black glass; no fire, no slime. The bones are the shared real ones (`grave_parts.py`), and their
pictures are Death's own (`death_things_surfaces.py`). A part that moves has its zero where it turns; its state says where that place is and how it is turned there.
"""

from __future__ import annotations

import functools

import numpy as np
from demon_parts import AHEAD, LEFT, UP, Rock
from field import Ball, noise
from grave_parts import MIDDLE, NOWHERE, SKULL, Grave, curved
from placed_parts import hung, limb, mound, ragged, rows_and_columns, sheet, strap, wrapped
from war_parts import turn, unit

FEMUR, SHIN, ARM = "leg_femur.l", "leg_tibula.l", "arm_humerus.l"


class Dead(Grave):
    def bones(self, *what, **known):
        """No edge of a bone is sharp: with so few sides it would look cut with a knife."""
        first = len(self.faces)
        made = super().bones(*what, **known)
        self.round.update(range(first, len(self.faces)))
        return made


# the Grim Totem ------------------------------------------------------------------------------------------------------------

#: Where the lantern hangs, and where it lies when the totem was dispelled.
HOOK, FALLEN = (5.0, 66.0, 191.0), (34.0, 78.0, 15.0)


@functools.cache
def post():
    p = Dead(41)
    p.trunk([(0, -4, -10), (3, 12, 52), (-4, 15, 112), (3, -3, 176), (1, -8, 236)], (17, 14, 12, 10.5, 6.5), 13, 11, 3)
    # THE LONG ARM holds the lantern, the short one a torn cloth.
    p.trunk([(2, 0, 172), (6, 20, 196), (2, 46, 209), (5, 68, 203)], (8.5, 7, 5.5, 3.6), 9, 11, 7)
    p.trunk([(-2, 8, 140), (-6, -20, 160), (-3, -52, 157)], (8, 6.5, 4.0), 9, 11, 11)
    # THE SKULLS: a large one on the tip with its jaw hanging, two bound to the post under it.
    p.skull((6, -8, 243), (1, -0.12, -0.30), size=1.85, most=700, jaw=24)
    p.skull((16, -5, 168), (1, -0.35, -0.18), size=1.5, most=460)
    p.skull((13, 20, 122), (0.9, 0.55, -0.15), up=(0.1, -0.25, 1), size=1.45, most=400, pale=-0.08)
    p.skull((-18, 10, 138), (-1, 0.25, -0.2), size=1.35, most=360, pale=-0.12)
    # TWO THIGH BONES crossed behind the large skull.
    p.long_bone((-9, -46, 249), (-5, 26, 206), FEMUR, 1.5, 110)
    p.long_bone((-12, 32, 252), (-8, -40, 203), FEMUR, 1.5, 110)
    wrapped(p, (1, -6, 212), (0.05, -0.08, 1), 10.5, 13, loose=((-60, 34), (150, 26)))
    wrapped(p, (3, 2, 152), (0.10, -0.25, 1), 13.0, 11, loose=((35, 30),))
    # ONE HEAVY TORN CLOTH on the short arm.
    columns = 28
    y = np.linspace(-12, -50, columns)
    top = np.column_stack((np.interp(y, (-50, -12), (-3, -3)), y, np.interp(y, (-50, -24, -12), (155, 156, 151))))
    tears = ((15, 0.52),)
    cloth = hung(top, 104 * ragged(columns, 6, 0.22, ((0.78, 0.34, 0.25), (0.05, 0.22, 0.2))), 1.5, 40, seed=3, tears=tears, waves=4)
    sheet(p, cloth, "linen", (4, 3), tears)
    # THE CHAIN'S LAST LINKS stay on the arm when the lantern falls.
    p.ring((5, 66, 203), (0.2, 1, 0), 5.4, 0.9, surface="iron")
    p.chain([(5, 66, 199), (5, 66, 190)], 7.0, 0.8)
    mound(p, 50, 21, 4, hole=9.0)
    for at, size in (((38, -22, 3), 9.0), ((-30, 34, 3), 11.0), ((24, 36, 2), 7.0)):
        p.clod(np.array(at, float), size, "stone")
    curved(p, "ripcage_08", (40, 14, 5), (70, 10, 40), 60, 1.4)
    p.long_bone((20, -46, 4), (54, -30, 3), ARM, 1.3, 80)
    p.skull((33, 6, 7), (0.7, 0.5, 0.5), up=(-0.4, 0.3, 0.8), size=1.3, most=320, pale=-0.1)
    return p


def square(half, z, cut=0.18):
    """A square with its corners struck off, as a ring of eight corners."""
    c = half * (1 - cut)
    return np.array(((half, -c, z), (half, c, z), (c, half, z), (-c, half, z), (-half, c, z), (-half, -c, z), (-c, -half, z), (c, -half, z)), float)


@functools.cache
def lantern():
    """An old square lantern of rusted iron with panes of milky horn. Its zero is the ring it hangs by."""
    p = Dead(43)
    p.ring((0, 0, -3), (0.15, 1, 0), 4.6, 0.9, surface="iron")
    p.loft([square(h, z) for h, z in ((1.6, -6.5), (2.6, -9), (3.4, -10), (8.0, -15), (14.5, -20), (15.6, -21), (15.0, -23), (12.0, -23.4))][::-1], "iron", "iron", own_sides=True, wear=(0.4,) * 8)
    p.loft([square(h, z) for h, z in ((9.0, -62.5), (14.2, -60), (14.8, -58), (13.8, -56.4), (11, -56))], "iron", "iron", own_sides=True, wear=(0.4,) * 8)
    for x, y in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
        p.iron([(11.6 * x, 11.6 * y, -57), (12.2 * x, 11.8 * y, -40), (11.6 * x, 11.6 * y, -22.5)], 2.4, 2.4, (x, y, 0.0), every=20)
    for z in (-34, -46):
        for axis in (0, 1):
            for sign in (1, -1):
                a, b = np.array((-11.5, sign * 11.7, z)), np.array((11.5, sign * 11.7, z + 0.6))
                p.iron([a[[1, 0, 2]] if axis else a, b[[1, 0, 2]] if axis else b], 0.9, 1.2, UP, every=40, cut=0.2)
    # WHAT GIVES THE COLD LIGHT, brightest low down, where the wick is.
    first = len(p.faces)
    p.loft([square(h, z, 0.1) for h, z in ((10.6, -56.5), (10.8, -46), (10.6, -34), (10.4, -22.5))], "pale", None, own_sides=True)
    corners = np.vstack(p.corners)
    for k in range(first, len(p.faces)):
        p.colours[k][:, 3] = 1 - np.interp(corners[list(p.faces[k])][:, 2], (-56, -46, -24), (0.9, 1.0, 0.35))
    p.rubbed(((0, 0, -4), 8), least=0.06)
    return p


def totem(fallen):
    def made():
        return {"post": (post(), NOWHERE, NOWHERE), "lantern": (lantern(), FALLEN if fallen else HOOK, (96, 9, 24) if fallen else (3, -4, 0))}

    return made


TOTEM = {"stands": (totem(False), 1.0), "cleansed": (totem(True), 0.0)}


# the Necrotic Bloom --------------------------------------------------------------------------------------------------------

#: How far from the middle and how high the petals turn while the flower stands, and once it lies flat.
HINGE, LYING = (15.0, 47.0), (25.0, 17.0)
#: The petals: long or short, which way they look, how far they are open when the flower is open, how far when it lies flat.
PETALS = tuple(("short" if k % 2 else "long", 60 * k + off, tilt, flat) for k, (off, tilt, flat) in enumerate(((4, 62, 98), (-5, 50, 95), (6, 68, 101), (-4, 55, 96), (3, 64, 99), (-6, 47, 94))))
#: Which petals a damaged flower has lost: they lie on the floor (which way, how far from the middle, how turned).
LOST = {0: (12, 74, 40), 4: (228, 82, -60)}


@functools.cache
def petal(kind, seed):
    """One petal: a keel like a backbone with five ribs to each side that grip like fingers, and old skin of bone between them near the keel.

    It stands on its zero and looks inward, toward -x."""
    p = Dead(50 + seed)
    long, wide = (92.0, 27.0) if kind == "long" else (76.0, 24.0)
    # IT BENDS outward at its foot and inward toward its tip.
    angle = np.radians(np.interp(np.linspace(0, 1, 60), (0, 0.35, 1), (38, 4, -56)))
    way = np.cumsum(np.column_stack((np.sin(angle), 0 * angle, np.cos(angle))) * long / 60, axis=0)

    def on_keel(s):
        at = np.column_stack([np.interp(s, np.linspace(0, 1, 60), way[:, k]) for k in range(3)])
        lean = np.interp(s, np.linspace(0, 1, 60), angle)
        ahead = np.column_stack((np.sin(lean), 0 * lean, np.cos(lean)))
        return at, ahead, np.column_stack((np.cos(lean), 0 * lean, -np.sin(lean)))

    def along_rib(s, w, half):
        """A place on the rib that leaves the keel at `s`, `w` of its length out: it climbs as it runs out and comes round inward."""
        at, ahead, back = (one[0] for one in on_keel(np.array([s])))
        q = abs(w)
        return at + np.sign(w) * half * np.sin(1.15 * q) / np.sin(1.15) * LEFT + ahead * half * 0.50 * q**1.3 + back * half * (0.10 * q - 0.78 * q**2.1)

    ribs = 5
    feet = np.linspace(0.14, 0.84, ribs)
    halves = wide * np.interp(feet, (0, 0.35, 0.6, 1), (0.62, 1.0, 0.95, 0.42))
    for side in (-1, 1):
        for s, half in zip(feet, halves, strict=True):
            # ONE OR TWO are broken off.
            end = 0.55 if p.rng.uniform() < 0.10 else p.rng.uniform(0.92, 1.08)
            path = [along_rib(s, side * w * end, half) for w in (0.0, 0.3, 0.62, 1.0)]
            limb(p, path, (2.5, 2.1, 1.7, 0.7), "bone", every=np.linalg.norm(np.diff(path, axis=0), axis=1).sum() / 3.01, squash=0.62, up=(1, 0, 0.2), seed=seed, blunt=0.2, many=5)
    # THE SKIN BETWEEN THEM, torn off in a hollow line between each two.
    s = np.sort(np.concatenate((feet, (feet[:-1] + feet[1:]) / 2, (0.03, 0.93))))
    whole = np.interp(s, feet, halves)
    reach = np.where(np.isin(s, feet), 0.80, np.where(s > 0.9, 0.18, 0.42)) * p.rng.uniform(0.85, 1.12, len(s))
    w = np.array((-1, -0.5, 0.0, 0.5, 1.0))
    shape = np.array([[along_rib(a, b * c, d) for b in w] for a, c, d in zip(s, reach, whole, strict=True)])
    flat = np.stack((np.broadcast_to((s * long)[:, None], shape.shape[:2]), w[None] * whole[:, None]), -1) + p.rng.uniform(0, 60, 2)
    back = on_keel(s)[2]
    dark = np.where(np.isin(s, feet), 0.55, 0.32)[:, None] * np.interp(np.abs(w), (0, 1), (0.8, 1.2))[None]
    for off, over in ((0.5, False), (-0.5, True)):
        first = len(p.faces)
        rows_and_columns(p, shape + off * back[:, None] * np.interp(np.abs(w), (0.3, 1), (1, 0))[None, :, None], flat, "bone", shade=dark)
        # THE FIRST looks away from the flower's middle, the other one toward it.
        corners = np.vstack(p.corners)
        a, b, c = (corners[k] for k in p.faces[first + 4 * (len(s) // 2) + 2][:3])
        if (np.cross(b - a, c - a) @ back[len(s) // 2] < 0) != over:
            turned_round(p, first)
    # THE KEEL: knob after knob.
    knobs = 8
    t = np.linspace(0, 0.99, 2 * knobs + 1)
    line, d, n = on_keel(t)
    r = np.interp(t, (0, 0.5, 1), (5.4, 3.9, 1.3)) * np.where(np.arange(len(t)) % 2 == 1, 1.18, 0.72)
    a = np.arange(6) / 6 * 2 * np.pi
    rings = line[:, None] + (n * 1.0)[:, None] + (np.cos(a)[None, :, None] * LEFT + np.sin(a)[None, :, None] * n[:, None] * 1.15) * r[:, None, None]
    first = len(p.faces)
    p.loft(rings[:, ::-1], "bone", "bone")
    outward(p, first, line.mean(0))
    p.round.update(range(first, len(p.faces)))
    return p


def turned_round(p, first):
    for k in range(first, len(p.faces)):
        p.faces[k], p.places[k], p.colours[k] = p.faces[k][::-1], p.places[k][::-1], p.colours[k][::-1]


def outward(p, first, middle):
    """Turns the skin of a closed body round if it looks inward: the sum over its faces says which way it looks."""
    corners = np.vstack(p.corners)
    volume = 0.0
    for face in p.faces[first:]:
        c = corners[list(face)] - middle
        for k in range(1, len(face) - 1):
            volume += c[0] @ np.cross(c[k], c[k + 1])
    if volume < 0:
        turned_round(p, first)


@functools.cache
def heart():
    """What the petals hide: a skull that looks up."""
    p = Dead(47)
    p.skull(NOWHERE, (0.72, 0.05, 0.70), up=(-0.7, 0, 0.7), size=1.6, most=460, jaw=14)
    return p


@functools.cache
def fingers():
    """The bones of fingers that stand round the skull."""
    p = Dead(48)
    for k in range(7):
        a = np.radians(360 / 7 * k + 20)
        out = np.array((np.cos(a), np.sin(a), 0))
        p.long_bone(out * 13 + (0, 0, -6), out * (21 + 3 * (k % 2)) + (0, 0, 15 + 4 * (k % 3)), "metacarpal.middle.l", 2.3, 40)
    return p


def in_bone(p):
    """A trunk is wound out of the wood's picture: here it wears the bone's."""
    wood, bone = (p.strips[name][0] for name in ("wood", "bone"))
    for places in p.places:
        places[:, 1] = bone + 0.004 + (places[:, 1] - wood - 0.004) * 0.9


def claws(p, high):
    """Roots like the fingers of a hand: two bones each, bent at a knuckle, that hold on to the earth."""
    for k in range(5):
        a = np.radians(72 * k + (0, 14, -9, 11, -13)[k])
        out, far = np.array((np.cos(a), np.sin(a), 0)), 50 + (0, 12, 5, 15, 8)[k]
        knuckle = out * far * 0.62 + (0, 0, high * (0.80 + 0.1 * (k % 2)))
        p.long_bone(out * 5 + (0, 0, high), knuckle, ARM, 1.25, 66, 40 * k)
        p.long_bone(knuckle, out * far + (0, 0, -8), "arm_radius.l", 2.0, 60, 70 * k)


@functools.cache
def stalk():
    """A stem of bone wound out of several, and its roots."""
    p = Dead(45)
    p.trunk([(0, 0, -6), (3, 1, 16), (-2, 2, 33), (0, 0, 46)], (13, 9.5, 10, 15), 12, 6.5, 5, "bone", 0.16)
    in_bone(p)
    claws(p, 27)
    mound(p, 50, 12, 5, hole=6.0)
    return p


@functools.cache
def stump():
    """What is left in the middle once the flower lies flat: the roots, and splinters where the stem broke off."""
    p = Dead(46)
    p.trunk([(0, 0, -6), (2, 1, 9)], (13, 10), 12, 6.5, 5, "bone", 0.22)
    in_bone(p)
    claws(p, 15)
    mound(p, 50, 9, 5, hole=6.0, clods=9)
    return p


def hinge(way, far, high):
    a = np.radians(way)
    return (far * np.cos(a), far * np.sin(a), high)


def bloom(state):
    def made():
        flat = state == "flat"
        parts = {"stump": (stump(), NOWHERE, NOWHERE)} if flat else {"stalk": (stalk(), NOWHERE, NOWHERE)}
        if flat:
            parts["heart"] = (heart(), (64, -40, 11), (40, 45, 20))
        else:
            parts |= {"heart": (heart(), (0, 0, 60), NOWHERE), "fingers": (fingers(), (0, 0, 46), NOWHERE)}
        for k, (kind, way, opened, lies) in enumerate(PETALS):
            one = petal(kind, k)
            if flat:
                parts[f"petal{k + 1}"] = (one, hinge(way, *LYING), (0, lies, way))
            elif state == "torn" and k in LOST:
                a, far, spun = LOST[k]
                parts[f"petal{k + 1}"] = (one, hinge(a, far, 15), (0, 97, a + spun))
            else:
                parts[f"petal{k + 1}"] = (one, hinge(way, *HINGE), (0, {"closed": -2}.get(state, opened + (12 if state == "torn" else 0)), way))
        return parts

    return made


BLOOM = {"closed": (bloom("closed"), 0.4), "open": (bloom("open"), 1.0), "torn": (bloom("torn"), 0.6), "flat": (bloom("flat"), 0.0)}


# the Obsidian Sarcophagus --------------------------------------------------------------------------------------------------

BANDS, APART, RIM = 8, 30.0, 82.0
#: Half the coffin's width at places along it: narrow at the feet (-y), widest at the shoulders.
ALONG, HALF = (-130, 52, 130), (32, 58, 38)
LID_OFF = ((-104.0, 8.0, 38.0), (0, -52, 4))


def half_wide(y):
    return np.interp(y, ALONG, HALF)


class Coffin:
    """A long body with six sides seen from above: between two heights, `more` cm wider than the coffin at each of them, struck flat and nowhere quite even."""

    def __init__(self, low, high, more=(0.0, 0.0), roof=0.0, seed=0):
        self.low, self.high, self.more, self.roof, self.seed = low, high, more, roof, seed

    def box(self):
        wide = max(self.more) + 2
        return np.array((-58 - wide, -130 - wide, self.low)), np.array((58 + wide, 130 + wide, self.high + self.roof))

    def __call__(self, p):
        x, y, z = p[..., 0], p[..., 1], p[..., 2]
        more = np.interp(z, (self.low, self.high), self.more)
        side = -np.inf
        for (a, b), (u, v) in zip(zip(ALONG[:-1], ALONG[1:], strict=True), zip(HALF[:-1], HALF[1:], strict=True), strict=True):
            lean = np.hypot(1, (v - u) / (b - a))
            side = np.maximum(side, (np.abs(x) - (u + (y - a) * (v - u) / (b - a))) / lean - more)
        side = np.maximum(side, np.abs(y) - 130 - more)
        top = z - self.high
        if self.roof:
            # FOUR SLOPES up to a ridge.
            top = np.maximum(z - self.high - self.roof * (1 - np.abs(x) / (half_wide(y) + 4)), z - self.high - self.roof * (1 - (np.abs(y) - 84) / 46)) * 0.88
        return np.maximum(side, np.maximum(top, self.low - z))


def struck(rock, places):
    """Glass breaks in shells: a ball is taken out of an edge at each place (where, how large)."""
    for at, size in places:
        rock.field.cut(Ball(at, (size, size * 1.25, size * 0.9)), 0.3)


@functools.cache
def box():
    p = Dead(61)
    rock = Rock((-66, -142, -4), (66, 142, 90), 1.7, 61)
    rock.add(Coffin(-3, 11, (6, 5)), soft=0.3).add(Coffin(8, 70, (-3, 0)), soft=0.3).add(Coffin(66, RIM, (0, 4)), soft=0.3)
    rock.field.cut(Coffin(24, 100, (-13, -12)), 0.3)
    struck(rock, (((63, 66, 84), 13), ((47, -72, 82), 10), ((-62, 40, 84), 13), ((36, 137, 80), 11), ((-40, -100, 84), 10), ((62, 18, 12), 9), ((44, -122, 8), 11), ((55, 106, 76), 7), ((40, -134, 70), 9)))
    p.stone(rock, 3000, rough=0.35, chips=7, ash=0.2, surface="glass", smooth=lambda c, a: 0.55 * np.ones(len(c)))
    # INSIDE IT LIES old linen, pressed down where somebody lay.
    y, x = np.linspace(-112, 112, 15), np.linspace(-1, 1, 7)
    points = np.empty((15, 7, 3))
    for i, one in enumerate(y):
        w = x * (half_wide(one) - 13.5)
        lay = 7 * np.exp(-((w / 17) ** 2)) * (np.abs(one) < 95)
        points[i] = np.column_stack((w, np.full(7, one), 31 - lay + 2.2 * noise(np.column_stack((w, np.full(7, one), 0 * w)), 14, 3)))
    rows_and_columns(p, points, np.stack(np.meshgrid(y, x * 50, indexing="ij"), -1), "linen", inside_out=True, shade=np.full((15, 7), 0.3))
    return p


@functools.cache
def lid():
    p = Dead(62)
    p.sunk = False
    rock = Rock((-68, -144, -4), (68, 144, 30), 1.7, 62)
    rock.add(Coffin(0, 9, (5, 4), 17.0), soft=0.3)
    struck(rock, (((62, 42, 7), 12), ((-56, 92, 6), 12), ((38, -122, 7), 13), ((-46, -52, 9), 10), ((8, 88, 27), 11), ((-4, -46, 28), 9), ((44, 124, 6), 11)))
    p.stone(rock, 1700, rough=0.18, chips=8, ash=0.2, surface="glass", smooth=lambda c, a: 0.55 * np.ones(len(c)))
    return p


@functools.cache
def half_band(k, sign):
    """Half of an iron band, from its foot up the coffin's side and over the lid to where it tore. Its zero is its foot."""
    p = Dead(70 + 2 * k + (sign > 0))
    y = (k - (BANDS - 1) / 2) * APART
    wide = half_wide(y)
    end = p.rng.uniform(-3, 3)
    foot = wide + 7.4
    # DRAWN TIGHT it stands off the wall between the foot and the rim, and lies on the lid.
    roof = lambda x: min(17 * (1 - x / (wide + 4)), 17 * (1 - (abs(y) - 84) / 46))  # noqa: E731
    bend = (wide + 4) * max(0.0, (abs(y) - 84) / 46)
    over = [(x, 0, RIM + 10.6 + max(roof(x), 0)) for x in (wide + 3.5, bend + 4, 5)]
    way = np.array([(foot, 0, 0), (foot, 0, 12), (foot - 1.6, 0, RIM + 7.5), *over, (0, 0, over[-1][2] + 0.6 + 0.2 * end)], float)
    way[:, 0] = (way[:, 0] - foot) * sign
    strap(p, way, (0, 1, 0) if sign < 0 else (0, -1, 0), 9.0, 1.6)
    for z in (6, 26, 56, 80):
        p.rivet(((1.4 - 1.6 * z / 90) * sign, 0, z), (sign, 0, 0), 1.9)
    return p


#: How a broken half lies: how far from its foot's old place, along the coffin, how high, and which way it points.
FELL = ((26, 12, 5, 172), (44, -8, 6, 200), (20, 20, 12, 158), (38, 6, 5, 188), (30, -18, 13, 205), (52, 10, 6, 165), (24, -6, 12, 192), (40, 16, 5, 176))


def sarcophagus(broken, opened=False):
    def made():
        parts = {"box": (box(), NOWHERE, NOWHERE), "lid": (lid(), *LID_OFF) if opened else (lid(), (0, 0, RIM), NOWHERE)}
        # THEY BREAK in no order that one could foresee.
        order = (4, 1, 6, 3, 0, 7, 2, 5)
        for k in range(BANDS):
            y = (k - (BANDS - 1) / 2) * APART
            foot = half_wide(y) + 7.4
            for name, sign in (("front", 1), ("back", -1)):
                one = half_band(k, sign)
                if order.index(k) < broken:
                    out, along, high, way = FELL[(k + 3 * (sign < 0)) % 8]
                    # ON THE FAR SIDE the lid comes down over them.
                    out = out if sign > 0 else 0.5 * out
                    parts[f"band{k + 1}_{name}"] = (one, (sign * (foot + out), 0.86 * y + along - 40, high), (90, 0, way if sign > 0 else way - 180))
                else:
                    parts[f"band{k + 1}_{name}"] = (one, (sign * foot, y, 0), NOWHERE)
        return parts

    return made


SARCOPHAGUS = {"sealed": (sarcophagus(0), 0.4), "three_broken": (sarcophagus(3), 0.4), "open": (sarcophagus(8, True), 0.0)}


# the bone pyre -------------------------------------------------------------------------------------------------------------

BUNDLES, FOOT = 6, 40.0
#: How each bundle lies before it is pulled in: how far out, how far tipped, how it is turned on the floor; and once it has flown apart.
LOOSE = ((66, 114, 52), (78, 110, -64), (60, 116, 78), (84, 112, -38), (70, 115, 61), (76, 109, -83))
APART_AT = ((150, 113, 70), (118, 110, -120), (172, 115, 45), (132, 111, 140), (160, 112, -60), (124, 114, -150))


@functools.cache
def bundle(k):
    """A sixth of the heap, as it stands when all bones are pulled together. Its zero is the place on the floor it tips about, the heap's middle lies toward -x."""
    p = Dead(80 + k)
    rng = np.random.default_rng(90 + k)
    way = lambda x, y, z: np.array((x - FOOT, y, z), float)  # noqa: E731
    j = lambda much=4.0: rng.uniform(-much, much, 3)  # noqa: E731
    p.long_bone(way(48, -13, 1) + j(3), way(9, 4, 72) + j(), FEMUR, 1.9, 64, rng.uniform(0, 360))
    p.long_bone(way(43, 13, 1) + j(3), way(13, -5, 66) + j(), SHIN, 1.9, 60, rng.uniform(0, 360))
    p.long_bone(way(30, 20, 2) + j(3), way(20, -14, 50) + j(), "arm_ulna.l", 2.1, 48, rng.uniform(0, 360))
    p.long_bone(way(24, 4 - 8 * (k % 2), 54) + j(), way(3, -4, 112 + 22 * (k % 3 == 0)) + j(), (FEMUR, ARM, SHIN)[k % 3], 1.8, 58, rng.uniform(0, 360))
    if k % 2:
        curved(p, "ripcage_08", way(42, 2, 30), (rng.uniform(-30, 30), 20, 90 + rng.uniform(-30, 30)), 46, 1.7)
        curved(p, "shoulder_scapula.l", way(31, -8, 52), (rng.uniform(-40, 40), -25, rng.uniform(40, 130)), 60, 1.7)
    else:
        middle, ahead = way(35, 2, 48 + 7 * (k == 2)), unit((1, 0.25 * (k - 2), -0.12))
        frame = np.stack((np.cross(UP, ahead), -ahead, np.cross(ahead, np.cross(UP, ahead))))
        # A SKULL WITHOUT TEETH: at this size they cost more than they show.
        p.bones((SKULL,), 280, lambda c: middle + 1.75 * (c - MIDDLE) @ frame, size=1.75, pale=0.05)
    if k == 1:
        curved(p, "hip", way(40, 6, 12), (15, -65, 0), 130, 1.4)
    lowest = min(c[:, 2].min() for c in p.corners)
    p.lay(0, to=(0, 0, -lowest - 1.0))
    return p


def pyre(state):
    def made():
        parts = {}
        for k in range(BUNDLES):
            way = 60 * k + (0, 9, -7, 5, -10, 6)[k]
            if state == "gathered":
                far, tip, spun = FOOT, 0, 0
            else:
                far, tip, spun = (LOOSE if state == "loose" else APART_AT)[k]
            one = bundle(k)
            # IT LIES ON THE FLOOR, however far it is tipped.
            corners = turn(np.vstack(one.corners), (0, 1, 0), tip)
            parts[f"bones{k + 1}"] = (one, hinge(way, far, 0.0 if tip == 0 else -corners[:, 2].min() - 1.0), (0, tip, way + spun))
        return parts

    return made


PYRE = {"loose": (pyre("loose"), 1.0), "gathered": (pyre("gathered"), 1.0), "scattered": (pyre("scattered"), 0.0)}

__all__ = ["AHEAD", "BLOOM", "PYRE", "SARCOPHAGUS", "TOTEM"]
