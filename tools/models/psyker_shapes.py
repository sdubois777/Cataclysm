"""What stands in the Psyker's round room: Soul Anchor, Psychic Conduit and the stone pillar the player hides behind.

Lengths are centimetres, z is up, a thing's zero lies on the floor in its middle and its front looks toward +x. After the page of looks the
owner approved on 2026-12-23. A part that moves has its zero where it turns; its state says where that place is and how it is turned there.
"""

from __future__ import annotations

import numpy as np
from altar_shapes import NOWHERE, stake
from demon_parts import AHEAD, LEFT, UP, Block, Crack, Dark, Rock
from field import Ball, Tube, noise
from war_parts import smooth_way, turn, unit

MOST = 15000
#: The coordinator's limit of 2026-12-24 for the anchor: its five chains of real links are most of it.
MOST_ANCHOR = 20000


# the Soul Anchor -------------------------------------------------------------------------------------------------------------

#: The way of the stake from the floor to its head: thick, three metres high, BENT TWICE, below the split in it and under its head,
#: so that no part of it stands upright. The soul sits between the two bends, where its bars part.
WAY = np.array(((-26, 10, -6), (20, -9, 76), (-16, 5, 236), (12, 2, 273), (46, 8, 287)), float)
SOUL = np.array((-1.0, 0.0, 165.0))
#: Where the chains stand in the floor: a star, but no two alike.
STAR = ((8, 148), (71, 138), (146, 154), (214, 142), (291, 150))


def stake_at(z):
    """Where the stake's middle is at a height."""
    return np.array([np.interp(z, WAY[:, 2], WAY[:, k]) for k in (0, 1)] + [z])


class Forged:
    """A thick four-sided bar along a way, `wide` and `high` at each of its points, turned about itself by `twist` degrees from end to end."""

    def __init__(self, way, wide, high, twist=0.0):
        self.way, self.wide, self.high = np.asarray(way, float), np.asarray(wide, float) / 2, np.asarray(high, float) / 2
        ahead = unit(np.gradient(self.way, axis=0))
        side = unit(np.cross(ahead, LEFT + (0.02, 0, 0)))
        turns = np.radians(np.linspace(0, twist, len(ahead)))[:, None]
        self.side = np.cos(turns) * side + np.sin(turns) * np.cross(ahead, side)
        self.top = np.cross(ahead, self.side)

    def box(self):
        most = max(self.wide.max(), self.high.max()) * 1.2
        return self.way.min(0) - most, self.way.max(0) + most

    def __call__(self, p):
        out = np.full(p.shape[:-1], 1e3)
        for k in range(len(self.way) - 1):
            line = self.way[k + 1] - self.way[k]
            t = np.clip((p - self.way[k]) @ line / (line @ line), 0, 1)
            off = p - self.way[k] - t[..., None] * line
            wide, high = (one[k] + (one[k + 1] - one[k]) * t for one in (self.wide, self.high))
            side, top = (unit(one[k] + one[k + 1]) for one in (self.side, self.top))
            # NEARLY SQUARE, its four edges struck round; past an end it is as far as the end is.
            across = ((np.abs(off @ side) / wide) ** 5 + (np.abs(off @ top) / high) ** 5) ** 0.2
            past = np.abs(off @ unit(line))
            np.minimum(out, np.maximum((across - 1) * np.minimum(wide, high), past - 0.4), out=out)
        return out

    def struck(self, rock, many, seed):
        """HAMMER MARKS: shallow round dents a hand's breadth wide, one beside the other on all four sides."""
        rng = np.random.default_rng(seed)
        far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(self.way, axis=0), axis=1))))
        for n in range(many):
            s = (n + rng.uniform(0.1, 0.9)) / many * far[-1]
            at, side, top = (np.array([np.interp(s, far, one[:, k]) for k in range(3)]) for one in (self.way, self.side, self.top))
            wide, high = (np.interp(s, far, one) for one in (self.wide, self.high))
            face = int(rng.integers(4))
            out, half, along, reach = ((side, wide, top, high), (top, high, side, wide))[face % 2]
            out = unit(out) * (1 if face < 2 else -1)
            round_, deep = rng.uniform(8, 15), rng.uniform(0.7, 1.7)
            rock.field.cut(Ball(at + out * (half + round_ - deep) + along * reach * rng.uniform(-0.6, 0.6), (round_,) * 3), 0.5)


