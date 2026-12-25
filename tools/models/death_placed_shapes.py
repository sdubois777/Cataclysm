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
from grave_parts import MIDDLE, NOWHERE, SKULL, Grave, curved, shared
from placed_parts import burst_floor, hung, limb, ragged, rows_and_columns, sheet, strap, wrapped
from war_parts import turn, unit

FEMUR, SHIN, ARM = "leg_femur.l", "leg_tibula.l", "arm_humerus.l"


class Dead(Grave):
    def bones(self, *what, **known):
        """No edge of a bone is sharp: with so few sides it would look cut with a knife."""
        first = len(self.faces)
        made = super().bones(*what, **known)
        self.round.update(range(first, len(self.faces)))
        return made

    def split_skull(self, at, looks, up, size, most, across):
        """A skull that lost a part of its cap to a blow: what lies beyond the plane `across` (which way, how far from its middle) is gone, its rim jagged.
        One looks into it, so it has an inner side."""
        first = len(self.faces)
        self.skull(at, looks, up, size, most)
        corners, way, far = np.vstack(self.corners), unit(across[0]), across[1]
        beyond = (corners - at) @ way + 2.2 * noise(corners, 5, 3) > far * size
        gone = [k for k in range(first, len(self.faces)) if beyond[list(self.faces[k])].any()]
        for k in reversed(gone):
            del self.faces[k], self.places[k], self.colours[k]
        kept = range(first, len(self.faces))
        mine = np.unique(np.concatenate([np.array(self.faces[k]) for k in kept]))
        new = dict(zip(mine.tolist(), range(len(mine)), strict=True))
        inside = [k for k in kept if ((corners[list(self.faces[k])].mean(0) - at) @ way > -0.55 * far * size)]
        faces, places = [tuple(new[j] for j in self.faces[k])[::-1] for k in inside], [self.places[k][::-1] for k in inside]
        self.add(np.asarray(at, float) + 0.94 * (corners[mine] - at), faces, places, shade=np.full(len(mine), 0.10))
        # UNREAL DROPS A CORNER THAT NO FACE USES, and its import refuses such a file.
        used, renamed = np.unique(np.concatenate([np.array(f) for f in self.faces]), return_inverse=True)
        ends = np.cumsum([len(f) for f in self.faces])
        self.faces = [tuple(one.tolist()) for one in np.split(renamed, ends[:-1])]
        self.corners, self.count = [np.vstack(self.corners)[used]], len(used)
        self.round = {k for k in self.round if k < len(self.faces)} | set(range(first, len(self.faces)))

    def nail(self, at, out, long=6.0):
        out = unit(out)
        self.turned(np.asarray(at, float) - out * 2, out, [(0, 0.7), (long, 0.7), (long, 1.9), (long + 1.0, 1.7)], "iron", 6, 0.05)

    def hand(self, wrist, points, most=230, size=1.5, about=0.0):
        """A dead hand whose fingers point along `points`, its wrist at `wrist`."""
        names = ("hand_center.l", *(f"{one}.{finger}.l" for finger in ("thumb", "index", "middle", "ring", "little") for one in ("metacarpal", "proximal", "middle", "distal") if f"{one}.{finger}.l" in shared()))
        root, tip = shared()["hand_center.l"][2], shared()["distal.middle.l"][0].mean(0)
        own, way = unit(tip - root), unit(points)
        one = unit(np.cross(own, AHEAD))
        side = turn(unit(np.cross(way, (0.9, 0.2, 0.3))), way, about)
        old, new = np.stack((own, one, np.cross(own, one))), np.stack((way, side, np.cross(way, side)))
        self.bones(names, most, lambda c: np.asarray(wrist, float) + size * (c - root) @ old.T @ new, size=size)


# the Grim Totem ------------------------------------------------------------------------------------------------------------

#: Where the lantern hangs, and where it lies when the totem was dispelled.
HOOK, FALLEN = (8.0, 84.0, 193.0), (38.0, 92.0, 15.0)