def shaft(p, low, high, wide, seed, most, marks, torn=None):
    """The stake from one height to another. `torn`: the height at which it snapped, and the side of the break that stays (1 above it, -1 below)."""
    heights = np.unique(np.concatenate((np.linspace(low, high, 9), [z for z in WAY[:, 2] if low < z < high])))
    way = np.array([stake_at(z) for z in heights])
    # A BEND is a short curve on its outer side: iron does not fold like paper.
    fine = smooth_way(way, 4 * len(way))
    s = np.linspace(0, 1, len(fine))
    thick = np.interp(s, np.linspace(0, 1, len(wide)), wide)
    bar = Forged(fine, thick, thick * 0.90, 24)
    rock = Rock(*(edge + off for edge, off in zip(bar.box(), (-6, 6), strict=True)), 1.05, seed)
    rock.add(bar)
    bar.struck(rock, marks, seed)
    if torn:
        z, keeps = torn
        # TORN IRON ends in long uneven teeth.
        edge = rock.points[..., 2] - z - 9 * noise(rock.points * (1, 1, 0.15), 7, 5) - 3 * noise(rock.points, 2.6, 6)
        rock.field.d = np.maximum(rock.field.d, -keeps * edge).astype(np.float32)
    p.stone(rock, most, rough=0.10, chips=3.0, ash=0.35, surface="iron", pale=0.22)


def mound(p, seed, most, high=26):
    """The floor where the stake was driven in: its slabs broken and thrown up round it."""
    rng = np.random.default_rng(seed)
    foot = stake_at(0) * 0.8
    rock = Rock((-96, -80, -8), (74, 86, 62), 1.8, seed)
    for k in range(7):
        a, r = 2 * np.pi * (k + rng.uniform(-0.3, 0.3)) / 7, rng.uniform(24, 38)
        block = Block(foot + (np.cos(a) * r, np.sin(a) * r, high * 0.35), (rng.uniform(30, 46), rng.uniform(28, 42), 17), UP, np.degrees(a), (0.9, 0.9), 5, seed * 10 + k, 0.14)
        block.normals = turn(block.normals, (-np.sin(a), np.cos(a), 0), -rng.uniform(18, 40))
        rock.add(block)
    p.stone(rock, most)


def bars(p, low, high, apart, twist, seed, gone=(), bent=None):
    """Four bars that part, wind round the soul and meet again: the stake split open.

    `bent` says of a bar how far it was forced aside (degrees), how many times farther out, and after how many of its seven points it is torn off."""
    rng = np.random.default_rng(seed)
    for k in range(4):
        points = []
        aside, farther, _ = (bent or {}).get(k, (0, 1, 7))
        for s in np.linspace(0, 1, 7):
            forced = np.sin(np.pi * s) ** 0.8
            # WHERE THE SOUL'S FACE IS, two bars stand beside it and none before it.
            a = np.radians(45 + 90 * k + twist * (s - 0.55) + rng.uniform(-5, 5) + aside * forced)
            out = 5.5 + apart * forced * farther
            points.append(stake_at(low + (high - low) * s) + out * np.array((np.cos(a), np.sin(a), 0)))
        points = np.array(points)
        if k in (bent or {}):
            points = points[: bent[k][2]]
        if k in gone:
            points = points[:4]
            points[-1] += unit(points[-1] - (*SOUL[:2], points[-1][2])) * 15
        p.iron(points, 7.0, 6.2, (np.cos(k), np.sin(k), 0.1), 1.3, 26, 0.5)


#: A link of its chains is so long between the middles of its ends' iron and so thick from its middle: outside it measures 17 cm, of iron 3.7 cm
#: thick. Smaller ones look like a rope from the game's camera.
LINK, IRON = 13.3, 1.85


def chained(p, points, sag=0.0):
    p.chain(points, LINK, IRON, bends=10, sag=sag, astride=True)


def anchor_iron(p, cracked):
    # CRACKED: the two bars before the soul were forced apart, one of them is torn off above, so that it lies open to the front.
    bars(p, 108, 232, 28, 60, 12, bent={0: (38, 2.1, 5), 3: (-40, 2.0, 7)} if cracked else None)
    # RINGS hold the parted bars together above and below, and one lies loose over the stake's foot.
    collar = stake_at(230)
    for at, axis, radius in ((stake_at(108), (-0.2, 0.08, 1), 15.5), (collar, (-0.12, 0.1, 1), 14)):
        p.hoop(at, axis, radius, 5, 8, 20)
    p.ring(stake_at(48) + (2, 0, 0), (0.55, -0.35, 1), 21, 3.0)
    # BRIGHT where a hammer struck: the stakes' heads and the great stake's two bends; and where the first link hangs at the collar.
    struck = [(stake_at(66), 34), (stake_at(250), 34)]
    for k, (a, far) in enumerate(STAR):
        a = np.radians(a)
        out = np.array((np.cos(a), np.sin(a), 0))
        side = np.array((-out[1], out[0], 0))
        # AN EYE stands out from the collar for each chain.
        root, foot = collar + out * 20.5 - (0, 0, 1.5), out * far + (0, 0, 15)
        p.ring(root, side, 5.6, 1.9)
        if k == 0 or (cracked and k == 4):
            # TORN after a third of its way: a short end hangs from the collar, the rest lies on the floor at its stake. One is torn from the start.
            chained(p, [root, root + out * 3 - (0, 0, 60 if k else 82)])
            to = side * (30 if k == 0 else -34)
            chained(p, [out * far + (0, 0, 11), out * far * 0.86 + to * 0.4 + (0, 0, 4), out * far * 0.62 + to * 1.4 + (0, 0, 4), out * far * 0.44 + to * 1.1 + (0, 0, 4)])
        else:
            # ONE IS PULLED TIGHT, the others hang, no two alike.
            chained(p, [root, foot], (0, 0, 17, 11, 23)[k])
        stake(p, foot[:2] + out[:2] * 3, out + (0, 0, 2.0), 20)
        struck += [(foot + out * 3 + (0, 0, 9), 10), (root, 9)]
    p.rubbed(*struck)


def soul(p, at=SOUL, burn=1.0):
    """What is held there: a face drawn long, two hollow eyes and a mouth that screams, and below it only a tail. It burns, and its hollows are dark."""
    at = np.asarray(at, float)
    around, rows = 22, 20
    rings, hot = [], []
    # THE FACE looks toward the front and up, as the game's camera sees it; turned aside by a few degrees.
    front = 0.12
    for s in np.linspace(0, 1, rows):
        r = 21.0 * np.sin(np.pi * min(s * 0.80 + 0.17, 1.0)) ** 1.2 * (1 - 0.22 * s)
        middle = at + (3.5 * np.sin(s * 6) + 5 * (1 - s) ** 2, 4 * np.cos(s * 5 + 1), 42 - 98 * s)
        a = np.arange(around) / around * 2 * np.pi
        bump = 1 + 0.12 * noise(np.stack((np.cos(a) * 3, np.sin(a) * 3, 0 * a + 5 * s), 1), 1.2, 7)
        off = (a - front + np.pi) % (2 * np.pi) - np.pi
        eyes = sum(np.exp(-(((off - side) / 0.27) ** 2) - ((s - 0.27 - 0.02 * side) / 0.055) ** 2) for side in (-0.52, 0.52))
        mouth = np.exp(-((off / 0.36) ** 2) - ((s - 0.49) / 0.095) ** 2)
        brow = 0.13 * np.exp(-(((np.abs(off) - 0.4) / 0.4) ** 2) - ((s - 0.18) / 0.04) ** 2) + 0.12 * np.exp(-((off / 0.13) ** 2) - ((s - 0.33) / 0.06) ** 2)
        hollow = np.clip(eyes + mouth, 0, 1)
        far = r * bump * (1 - 0.42 * hollow + brow)
        rings.append(middle + np.column_stack((np.cos(a) * far, np.sin(a) * far, 0 * a)))
        hot.append(np.clip(1.15 - 0.75 * s - 1.25 * hollow, 0.02, 1))
    first = len(p.faces)
    p.loft(np.array(rings)[::-1], "coal", "coal")
    # HOW HOT each corner is: the rings lie from below to above.
    hot, start = np.concatenate(hot[::-1]), p.count - rows * around
    for k in range(first, len(p.faces)):
        corner = np.asarray(p.faces[k]) - start
        known = (corner >= 0) & (corner < rows * around)
        p.colours[k][:, 3] = 1 - burn * np.where(known, hot[np.clip(corner, 0, rows * around - 1)], 0.3)