@functools.cache
def post():
    p = Dead(41)
    # IT LEANS AND TURNS as it grew, and split at the top under the rain.
    p.trunk([(0, -6, -12), (7, 15, 46), (-7, 25, 100), (6, 0, 160), (2, -12, 206)], (17, 14.5, 12.5, 11.5, 10), 12, 12, 3)
    p.trunk([(2, -15, 196), (5, -26, 228), (-2, -31, 262)], (7.5, 5.5, 2.2), 7, 12, 5)
    p.trunk([(1, -7, 196), (-3, 4, 222), (2, 8, 243)], (7.0, 4.8, 2.0), 7, 12, 8)
    # THE LONG ARM holds the lantern, the short one a torn cloth.
    p.trunk([(2, 0, 164), (5, 24, 192), (3, 54, 211), (8, 87, 205)], (8.5, 7, 5.5, 3.4), 8, 13, 7)
    p.trunk([(-3, 12, 128), (-8, -22, 154), (-3, -56, 150)], (8, 6.5, 4.0), 8, 13, 11)
    # THE SKULLS, each at its own height and its own slant, their faces turned up to who comes: one with its jaw hanging, one without, one split.
    p.skull((19, -17, 214), (1, -0.32, 0.72), up=(-0.55, 0.45, 0.85), size=1.75, most=620, jaw=26)
    p.nail((25, -15, 229), (0.7, 0.1, 0.6))
    p.skull((20, 14, 158), (1, 0.50, 0.95), up=(-0.8, -0.55, 0.65), size=1.5, most=420, pale=-0.04)
    p.nail((21, 11, 171), (0.4, -0.1, 0.9))
    p.split_skull(np.array((16, 32, 106.0)), (0.95, 0.15, 0.55), (-0.45, 0.35, 0.85), 1.5, 440, ((-0.25, -0.75, 0.62), 2.6))
    # WHAT HANGS on cords from the long arm: three ribs and a hand.
    p.rope([(4, 40, 203), (6, 41, 186), (6, 40, 171)], 0.7, 5, every=12, surface="linen")
    for k, z in enumerate((168, 159, 151)):
        curved(p, f"ripcage_{(8, 10, 12)[k]:02d}", (7, 41 + k, z), (8 * k - 6, 12 - 9 * k, 60 + 25 * k), 40, 1.35 - 0.1 * k)
    p.rope([(4, 60, 208), (6, 61, 192), (6, 60, 180)], 0.7, 5, every=12, surface="linen")
    p.hand((6, 60, 181), (0.10, 0.05, -1), 210, 1.45, 70)
    wrapped(p, (3, -12, 199), (0.05, -0.20, 1), 11.0, 9, turns=2)
    # ONE HEAVY TORN CLOTH on the short arm.
    columns = 28
    y = np.linspace(-14, -54, columns)
    top = np.column_stack((np.interp(y, (-54, -14), (-3, -4)), y, np.interp(y, (-54, -26, -14), (149, 151, 146))))
    tears = ((15, 0.52),)
    cloth = hung(top, 100 * ragged(columns, 6, 0.22, ((0.78, 0.34, 0.25), (0.05, 0.22, 0.2))), 1.5, 40, seed=3, tears=tears, waves=4)
    sheet(p, cloth, "linen", (4, 3), tears)
    # THE CHAIN'S LAST LINKS stay on the arm when the lantern falls.
    p.ring((8, 84, 205), (0.2, 1, 0), 5.2, 0.9, surface="iron")
    p.chain([(8, 84, 201), (8, 84, 192)], 7.0, 0.8)
    burst_floor(p, 62, 4, 3, 15, hole=9.0)
    curved(p, "ripcage_08", (52, 20, 4), (78, 10, 40), 44, 1.4)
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
HINGE, LYING = (15.0, 47.0), (24.0, 17.0)
#: The five petals, no two alike: how long and how wide each is, which way it looks, how far it is open when the flower is open, how far when it lies flat.
PETALS = ((98, 28, 8, 58, 98), (74, 21, 77, 44, 94), (88, 25, 151, 63, 101), (66, 19, 222, 40, 96), (92, 24, 290, 54, 99))
#: Which petals a damaged flower has lost: they lie on the floor (which way, how far from the middle, how turned).
LOST = {0: (12, 76, 40), 3: (228, 84, -60)}
#: The bones of a real back, from the loins up to the neck, that a petal's keel is made of.
BACKBONE = ("spine_lumbar_l2", "spine_lumbar_l1", "spine_thoracic_t12", "spine_thoracic_10", "spine_thoracic_8", "spine_thoracic_6", "spine_thoracic_4", "spine_cervical_c7", "spine_cervical_c5")