def stake_whole(p):
    """What is one piece of iron: the foot up to where it splits, and the head from where the bars meet again."""
    shaft(p, -6, 114, (27, 25, 23, 19), 62, 1000, 34)
    shaft(p, 226, 287, (17, 17, 14, 11, 6), 63, 600, 15)


def anchor_whole():
    p = Dark(601)
    mound(p, 61, 900)
    stake_whole(p)
    anchor_iron(p, False)
    soul(p)
    p.drop_unseen()
    return {"whole": (p, NOWHERE, NOWHERE)}


def anchor_cracked():
    p = Dark(601)
    mound(p, 61, 900)
    stake_whole(p)
    anchor_iron(p, True)
    soul(p)
    p.drop_unseen()
    return {"cracked": (p, NOWHERE, NOWHERE)}


def anchor_broken():
    """Snapped above its foot: the stump stands to the knee, the upper part lies beside it with its bars sprung open, empty."""
    p = Dark(603)
    mound(p, 61, 900)
    shaft(p, -6, 74, (27, 26, 25), 62, 700, 20, torn=(50, -1))
    first = p.piece()
    shaft(p, 226, 287, (17, 17, 14, 11, 6), 63, 600, 15)
    shaft(p, 40, 114, (25, 23, 19), 64, 600, 18, torn=(58, 1))
    bars(p, 108, 232, 30, 60, 12, (1, 3))
    p.hoop(stake_at(230), (-0.12, 0.1, 1), 14, 5, 8, 20)
    p.hoop(stake_at(108), (-0.2, 0.08, 1), 15.5, 5, 8, 20)
    p.lay(first, LEFT, 84)
    p.lay(first, UP, 38)
    p.lay(first, to=(-66, 26, 0))
    p.on_floor(first, 2)
    p.ring((34, -44, 4), (0.1, 0.2, 1), 20, 3.0)
    for a, far in STAR:
        a = np.radians(a)
        out, side = np.array((np.cos(a), np.sin(a), 0)), np.array((-np.sin(a), np.cos(a), 0)) * p.rng.uniform(-26, 26)
        stake(p, (out * (far + 4))[:2], out * 1.3 + (0, 0, 1.5), 18)
        chained(p, [out * far + (0, 0, 9), out * far * 0.82 + side + (0, 0, 4), out * far * 0.62 + side * 1.6 + (0, 0, 4), out * far * 0.42 + side * 1.2 + (0, 0, 4)])
    p.rubbed(*[(np.array((np.cos(np.radians(a)), np.sin(np.radians(a)), 0)) * (far + 6) + (0, 0, 20), 10) for a, far in STAR], (stake_at(50), 16))
    p.drop_unseen()
    return {"broken": (p, NOWHERE, NOWHERE)}


ANCHOR = {"whole": (anchor_whole, 1.0), "cracked": (anchor_cracked, 0.6), "broken": (anchor_broken, 0.0)}


# the Psychic Conduit ---------------------------------------------------------------------------------------------------------

#: Of each horn: where it comes out (degrees, how far), how high and thick it is, how far its tip bends in and how much it wanders to the sides. The second is
#: thicker and more crooked than the others.
HORNS = ((95, 70, 300, 22, 62, 7), (212, 76, 246, 37, 74, 17), (333, 67, 274, 20, 54, 6))
EMBER = np.array((3.0, -4.0, 178.0))


def horn_way(k):
    """The line in the middle of a horn from under the floor to its tip, and how thick it is there."""
    _, _, high, thick, bend, wander = HORNS[k]
    s = np.linspace(0, 1, 17)
    side = wander * (np.sin(4 * s + k) + 0.5 * np.sin(11 * s + 2 * k) * (1 - s))
    knee = 0.8 * wander * np.exp(-(((s - 0.52) / 0.10) ** 2))
    way = np.stack((40 * np.sin(np.pi * s**0.85) - bend * s**2.6 + knee, side, -26 + (high + 26) * (s - 0.10 * s**3) / 0.9), 1)
    return s, way, thick * (1 - s) ** 0.66 * (1 + 0.28 * np.exp(-s * 9)) + 1.1


def grooved(rock, k, way, wide, high):
    """Grooves that run up along a horn and wind a little: some deep, some shallow, and none all the way."""
    x, y, z = (rock.points[..., i] for i in range(3))
    middle = [np.interp(z, way[:, 2], way[:, i]) for i in (0, 1)]
    around = np.arctan2(y - middle[1], x - middle[0]) + 0.0035 * z + 0.16 * noise(rock.points, 40, 71 + k)
    thick = np.interp(z, way[:, 2], wide)
    rng = np.random.default_rng(655 + k)
    for start in np.arange(0, 2 * np.pi, 0.62) + rng.uniform(-0.17, 0.17, 11)[: len(np.arange(0, 2 * np.pi, 0.62))]:
        off = np.abs((around - start + np.pi) % (2 * np.pi) - np.pi) * thick
        low, top, deep = rng.uniform(-0.2, 0.35) * high, rng.uniform(0.55, 1.0) * high, rng.uniform(0.08, 0.17)
        ends = np.clip((z - low) / 26, 0, 1) * np.clip((top - z) / 40, 0, 1)
        cut = deep * thick * ends * np.exp(-((off / (0.10 * thick + 0.9)) ** 2))
        rock.field.d = (rock.field.d + cut).astype(np.float32)