@functools.cache
def petal(k):
    """One petal is half a rib cage: a backbone of real vertebrae, single round ribs that come round inward like fingers, and dried skin left beside the bone.

    It stands on its zero and looks inward, toward -x."""
    long, wide, *_ = PETALS[k]
    p = Dead(50 + k)
    rng = np.random.default_rng(510 + k)
    # IT BENDS outward at its foot and inward toward its tip.
    angle = np.radians(np.interp(np.linspace(0, 1, 60), (0, 0.35, 1), (38, 4, -50 - 3 * k)))
    way = np.cumsum(np.column_stack((np.sin(angle), 0 * angle, np.cos(angle))) * long / 60, axis=0)

    def on_keel(s):
        """The place at the share `s` of its length, which way it runs on there, and which way is outward."""
        at = np.array([np.interp(s, np.linspace(0, 1, 60), way[:, j]) for j in range(3)])
        lean = np.interp(s, np.linspace(0, 1, 60), angle)
        return at, np.array((np.sin(lean), 0, np.cos(lean))), np.array((np.cos(lean), 0, -np.sin(lean)))

    # THE BACKBONE, larger at its foot. Its spines look outward.
    many = 7 if long > 80 else 6
    for j, s in enumerate(np.linspace(0.05, 0.93, many)):
        at, ahead, out = on_keel(s)
        name = BACKBONE[round(j * (len(BACKBONE) - 1) / (many - 1))]
        corners = shared()[name][0]
        middle, size = corners.mean(0), long / many / np.ptp(corners[:, 2]) * 0.98
        thick = min(size, 1.75) * rng.uniform(0.95, 1.08)
        frame = np.stack((np.cross(out, ahead), out, ahead))
        turned = turn(frame, ahead, rng.uniform(-9, 9))
        p.bones((name,), 58, lambda c, at=at, middle=middle, size=size, thick=thick, turned=turned: at + ((c - middle) * (thick, thick, size)) @ turned, size=1.5)
    # THE RIBS: each of its own length, with gaps between them, and one or two broken off.
    ribs = 5 if long > 80 else 4
    gone = set(rng.choice(2 * ribs, 2, replace=False).tolist())

    def on_rib(s, side, degrees, half, climbs):
        at, ahead, out = on_keel(s)
        a = np.radians(degrees)
        return at + side * half * np.sin(a) * LEFT + out * half * (0.34 * np.sin(1.4 * a) - 0.98 * (1 - np.cos(a))) + ahead * half * climbs * (a / 2) ** 1.2

    for j in range(ribs):
        s = 0.15 + 0.68 * j / (ribs - 1)
        for n, side in enumerate((-1, 1)):
            half = wide * np.interp(s, (0.1, 0.4, 0.62, 0.9), (0.74, 1.0, 0.92, 0.52)) * rng.uniform(0.84, 1.10)
            ends = rng.uniform(34, 52) if 2 * j + n in gone else rng.uniform(98, 132)
            climbs, at = rng.uniform(0.30, 0.62), s + rng.uniform(-0.018, 0.018)
            path = [on_rib(at, side, d, half, climbs) for d in np.linspace(3, ends, 5)]
            thick = half * 0.085
            long_way = np.linalg.norm(np.diff(path, axis=0), axis=1).sum()
            limb(p, path, (thick * 1.15, thick, thick * 0.95, thick * 0.80), "bone", every=long_way / (2.01 if ends < 60 else 4.01), squash=0.80, up=(1, 0, 0.2), soft=0.10, seed=10 * k + j, blunt=0.6, many=5)
    # DRIED SKIN hangs only beside the backbone, torn off at a different width everywhere, with two places where nothing is left.
    s = np.linspace(0.10, 0.90, 10)
    for side in (-1, 1):
        reach = np.clip(26 + 24 * noise(np.column_stack((s * long, 0 * s + 40 * side, 0 * s + 90 * k)), 13, 5) + rng.uniform(-7, 7, 10), 3, 46)
        reach[rng.integers(2, 8)] = 2.0
        rows = np.array([[on_rib(one, side, 2 + (far - 2) * share, wide * np.interp(one, (0.1, 0.4, 0.62, 0.9), (0.74, 1.0, 0.92, 0.52)) * 0.97, 0.45) for share in (0, 0.55, 1)] for one, far in zip(s, reach, strict=True)])
        flat = np.stack((np.broadcast_to((s * long)[:, None], rows.shape[:2]), side * reach[:, None] * np.array((0, 0.55, 1)) * wide / 57), -1) + rng.uniform(0, 60, 2)
        out = np.array([on_keel(one)[2] for one in s])
        for off, outer in ((0.35, True), (-0.35, False)):
            first = len(p.faces)
            rows_and_columns(p, rows + off * out[:, None] * np.array((1, 1, 0))[None, :, None], flat, "hide", shade=np.full(rows.shape[:2], 0.62 if outer else 0.40))
            corners = np.vstack(p.corners)
            a, b, c = (corners[j] for j in p.faces[first + 8][:3])
            if (np.cross(b - a, c - a) @ out[4] > 0) != outer:
                turned_round(p, first)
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
    p.skull(NOWHERE, (0.72, 0.05, 0.70), up=(-0.7, 0, 0.7), size=1.6, most=400, jaw=14)
    return p