def horn(k):
    """A curved, three-edged horn of black stone, grooved along its length and chipped, cracks in it from the foot up; the ember lights its inner side.

    Its zero is where it comes out of the floor; it leans toward -x of its own."""
    a, far, high, thick, bend, wander = HORNS[k]
    rng = np.random.default_rng(640 + k)
    s, way, wide = horn_way(k)
    room = 1.75 * thick + wander
    rock = Rock((min(way[:, 0].min(), 0) - room, -room, -34), (way[:, 0].max() + room, room, high + 12), 1.8, 64 + k)
    rock.field.add(Tube(way, wide * 0.93), 0.3)
    # THREE EDGES run up it and wind a little: they catch the light where a round horn would look like a hose.
    for edge in (15, 128, 236):
        b = np.radians(edge + 70 * s + 25 * k)
        rock.field.add(Tube(way + (wide * 0.72)[:, None] * np.stack((np.cos(b), np.sin(b), 0 * b), 1), wide * 0.36 + 0.4), 2.2)
    grooved(rock, k, way, wide, high)
    # THE LINES OF GROWTH across it are few and shallow: rings all the way up would make a worm of it.
    x, y, z = (rock.points[..., i] for i in range(3))
    level, up = z + 0.22 * x + 0.10 * y + 5 * noise(rock.points, 24, 66 + k), 34.0
    while up < high * 0.86:
        deep = min(rng.uniform(0.5, 1.9), 0.13 * thick * (1 - up / high) ** 0.66) * np.clip(0.4 + 1.3 * noise(rock.points, 30, 67 + k), 0, 1)
        rock.field.d = (rock.field.d + deep * np.exp(-(((level - up) / 1.8) ** 2))).astype(np.float32)
        up += rng.uniform(18, 44)
    # CHIPS struck off its edges.
    for _ in range(6):
        at, b = rng.uniform(0.14, 0.72), rng.uniform(0, 2 * np.pi)
        middle = np.array([np.interp(at, s, way[:, i]) for i in range(3)])
        size = np.interp(at, s, wide) * rng.uniform(0.6, 0.95)
        out = np.array((np.cos(b), np.sin(b), 0.0))
        notch = Block(middle + out * (np.interp(at, s, wide) * 1.02 + 0.52 * size), (size, 1.6 * size, 3.2 * size), (-out[1], out[0], 0), rng.uniform(-24, 24), (0.35, 0.8), 6, 720 + 10 * k + _, 0.2)
        rock.field.d = np.maximum(rock.field.d, -notch(rock.points)).astype(np.float32)
    # NARROW CRACKS from the foot up, brightest below.
    for turned_, wide_, reach in ((25, 3.4, 0.46), (92, 3.0, 0.33), (150, 3.2, 0.40)):
        b = np.radians(turned_ + 24 * k + rng.uniform(-9, 9))
        rock.crack(Crack(way[1] + (0, 0, 8), (np.cos(b), np.sin(b), rng.uniform(-0.12, 0.12)), wide_, reach * high, 9, 65 + 3 * k + turned_, 6, 1.3))
    p = Dark(650 + k)
    p.sunk = False
    foot = np.array((np.cos(np.radians(a)) * far, np.sin(np.radians(a)) * far, 0))
    p.stone(rock, 3000 if k != 1 else 3400, rough=0.7, ash=0.45, shone=((turn(EMBER - foot, UP, -a), 125, 0.85),))
    return p


def two_turns(first, one, second, other):
    """Turned about `first` by `one` degrees and then about `second`: as one axis and one angle."""
    m = turn(turn(np.eye(3), np.asarray(first, float), one), np.asarray(second, float), other).T
    angle = np.arccos(np.clip((np.trace(m) - 1) / 2, -1, 1))
    axis = np.array((m[2, 1] - m[1, 2], m[0, 2] - m[2, 0], m[1, 0] - m[0, 1]))
    return (UP, 0.0) if np.linalg.norm(axis) < 1e-6 else (axis / np.linalg.norm(axis), float(np.degrees(angle)))


def broken_floor():
    """The floor where the horns came out: slabs of 20 to 40 cm round each, their inner edges pushed up, and crumbs of stone between them."""
    p = Dark(670)
    for k, (a, far, _, thick, *_) in enumerate(HORNS):
        rng = np.random.default_rng(671 + k)
        foot = np.array((np.cos(np.radians(a)) * far, np.sin(np.radians(a)) * far, 0.0))
        round_, count = 1.2 * thick, 7 if thick > 30 else 6
        rock = Rock(foot - (round_ + 62, round_ + 62, 10), foot + (round_ + 62, round_ + 62, 44), 1.9, 672 + k)
        for j in range(count):
            b = 2 * np.pi * (j + rng.uniform(-0.18, 0.18)) / count + 0.4 * k
            out = np.array((np.cos(b), np.sin(b), 0.0))
            long, broad, up = rng.uniform(26, 41), min(rng.uniform(26, 40), 1.95 * np.pi * (round_ + 14) / count), rng.uniform(17, 41)
            axis, degrees = two_turns(UP, np.degrees(b) + rng.uniform(-16, 16), np.array((-out[1], out[0], 0.0)), up)
            middle = foot + out * (round_ + 0.42 * long * np.cos(np.radians(up)) + rng.uniform(0, 5)) + UP * (0.5 * long * np.sin(np.radians(up)) - 1.5)
            rock.add(Block(middle, (long, broad, rng.uniform(5, 6.5)), axis, degrees, (0.99, 0.97), 3, 680 + 10 * k + j, 0.07), soft=0.0)
        for j in range(9):
            b, away = rng.uniform(0, 2 * np.pi), round_ + rng.uniform(6, 56)
            rock.add(Block(foot + (np.cos(b) * away, np.sin(b) * away, 1.5), rng.uniform(5, 11, 3), rng.normal(size=3), rng.uniform(0, 90), (0.9, 0.9), 4, 760 + 20 * k + j, 0.2), soft=0.3)
        p.stone(rock, 1500, rough=0.12, chips=6, pale=0.12)
        # THE EARTH UNDER THE FLOOR shows between the slabs: dark, with a ragged edge.
        many = 22
        b = np.linspace(0, 2 * np.pi, many, endpoint=False)
        rim = round_ + 22 + rng.uniform(-7, 9, many)
        flat = np.vstack((foot + UP * 0.9, foot + np.column_stack((np.cos(b) * rim, np.sin(b) * rim, np.full(many, 0.4)))))
        faces = [(0, 1 + j, 1 + (j + 1) % many) for j in range(many)]
        low, tall = p.strip("stone")
        spot = np.column_stack((flat[:, 0] / 200, low + tall / 200 * (0.5 + 0.45 * (flat[:, 1] - foot[1]) / rim.max())))
        p.add(flat, faces, [spot[list(f)] for f in faces], shade=np.append(0.0, np.full(many, 0.16)))
    return p


def ember():
    """The one ember that hangs between the three horns: a cracked coal as large as a head and splinters that keep near it."""
    p = Dark(660)
    p.coal((0, 0, 0), 17, 1.0)
    for at, size in (((17, 6, 12), 5), ((-14, -13, -8), 6), ((4, -18, 15), 3.5), ((-9, 15, 20), 4), ((8, 11, -21), 4.5), ((-3, -4, -34), 3)):
        p.coal(at, size, 0.75)
    return p


def conduit(up=1.0, fall=0.0, burning=True):
    """`up` is how far the horns have come out of the floor, `fall` how far they have fallen outward, in degrees."""
    def made():
        parts = {"floor": (broken_floor(), NOWHERE, NOWHERE)}
        for k, (a, far, high, *_) in enumerate(HORNS):
            at = np.array((np.cos(np.radians(a)) * far, np.sin(np.radians(a)) * far, -(1 - up) * (high + 12)))
            # TURNED ABOUT ITS OWN FOOT: first outward, then to its place in the ring.
            parts[f"horn{k + 1}"] = (horn(k), at + (0, 0, 20 if fall else 0), (0.0, fall * (1, 0.96, 0.95)[k], a + (9, -14, 11)[k] * (fall > 0)))
        if burning:
            parts["ember"] = (ember(), EMBER * (1, 1, up), NOWHERE)
        return parts

    return made


CONDUIT = {"rising": (conduit(0.45), 1.0), "whole": (conduit(), 1.0), "fallen": (conduit(1.0, 88.0, False), 0.0)}


# the stone pillar ------------------------------------------------------------------------------------------------------------


def pillar_stone(seed=9):
    """Round, dark rock, two metres across and four high: drums that stand on each other, none quite true."""
    rock = Rock((-112, -112, -6), (112, 112, 412), 2.7, seed)
    rng = np.random.default_rng(seed)
    x, y, z = (rock.points[..., k] for k in range(3))
    ends = (-6, 58, 131, 214, 289, 346, 402)
    for k, (a, b) in enumerate(zip(ends[:-1], ends[1:], strict=True)):
        off, lean, wide = rng.uniform(-2.5, 2.5, 2), rng.uniform(-0.012, 0.012, 2), 97 + rng.uniform(-3, 1)
        round_ = np.hypot(x - off[0] - lean[0] * (z - a), y - off[1] - lean[1] * (z - a)) - wide
        side = np.maximum(round_, np.maximum(a - z, z - b))
        # THE SHARP EDGES of a drum are broken off, more at some places than at others.
        edge = (round_ + np.maximum(a - z, z - b)) / 1.414 + 3.6 + 3.0 * noise(rock.points, 34, seed + k)
        rock.field.d = np.minimum(rock.field.d, np.maximum(side, edge)).astype(np.float32)
    return rock