def in_bone(p):
    """A trunk is wound out of the wood's picture: here it wears the bone's."""
    wood, bone = (p.strips[name][0] for name in ("wood", "bone"))
    for places in p.places:
        places[:, 1] = bone + 0.004 + (places[:, 1] - wood - 0.004) * 0.9


def claws(p, high):
    """Roots like the fingers of a hand: two bones each, bent at a knuckle, that hold on to the earth."""
    for k in range(4):
        a = np.radians(90 * k + (12, 34, -9, 21)[k])
        out, far = np.array((np.cos(a), np.sin(a), 0)), 50 + (4, 14, 0, 17)[k]
        knuckle = out * far * 0.62 + (0, 0, high * (0.80 + 0.1 * (k % 2)))
        p.long_bone(out * 5 + (0, 0, high), knuckle, ARM, 1.25, 66, 40 * k)
        p.long_bone(knuckle, out * far + (0, 0, -8), "arm_radius.l", 2.0, 60, 70 * k)


@functools.cache
def stalk():
    """A stem of bone wound out of several, and its roots."""
    p = Dead(45)
    p.trunk([(0, 0, -6), (3, 1, 16), (-2, 2, 33), (0, 0, 46)], (13, 9.5, 11, 18), 12, 6.5, 5, None, 0.16, 0.35)
    in_bone(p)
    # WHAT SHINES in the cup, round the skull and under it: it is seen between the ribs only once they open.
    first = len(p.faces)
    p.turned((0, 0, 36), UP, [(0, 12), (6, 15), (10, 14.5), (13, 9), (14, 3)], "pale", 12, 0.16)
    corners = np.vstack(p.corners)
    for k in range(first, len(p.faces)):
        # BRIGHTEST DEEP IN THE MIDDLE, so that its rim does not end like a lamp's.
        out = np.linalg.norm(corners[list(p.faces[k])][:, :2], axis=1)
        p.colours[k][:, 3] = np.interp(out, (3, 15), (0.25, 0.94))
    claws(p, 27)
    burst_floor(p, 60, 15, 3, 12)
    return p


@functools.cache
def stump():
    """What is left in the middle once the flower lies flat: the roots, and splinters where the stem broke off."""
    p = Dead(46)
    p.trunk([(0, 0, -6), (2, 1, 9)], (13, 10), 12, 6.5, 5, "bone", 0.22)
    in_bone(p)
    claws(p, 15)
    burst_floor(p, 60, 15, 3, 9)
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
            parts["heart"] = (heart(), (0, 0, 64), NOWHERE)
        for k, (*_, way, opened, lies) in enumerate(PETALS):
            one = petal(k)
            if state in ("torn", "flat") and k in LOST:
                # WHAT WAS TORN OFF stays where it fell.
                a, far, spun = LOST[k]
                parts[f"petal{k + 1}"] = (one, hinge(a, far, 15), (0, 97, a + spun))
            elif flat:
                parts[f"petal{k + 1}"] = (one, hinge(way, *LYING), (0, lies, way))
            else:
                parts[f"petal{k + 1}"] = (one, hinge(way, *HINGE), (0, {"closed": -2}.get(state, opened + (12 if state == "torn" else 0)), way))
        return parts

    return made


BLOOM = {"closed": (bloom("closed"), 0.0), "open": (bloom("open"), 1.0), "torn": (bloom("torn"), 0.6), "flat": (bloom("flat"), 0.0)}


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
    p.long_bone(way(48, -13, 1) + j(3), way(8, 4, 95) + j(), FEMUR, 2.1, 64, rng.uniform(0, 360))
    p.long_bone(way(43, 13, 1) + j(3), way(12, -5, 86) + j(), SHIN, 2.1, 60, rng.uniform(0, 360))
    p.long_bone(way(30, 20, 2) + j(3), way(20, -14, 50) + j(), "arm_ulna.l", 2.1, 48, rng.uniform(0, 360))
    p.long_bone(way(20, 4 - 8 * (k % 2), 74) + j(), way(2, -3, 148 + 32 * (k % 3 == 0)) + j(), (FEMUR, FEMUR, SHIN)[k % 3], 2.1, 58, rng.uniform(0, 360))
    if k % 2:
        curved(p, "ripcage_08", way(42, 2, 30), (rng.uniform(-30, 30), 20, 90 + rng.uniform(-30, 30)), 46, 1.7)
        curved(p, "shoulder_scapula.l", way(25, -8, 84), (rng.uniform(-40, 40), -25, rng.uniform(40, 130)), 60, 1.7)
    else:
        middle, ahead = way(*((35, 2, 46), (23, 2, 112), (30, 2, 78))[k // 2]), unit((1, 0.25 * (k - 2), 0.30))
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