#: The sheets that break it: one takes a third away, two more leave only a core.
def pillar_breaks():
    return (Crack((34, 18, 210), (1, 0.45, 0.10), 1, 400, 1, 91, 26, 2.6), Crack((-34, 26, 200), (-0.72, 1, -0.06), 1, 400, 1, 92, 24, 2.6), Crack((-22, -40, 190), (-0.35, -1, 0.12), 1, 400, 1, 93, 22, 2.6))


def lumps(p, places, seed):
    """What has fallen off it: large pieces at its foot."""
    for k, (at, size, about, degrees, most) in enumerate(places):
        rock = Rock(np.array(at) - max(size) * 0.75, np.array(at) + max(size) * 0.75, 1.9, seed + k)
        rock.add(Block(at, size, about, degrees, (0.8, 0.85), 7, seed * 3 + k, 0.17))
        first = p.piece()
        p.sunk = False
        p.stone(rock, most)
        p.on_floor(first, 5)


def pillar_state(taken, most):
    def made():
        p, rock = Dark(700), pillar_stone()
        cuts = pillar_breaks()[:taken]
        if cuts:
            # WHERE ONLY A CORE IS LEFT it is cracked, and hangs together by little.
            rock = rock.piece(*((c, -1) for c in cuts))
            if taken > 1:
                rock.crack(Crack((-4, 0, 150), (0.3, 0.25, 1), 5, 110, 16, 94, 12), Crack((-6, -4, 272), (-0.4, 0.2, 1), 4.5, 110, 14, 95, 12))
        p.stone(rock, most, chips=13, heat=0.0)
        if taken == 1:
            lumps(p, (((118, 40, 24), (74, 56, 44), UP, 25, 260), ((96, 92, 16), (44, 40, 32), LEFT, 30, 160), ((128, -26, 14), (40, 34, 26), AHEAD, 40, 130)), 710)
        elif taken > 1:
            lumps(p, (((118, 40, 24), (74, 56, 44), UP, 25, 230), ((-60, 112, 26), (80, 58, 46), UP, -20, 230), ((-34, -118, 22), (70, 52, 42), UP, 12, 230), ((96, 92, 16), (44, 40, 32), LEFT, 30, 130), ((-116, 40, 15), (42, 38, 30), AHEAD, 50, 130)), 720)
        return {("whole", "worn", "core")[min(taken, 2)]: (p, NOWHERE, NOWHERE)}

    return made


def pillar_rubble():
    """Only rubble, knee-high: nobody can hide behind it, and that must be seen at once."""
    p, rock = Dark(730), pillar_stone()
    p.stone(rock.piece((Crack((0, 0, 20), (0.12, -0.05, 1), 1, 400, 1, 96, 14, 2.2), -1)), 900, chips=13)
    lumps(p, (((-8, 10, 30), (92, 74, 40), UP, 15, 330), ((112, 34, 20), (84, 62, 40), UP, 28, 330), ((-104, 58, 20), (76, 70, 38), UP, -24, 330), ((-58, -104, 20), (88, 58, 40), UP, 9, 330), ((66, -104, 18), (62, 54, 36), UP, 47, 280), ((42, 118, 15), (50, 46, 32), UP, 70, 220)), 740)
    return {"rubble": (p, NOWHERE, NOWHERE)}


PILLAR = {"whole": (pillar_state(0, 3000), 0.0), "one block": (pillar_state(1, 3000), 0.0), "two blocks": (pillar_state(3, 3000), 0.0), "rubble": (pillar_rubble, 0.0)}
