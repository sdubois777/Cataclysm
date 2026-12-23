"""The supply wagon of War's dungeon modifier Supply Lines, as numbers only: no Blender in here.

It wears War's own pictures (`war_surfaces.py`) and is put together from War's own parts (`war_parts.py`). Lengths are centimetres, z is up,
the wagon drives toward +x and its zero lies on the floor in the middle of the bed.

THREE STATES. `whole`: covered, loaded, four sound wheels. `damaged`: it still drives, but it leans on a wheel that has lost a third of its rim,
the canvas is torn off its hoops and the load hangs over the side. `wreck`: broken in two, seven large pieces that stay where they fell.
THE WHEELS ARE PARTS OF THEIR OWN: each turns about its own zero, round the axis y. `PLACES` of a state says where each part stands.
"""

from __future__ import annotations

import numpy as np
from war_parts import LONG_CM, Pile, smooth_way, turn, unit

AHEAD, LEFT, UP = np.eye(3)
NOWHERE = (0.0, 0.0, 0.0)
#: The axles: how far ahead, and how large their wheels are. A wheel's middle runs `TRACK` beside the wagon's.
AXLES = {"back": (-84.0, 52.0), "front": (80.0, 45.0)}
TRACK = 76.0
#: The bed: its floor's height, half its width there, and where it begins and ends.
FLOOR, HALF, BACK, FRONT = 77.0, 55.0, -136.0, 124.0
HOOPS = (-121.0, -46.0, 32.0, 108.0)
#: How many triangles a state may have, all its parts together.
MOST = 6000


class Stack(Pile):
    """War's `Pile` with what a wagon is made of. `piece` marks where a piece begins, so that it can be turned or moved as a whole afterwards."""

    #: A wagon has stood in rain and mud for months: every part of it is darker than new wood and new canvas.
    DARK = 0.42

    def add(self, *args, **more):
        first = len(self.colours)
        super().add(*args, **more)
        for colour in self.colours[first:]:
            colour[:, 2] *= self.DARK

    def piece(self):
        return len(self.corners)

    def move(self, first, how):
        """Every piece since `first` moved by a function of its corners."""
        for k in range(first, len(self.corners)):
            self.corners[k] = np.asarray(how(self.corners[k]), float)

    def lay(self, first, axis=UP, degrees=0.0, to=(0, 0, 0), about=(0, 0, 0)):
        self.move(first, lambda p: turn(p, axis, degrees, about) + np.asarray(to, float))

    def board(self, a, b, wide, high, up=UP, torn=(0.0, 0.0), bow=0.8, rows=2, surface="oak"):
        """A plank from a to b. An end that is `torn` runs out in splinters of about that length."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        way = a + (b - a) * np.linspace(0, 1, rows)[:, None]
        ahead, up = unit(b - a), np.asarray(up, float)
        side = unit(np.cross(up, ahead))
        top = np.cross(ahead, side)
        section = np.array(((1, -1), (1, 1), (self.rng.uniform(-0.4, 0.4), 1), (-1, 1), (-1, -1), (self.rng.uniform(-0.4, 0.4), -1)), float)
        rings = []
        for k in range(rows):
            off = top * bow * np.sin(np.pi * k / max(rows - 1, 1)) * self.rng.uniform(-1, 1) + self.rng.uniform(-0.3, 0.3) * side
            size = np.array((wide, high)) / 2 * self.rng.uniform(0.96, 1.03)
            rings.append(way[k] + off + (section[:, :1] * size[0]) * side + (section[:, 1:] * size[1]) * top + self.rng.uniform(-0.25, 0.25, (6, 3)))
        rings = np.array(rings)
        for ring, sign, deep in ((0, -1, torn[0]), (-1, 1, torn[1])):
            # A BREAK RUNS ASLANT, or leaves a notch: with its point in the middle it looked like a fence's pale.
            sides = self.rng.permutation((-0.9, 1.0)) if self.rng.uniform() < 0.65 else self.rng.uniform(0.4, 1.0, 2)
            reach = np.array((sides[0], min(sides) - self.rng.uniform(-0.3, 0.5), sides[1])) * deep * self.rng.uniform(0.6, 1.2, 3) if deep else self.rng.uniform(-1.2, 1.2, 3)
            rings[ring] += sign * ahead * np.array(reach)[[0, 0, 1, 2, 2, 1]][:, None]
        self.loft(rings, surface, "oak_end" if surface == "oak" and not any(torn) else surface, own_sides=True, wear=(1, 0.6, 0.6, 1, 0.3, 0.3))

    def box(self, middle, size, about=UP, degrees=0.0, surface="oak"):
        """Twelve triangles: the inside of a crate, a batten, a block."""
        x, y, z = np.asarray(size, float) / 2
        rings = np.array([[(e * x, y, -z), (e * x, y, z), (e * x, -y, z), (e * x, -y, -z)] for e in (-1, 1)]) + self.rng.uniform(-0.3, 0.3, (2, 4, 3))
        self.loft(turn(rings, about, degrees) + np.asarray(middle, float), surface, surface, own_sides=True, wear=(0.5,) * 4)

    def barrel(self, foot, axis=UP, long=60.0, thick=21.0, around=10, open_=False):
        """Staves with four iron hoops; its lid lies a little lower than its rim."""
        bulge = [(0.0, 0.90), (0.2, 0.98), (0.5, 1.05), (0.8, 0.98), (1.0, 0.90), (1.0, 0.80), (0.05 if open_ else 0.95, 0.79)]
        self.turned(foot, axis, [(s * long, r * thick) for s, r in bulge], "oak", around, 0.012, ends=True)
        for s, high in ((0.06, 4.2), (0.27, 3.6), (0.71, 3.6), (0.93, 4.2)):
            s += self.rng.uniform(-0.012, 0.012)
            at = [s * long - high / 2, s * long + high / 2]
            self.turned(foot, axis, [(k, np.interp(k / long, (0, 0.2, 0.5, 0.8, 1), (0.90, 0.98, 1.05, 0.98, 0.89)) * thick + 0.7) for k in at], "rust", around, 0.008, ends=False, wear=0.7)

    def sack(self, at, along, long=62.0, thick=17.0, flat=0.72, floor=None, around=8):
        """A full sack that lies: its neck is tied with rope and its cloth opens again behind the knot."""
        first, places, along = self.piece(), len(self.places), unit(along)
        k = self.rng.uniform(0.92, 1.08)
        profile = [(0.0, 0.40), (0.06, 0.78), (0.30, 1.02), (0.60, 1.0 * k), (0.80, 0.74), (0.90, 0.30), (0.94, 0.26), (1.06, 0.50)]
        self.turned(np.asarray(at, float) - along * long / 2, along, [(s * long, r * thick) for s, r in profile], "rope", around, 0.10)
        # THE ROPE'S PICTURE, pressed together five times along: close threads as in sackcloth.
        for spot in self.places[places:]:
            spot[:, 0] *= 5
        middle = np.asarray(at, float)[2]
        low = middle - thick * flat if floor is None else floor
        self.move(first, lambda p: np.column_stack((p[:, :2], np.maximum(middle + (p[:, 2] - middle) * flat, low + 0.02 * np.abs(p[:, 0] - p[:, 1])))))
        neck = np.asarray(at, float) + along * long * 0.42
        self.turned(neck - along * 1.6, along, [(0, thick * 0.34), (3.2, thick * 0.34)], "leather", 6, 0.05, ends=False)

    def crate(self, middle, size, degrees=0.0, lid=True):
        """A box with battens at its edges. Without `lid` one looks into it."""
        first = self.piece()
        x, y, z = np.asarray(size, float) / 2
        self.box((0, 0, 0 if lid else -z * 0.45), (2 * x - 3, 2 * y - 3, 2 * z - 3 if lid else z))
        for sx in (-1, 1):
            for sy in (-1, 1):
                self.box((sx * (x - 2), sy * (y - 2), 0), (5.5, 5.5, 2 * z + self.rng.uniform(-1, 1)))
        for sy in (-1, 1):
            for up in (-z + 4, z - 4):
                self.box((0, sy * (y - 0.6), up + self.rng.uniform(-1, 1)), (2 * x - 6, 2.6, 7), AHEAD, self.rng.uniform(-3, 3))
        for sx in (-1, 1):
            self.box((sx * (x - 0.6), 0, z - 4), (2.6, 2 * y - 6, 7), LEFT, self.rng.uniform(-3, 3))
        for k in range(3) if lid else ():
            self.box((0, (k - 1) * 2 * y / 3, z + self.rng.uniform(-0.3, 1)), (2 * x + 2, 2 * y / 3 - 1.2, 2.2), UP, self.rng.uniform(-1, 1))
        self.lay(first, UP, degrees, middle)

    def stuck_bolt(self, at, way, long=52.0):
        """A bolt that hit the wood and stayed: `way` runs from its point to its end."""
        at, way = np.asarray(at, float), unit(way)
        self.board(at - way * 4, at + way * long, 2.2, 2.2, unit(np.cross(way, (0.2, 1, 0.3))), bow=0)
        for degrees in (20, 140, 260):
            out = turn(unit(np.cross(way, (0.3, 0.2, 1))), way, degrees)
            self.board(at + way * (long - 15) + out * 2.4, at + way * (long - 1) + out * 2.8, 4.6, 0.6, np.cross(way, out), bow=0, surface="leather")


def ring_part(p, radius, wide, high, a0, a1, steps, surface, closed=False, rough=0.25, lift=None):
    """A part of a wheel's rim round y: from the turn a0 to a1, `wide` from inside to outside, `high` along the axle."""
    a = np.linspace(a0, a1, steps, endpoint=not closed)
    r = np.full(len(a), float(radius)) + p.rng.uniform(-rough, rough, len(a)) + (0 if lift is None else np.interp(np.linspace(0, 1, len(a)), np.linspace(0, 1, len(lift)), lift))
    out = np.stack((np.cos(a), 0 * a, np.sin(a)), 1)
    section = ((1, 1), (1, -1), (-1, -1), (-1, 1))
    rings = np.stack([out * (r + s * wide / 2)[:, None] + LEFT * (t * high / 2) + p.rng.uniform(-rough, rough, (len(a), 1)) * LEFT for s, t in section], 1)
    before = len(p.faces)
    p.loft(rings[:, ::-1], surface, None if closed else surface, own_sides=True, wear=(0.4, 0.4, 1, 1), closed=closed)
    if closed and surface == "rust":
        # THE INNER SIDE OF A SOUND TYRE lies on the wood: nobody sees it.
        for one in (p.faces, p.places, p.colours):
            one[before:] = [face for k, face in enumerate(one[before:]) if k % 4]


def wheel(seed, radius, broken=False, spokes=8):
    """One wheel, its middle at nought. `broken`: a third of the rim is gone, three spokes are stumps, and the tyre stands off, bent."""
    p = Stack(seed)
    rim, tau = radius - 6.2, 2 * np.pi
    if broken:
        # THE GAP is a good third of the turn, and at the end the wheel is put down on it. The tyre stands off the wood on both sides of it.
        ring_part(p, rim, 8.6, 8.2, 2.72, 0.42 + tau, 13, "oak")
        ring_part(p, radius - 0.9, 1.8, 9.6, 2.5, 0.62 + tau, 15, "rust", lift=(7, 1, 0, 0, 0, 0, 0, 0, 0, 2, 9))
    else:
        ring_part(p, rim, 8.6, 8.2, 0, tau, 16, "oak", closed=True)
        ring_part(p, radius - 0.9, 1.8, 9.6, 0, tau, 16, "rust", closed=True)
    for k in range(spokes):
        a = tau * (k + p.rng.uniform(-0.05, 0.05)) / spokes
        out = np.array((np.cos(a), 0, np.sin(a)))
        gone = broken and 0.45 < a < 2.7
        far = radius * p.rng.uniform(0.30, 0.43) if gone else rim - 3
        lean = LEFT * (k % 2 - 0.5) * 3.0
        side, end = unit(np.cross(LEFT, out)), 2.6 if not gone else 1.2
        rings = [[out * r + lean * (1 - r / radius) + side * s * w + LEFT * t * w * 1.25 for s, t in ((1, -1), (1, 1), (-1, 1), (-1, -1))] for r, w in ((8, 3.3), (far, end))]
        p.loft(np.array(rings), "oak", "oak" if gone else None, own_sides=True, wear=(0.7,) * 4)
    # THE HUB: a turned block with two irons on it and a pin through the axle's end.
    p.turned(-LEFT * 11, LEFT, [(0, 7.2), (4, 8.6), (11, 11.0), (18, 8.6), (22, 6.8)], "oak", 10, 0.02)
    for low, high, thick in ((1.0, 4.4, 9.0), (17.4, 21.0, 8.6)):
        p.turned(-LEFT * 11, LEFT, [(low, thick), (high, thick)], "iron", 10, 0.015, ends=False, wear=0.8)
    p.turned(LEFT * 10, LEFT, [(0, 4.4), (4.4, 4.0)], "iron", 6, 0.03)
    if broken:
        p.lay(0, LEFT, 180)
    return p


def hoop_line(x, count=9, lean=0.0, high=1.0):
    """The way of a bent hoop from the right side over the top to the left one."""
    a = np.linspace(0, np.pi, count)
    # FLATTER AT THE TOP than a round: green wood bent over a load.
    y, z = -(HALF + 6) * np.cos(a) * (1 + 0.06 * np.sin(a)), 112 + 96 * high * np.sin(a) ** 0.75
    return np.stack((x + lean * np.sin(a), y, z), 1)


def hoop(p, x, lean=0.0, start=0.0, end=1.0, count=9):
    """A hoop, or what is left of it between two shares of its way."""
    line = smooth_way(hoop_line(x, lean=lean), 40)[int(start * 39) : int(end * 39) + 1]
    line = line[np.linspace(0, len(line) - 1, max(3, round(count * (end - start)))).astype(int)]
    ahead = unit(np.gradient(line, axis=0))
    side = np.cross(AHEAD, ahead)
    rings = np.stack([line + AHEAD * s * 2.6 + side * t * 1.1 for s, t in ((-1, 1), (-1, -1), (1, -1), (1, 1))], 1) + p.rng.uniform(-0.25, 0.25, (len(line), 4, 3))
    for k, sign, whole in ((0, -1, start == 0), (-1, 1, end == 1)):
        if not whole:
            rings[k] += sign * ahead[k] * p.rng.permutation((-6, 0, 5, 9))[:, None]
    p.loft(rings, "oak", "oak", own_sides=True, wear=(0.6,) * 4)


def bed(p, back=BACK, front=FRONT, torn=(0.0, 0.0), sides=("whole", "whole"), hoops=(1, 1, 1, 1), tail=True):
    """The two long beams, the floor, the side boards with their posts, and the hoops, between two places along the wagon.

    `torn`: how far the splinters of a broken end reach. `sides`, right and left: "whole", or "open" where the upper board has been struck off."""
    rng, here = p.rng, lambda x: back - 1 <= x <= front + 1
    for y in (-33, 33):
        p.beam([(back - 2, y, 66), (front + 3, y, 66)], 10, 13, cut=1.6, every=140, chips=0.4)
    for k in range(5):
        y = (k - 2) * 2 * HALF / 5
        p.board((back + rng.uniform(-5, 3) + (torn[0] > 0) * rng.uniform(-13, 16), y, FLOOR - 2), (front + rng.uniform(-3, 5) + (torn[1] > 0) * rng.uniform(-16, 13), y, FLOOR - 2), 2 * HALF / 5 - 0.9, 3.6, torn=[t * rng.uniform(0.4, 1.5) for t in torn], rows=3)
    for x in (-124, -46, 32, 110):
        if here(x):
            p.board((x, -HALF - 3, 70.5), (x, HALF + 3, 70.5), 8, 5.5)
    for sign, state in zip((-1, 1), sides, strict=True):
        out = LEFT * sign
        for row, (low, high) in enumerate(((79, 98), (99, 117))):
            a, b, ends = back + rng.uniform(-3, 2), front + rng.uniform(-2, 3), list(torn)
            if row == 1 and state == "open":
                a, ends[0] = back + 0.62 * (front - back), 15.0
            y = [sign * (HALF + 1 + 0.16 * (z - 78)) for z in (low, high)]
            p.board((a, np.mean(y), (low + high) / 2), (b, np.mean(y), (low + high) / 2 + rng.uniform(-1.5, 1)), high - low, 3.0, unit(out + UP * -0.16), ends, 1.0, 3)
        for k, x in enumerate(HOOPS):
            if not here(x):
                continue
            top = 122 if state == "whole" or k > 1 else rng.uniform(96, 104)
            y0, y1 = sign * (HALF + 5), sign * (HALF + 5 + 0.16 * (top - 66))
            p.board((x, y0, 66), (x + rng.uniform(-1, 1), y1, top), 7.5, 5.5, out)
            for z in (88,):
                p.rivet((x + rng.uniform(-1, 1), sign * (HALF + 7.6 + 0.16 * (z - 66)), z), out, 1.3, 5)
    for x, whole in zip(HOOPS, hoops, strict=True):
        if here(x) and whole:
            start, end = (0.0, 1.0) if whole == 1 else whole
            hoop(p, x, rng.uniform(-4, 4), start, end)
    # THE FRONT BOARD stands; the tail board hangs down on two ropes and serves as a table.
    if front == FRONT:
        for z, high in ((88, 19), (108, 18)):
            p.board((FRONT - 1, -HALF - 2, z), (FRONT - 1, HALF + 2, z + rng.uniform(-1, 1)), high, 3, AHEAD, rows=3)
    if tail and back == BACK:
        for k, out in enumerate((10, 26)):
            p.board((BACK - 4 - out * 0.42, -HALF + 1, FLOOR - 4 - out * 0.9), (BACK - 4 - out * 0.42, HALF - 3, FLOOR - 4 - out * 0.9 + rng.uniform(-2, 2)), 15.5, 3, (-0.9, 0, 0.42), (0, 7.0 * k), rows=3)
        for sign in (-1, 1):
            p.rope([(BACK + 4, sign * (HALF + 7), 108), (BACK - 6, sign * (HALF + 3), 82), (BACK - 15, sign * (HALF - 4), 54)], 1.2, 4, count=4)


def running_gear(p, front=True, back=True):
    """The axles under the bed, the blocks between, and iron straps round them."""
    for name, wanted in (("front", front), ("back", back)):
        if not wanted:
            continue
        x, radius = AXLES[name]
        p.beam([(x, -TRACK + 11, radius), (x, TRACK - 11, radius)], 11, 11, cut=1.8, every=160, chips=0.4)
        p.board((x, -46, 58.5), (x, 46, 58.5), 13, max(5.0, 60 - radius))
        for y in (-33, 33):
            p.band((x, y, 60), LEFT, 14, 19, 5, 0.8, nailed=())
        for sign in (-1, 1):
            p.board((x, sign * 38, radius + 3), (x + (38 if name == "back" else -38), sign * 33, 62), 5, 4.5, LEFT, bow=0)


def drawbar(p):
    """A short pole between two braces, with an iron ring at its tip: two soldiers pull at it on ropes (`ropes`)."""
    x, z = AXLES["front"]
    p.beam([(x - 8, 0, z + 6), (178, 2, 62)], (10, 7.5), (10, 7.5), cut=1.6, every=75, chips=0.4)
    for sign in (-1, 1):
        p.board((x - 4, sign * 34, z + 6), (142, sign * 6, 57), 7, 6)
    p.band((144, 1.5, 57.5), (1, 0, 0.12), 13, 9, 7, 0.8, nailed=())
    p.band((172, 2, 61), (1, 0, 0.12), 8, 8, 5, 0.8, nailed=(2,))
    p.hoop((183, 2, 62), (0.2, 1, 0.3), 6.0, 2.4, 2.4, 9, "iron")


#: Where the two ropes end, at the hips of the two who pull: the game may put a rope of its own between the ring and their hands instead.
HANDS = ((221.0, -36.0, 92.0), (232.0, 39.0, 90.0))


def ropes(p, lying=False):
    """The two ropes they pull on, each with a loop that goes over the shoulder. `lying`: dropped on the floor."""
    for k, hand in enumerate(HANDS):
        hand = np.array(hand) * ((0.98, 1.1, 0) if lying else 1) + (0, 0, 1.6 if lying else 0)
        start = np.array((187.0, 2, 60 if not lying else 4))
        mid = (start + hand) / 2 + ((0, 9 - 14 * k, 0) if lying else (0, 0, -5))
        p.rope([start, mid, hand], 1.7, 4, count=5)
        a = np.linspace(0, 2 * np.pi, 9)[:-1]
        out = unit(hand - start) if not lying else np.array((0.8, 0.6 - k, 0))
        across = unit(np.cross(UP, out)) if lying else unit(np.array((0.15, 0.2, -1.0)))
        p.rope(hand + out * 15 + np.cos(a)[:, None] * out * 15 + np.sin(a)[:, None] * across * 9, 1.8, 4, closed=True)


def cover(p, ahead=121.0, behind=-60.0, columns=17):
    """The canvas over the front hoops: it hangs in between them, its rear edge is torn, and one tear runs far forward beside the top.

    A column of its corners runs along each bend of a hoop and a row along each hoop, so that no hoop comes through the cloth."""
    rng = p.rng
    t = np.linspace(0, 1, columns)
    reach = behind + 14 * np.sin(t * 11 + 0.6) + rng.uniform(-17, 17, columns)
    reach[[5, 6, 7]] += (30, 88, 38)
    reach[[2, 3, 12]] -= (34, 20, 26)
    rows = np.array((ahead, 108, 89, 70, 51, 32, 12, -8, -27, -46, -200))
    # THE BENDS OF A HOOP and the middles between two of them.
    bend = smooth_way(hoop_line(0), 40)[np.linspace(0, 39, 9).astype(int)]
    line = np.stack([np.interp(t * 8, np.arange(9), bend[:, k]) for k in range(3)], 1)
    out = unit(np.stack((0 * t, line[:, 1] / 1.4, line[:, 2] - 125), 1))
    grid, held = np.empty((len(rows), columns, 3)), np.empty((len(rows), columns))
    for j in range(columns):
        x = np.maximum(rows, reach[j])
        x[0] += rng.uniform(-3, 4)
        near = np.min(np.abs(x[:, None] - np.array(HOOPS)[None]), 1)
        sag = 8.5 * np.sin(np.pi / 2 * np.clip(near / 38, 0, 1)) * (0.5 + 0.5 * np.abs(np.cos(np.pi * t[j]))) * rng.uniform(0.7, 1.25)
        free = np.clip((-46 - x) / 50, 0, 1)
        grid[:, j] = line[j] + out[j] * (4.4 - sag)[:, None] + AHEAD * x[:, None]
        grid[:, j, 2] -= 30 * free**1.3 * np.sin(np.pi * t[j]) + 5 * free * rng.uniform(-1, 1)
        held[:, j] = np.clip(np.linspace(0, 0.5, len(rows)) + 0.5 * free, 0, 1)
    # THE HEM is tucked in behind the side boards.
    grid[:, [0, -1], 1], grid[:, [0, -1], 2] = (-HALF - 0.5, HALF + 0.5), rng.uniform(102, 108, (len(rows), 2))
    low, tall = p.strip("cloth")
    far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1)))) + 3
    v = low + (tall - np.abs(far % (2 * tall) - tall)) / LONG_CM
    u = (ahead - grid[..., 0] + 60) / LONG_CM
    faces, places = [], []
    for i in range(len(rows) - 1):
        for j in range(columns - 1):
            # WHERE THE CLOTH ENDS two rows fall together: the face there is a triangle, or none.
            four = [(i, j + 1), (i, j), (i + 1, j), (i + 1, j + 1)]
            four = [c for c in four if c[0] == i or grid[i + 1, c[1], 0] < grid[i, c[1], 0] - 0.5]
            if len(four) > 2:
                faces.append(tuple(a * columns + b for a, b in four))
                places.append([(u[a, b], v[b]) for a, b in four])
    shade = np.clip(0.34 + 0.22 * np.sin(grid[..., 0] / 17 + 2) + rng.uniform(-0.16, 0.16, grid.shape[:2]), 0, 1)
    p.add(grid.reshape(-1, 3), faces, places, held.ravel(), shade=shade.ravel())


def lashings(p, ahead=112.0, back=-40.0):
    """Ropes that hold the canvas down: from its edge to the side boards, on both sides, and one across the top."""
    for sign in (-1, 1):
        for x in np.linspace(back, ahead, 4):
            x += p.rng.uniform(-4, 4)
            p.rope([(x, sign * (HALF + 8), 112), (x + 3, sign * (HALF + 11), 98), (x + 6, sign * (HALF + 8), 86)], 0.9, 3, count=3)
    line = smooth_way(hoop_line(70, 9), 40)[np.linspace(0, 39, 9).astype(int)]
    p.rope(line + unit(line - (70, 0, 125)) * 3.5 + np.column_stack((7 * np.sin(np.arange(9)), 0 * line[:, 1:])), 1.4, 4, count=9)


def load(p):
    """What the soldiers wait for: barrels at the back where the canvas is torn, a crate, and sacks right to the front."""
    p.barrel((-108, 27, FLOOR), (0.02, 0.03, 1), 58, 22)
    p.barrel((-104, -23, FLOOR), (-0.04, -0.02, 1), 52, 20)
    p.crate((-57, 22, FLOOR + 20), (44, 50, 40), 6)
    p.sack((-57, 24, FLOOR + 52), (0.35, 1, 0), 60, 16, 0.70)
    p.sack((-60, -28, FLOOR + 13), (1, 0.12, 0), 62, 18, 0.70)
    p.sack((-54, -25, FLOOR + 36), (0.5, 1, 0.05), 58, 16, 0.72)
    p.crate((8, 0, FLOOR + 22), (50, 78, 44), -3)
    p.sack((82, -4, FLOOR + 15), (-0.2, 1, 0), 72, 21, 0.72)


def small_things(p):
    """A bucket under the tail, a coil of rope and a shovel at the side, so that somebody seems to have packed it."""
    p.turned((-120, -20, 44), UP, [(0, 9.0), (18, 11.5), (16, 9.5)], "oak", 8, 0.02)
    p.turned((-120, -20, 44), UP, [(12, 11.6), (15, 12.0)], "rust", 8, 0.02, ends=False)
    p.rope([(-120, -31, 61), (-120, -20, 72), (-120, -9, 61)], 0.7, 3, count=5)
    p.board((-70, -HALF - 13, 104), (46, -HALF - 11, 92), 3.4, 3.4, bow=0)
    p.blade([(-70, -HALF - 13, 104), (-84, -HALF - 14, 105), (-100, -HALF - 14, 107)], (17, 18, 11), 1.6, UP, 4, both=True)
    p.rope([(24, HALF + 13 + 1.5 * np.sin(a * 2), 97 + 0 * a) + np.array((13 * np.cos(a), 0, 13 * np.sin(a))) for a in np.linspace(0, 2 * np.pi, 9)[:-1]], 2.6, 4, closed=True)


def wheels_of(state_seed, places, broken=()):
    parts = {}
    for k, name in enumerate(("back_right", "back_left", "front_right", "front_left")):
        x, radius = AXLES[name.split("_")[0]]
        middle = np.array((x, TRACK * (1 if name.endswith("left") else -1), radius))
        at, tilt = places(middle)
        parts[f"wheel_{name}" + ("_broken" if name in broken else "")] = (wheel(state_seed + k, radius, name in broken), at, tilt)
    return parts


def whole():
    body, canvas, pull = Stack(711), Stack(712), Stack(713)
    bed(body)
    running_gear(body)
    drawbar(body)
    load(body)
    lashings(body)
    small_things(body)
    cover(canvas)
    ropes(pull)
    return {"body": (body, NOWHERE, NOWHERE), "ropes": (pull, NOWHERE, NOWHERE), "cloth": (canvas, NOWHERE, NOWHERE), **wheels_of(720, lambda at: (at, NOWHERE))}


#: The damaged wagon has tipped over the line between its front right and its back left wheel, onto what is left of the wheel at its right behind:
#: so many degrees. The wheel at its left before hangs in the air.
LEAN = 6.4


def leaning(points):
    """Where a point of the sound wagon lies once it has tipped."""
    before, behind = np.array((AXLES["front"][0], -TRACK, 0.0)), np.array((AXLES["back"][0], TRACK, 0.0))
    return turn(points, unit(behind - before), -LEAN, before)


def leaning_turn():
    """The same turn as the three angles a part is placed with: about x, then y, then z."""
    ahead, left, up = (leaning(np.eye(3)) - leaning(np.zeros((1, 3))))
    return tuple(float(np.degrees(k)) for k in (np.arctan2(left[2], up[2]), np.arcsin(-ahead[2]), np.arctan2(ahead[1], ahead[0])))


def damaged():
    body, rags, pull = Stack(741), Stack(742), Stack(713)
    bed(body, sides=("open", "whole"), hoops=((0.0, 0.34), (0.42, 1.0), 1, 1), tail=False)
    running_gear(body)
    drawbar(body)
    # THE LOAD has slipped to the low side: a barrel hangs over it, a crate is open, a sack has fallen half out.
    body.barrel((-116, -30, FLOOR + 24), (0.30, -0.93, 0.10), 58, 22)
    body.barrel((-106, 28, FLOOR), (0.10, -0.14, 1), 52, 20, open_=True)
    body.crate((-52, 14, FLOOR + 21), (44, 50, 40), 24, lid=False)
    body.sack((-58, -50, FLOOR + 27), (0.35, -1, -0.55), 62, 17, 0.8, FLOOR - 16)
    body.sack((-12, -30, FLOOR + 13), (1, 0.5, 0), 62, 18, 0.70)
    body.crate((20, 22, FLOOR + 19), (46, 48, 38), -11)
    body.sack((76, -24, FLOOR + 14), (-0.2, 1, 0), 66, 19, 0.70)
    body.sack((84, 24, FLOOR + 14), (0.1, -1, 0), 60, 18, 0.72)
    for at, way in (((-20, HALF + 8, 92), (-0.3, 1, 0.45)), ((58, HALF + 8, 104), (0.25, 1, 0.55)), ((96, -HALF - 8, 96), (0.2, -1, 0.5)), ((21, 26, FLOOR + 39), (-0.5, 0.35, 1)), ((FRONT + 1, 14, 100), (1, 0.3, 0.6))):
        body.stuck_bolt(at, way)
    body.lay(0)
    body.move(0, leaning)
    # OF THE CANVAS there are rags on the hoops, longest at the front.
    for x, y0, y1, long, strips in ((108, -58, -14, 58, 4), (107, 10, 56, 44, 4), (33, 14, 60, 50, 3), (32, -60, -36, 34, 2), (-46, 34, 60, 40, 2)):
        ends = [np.array((x, y, np.interp(y, hoop_line(x, 40)[:, 1], hoop_line(x, 40)[:, 2]) + 1.5)) for y in (y0, y1)]
        rags.cloth(*ends, long, strips, 5, 3.0, 4.0, 0.6)
    rags.move(0, leaning)
    ropes(pull)
    return {"body_damaged": (body, NOWHERE, NOWHERE), "ropes": (pull, NOWHERE, NOWHERE), "cloth_damaged": (rags, NOWHERE, NOWHERE), **wheels_of(720, lambda at: (leaning(at[None])[0], leaning_turn()), ("back_right",))}


def on_floor(p, first, deep=1.0):
    """What was built since `first` is let down until it touches the floor, and sinks in by `deep` so that nothing hovers."""
    low = min(c[:, 2].min() for c in p.corners[first:])
    p.lay(first, to=(0, 0, -low - deep))


def crumpled(p, middle, size, degrees, high=9.0, rows=11, columns=9):
    """Canvas that fell: folds that run mostly one way, a ragged outline, its rim on the floor."""
    rng = p.rng
    a, b = np.meshgrid(np.linspace(-1, 1, rows), np.linspace(-1, 1, columns), indexing="ij")
    ragged = 1 + rng.uniform(-0.16, 0.16, a.shape)
    x, y = a * size[0] / 2 * ragged, b * size[1] / 2 * ragged * (1 - 0.2 * a)
    rim = np.clip(1.15 - np.maximum(np.abs(a), np.abs(b)) ** 3, 0, 1)
    z = high * rim * (0.42 + 0.34 * np.sin(b * 6.5 + 1.8 * a + 1) + 0.24 * np.sin(b * 11 - 3 * a)) + 1.2
    grid = turn(np.stack((x, y, z), -1).reshape(-1, 3), UP, degrees) + middle
    low, tall = p.strip("cloth")
    v = low + (tall - np.abs((y + size[1]) % (2 * tall) - tall)) / LONG_CM
    u = (x + rng.uniform(0, 100)) / LONG_CM
    faces = [(i * columns + j, (i + 1) * columns + j, (i + 1) * columns + j + 1, i * columns + j + 1) for i in range(rows - 1) for j in range(columns - 1) if (i, j) not in {(3, 5), (7, 1)}]
    spot = np.stack((u, v), -1).reshape(-1, 2)
    p.add(grid, faces, [spot[list(f)] for f in faces], shade=np.clip(0.35 + 0.6 * z / high, 0, 1).ravel())


def wreck():
    p, cloth = Stack(761), Stack(762)
    # 1, THE BACK HALF lies on its right side boards, its broken end up.
    bed(p, BACK, -14, (0, 17), ("whole", "open"), (1, (0.55, 1.0), 0, 0), tail=False)
    running_gear(p, front=False)
    p.sack((-70, -20, FLOOR + 13), (1, 0.3, 0), 62, 18, 0.7)
    p.lay(0, AHEAD, 38, about=(0, -HALF, FLOOR))
    p.lay(0, LEFT, -9)
    p.lay(0, UP, 14)
    p.lay(0, to=(-8, 6, 0))
    on_floor(p, 0, 2.5)
    # 2, THE FRONT HALF has dropped flat onto its axle, its drawbar run up on the floor and snapped.
    first = p.piece()
    bed(p, 2, FRONT, (16, 0), ("open", "whole"), (0, 0, (0.0, 0.45), 1), tail=False)
    running_gear(p, back=False)
    p.crate((84, 14, FLOOR + 21), (46, 50, 40), 12)
    p.lay(first, AHEAD, -8)
    p.lay(first, LEFT, 9)
    p.lay(first, UP, -11)
    p.lay(first, to=(16, -8, 0))
    on_floor(p, first, 2.5)
    first = p.piece()
    p.beam([(120, 30, 5), (196, 6, 6)], (9, 6.5), (9, 6.5), cut=1.5, every=75, chips=0.4)
    p.beam([(178, -38, 13), (184, 48, 5)], (5.5, 5), (5.5, 5), cut=1.3, every=50)
    p.board((112, -34, 4), (158, -62, 3), 8, 7, torn=(9, 11))
    on_floor(p, first)
    # 3 to 6: a barrel burst open, another that rolled away, two sacks and boards of the sides.
    first = p.piece()
    p.barrel((-120, -92, 20), (0.8, 0.6, 0.05), 58, 22, open_=True)
    on_floor(p, first)
    first = p.piece()
    p.barrel((44, 104, 0), (0.1, 0.05, 1), 52, 20)
    p.lay(first, UP, 0)
    on_floor(p, first)
    p.sack((-38, -96, 13), (0.7, 1, 0), 64, 18, 0.66, 0.0)
    p.sack((2, -76, 12), (1, -0.35, 0), 58, 17, 0.66, 0.0)
    for a, b, wide in (((-18, 74, 2.0), (70, 60, 2.6), 18), ((-150, 40, 2.2), (-178, -44, 3.6), 19), ((60, -92, 2.0), (118, -84, 2.0), 17)):
        p.board(a, b, wide, 3.0, torn=(12, 9), rows=3)
    # THE AXLE broke, and that is why it lies here: its two ends, splintered.
    first = p.piece()
    p.board((-16, -52, 6), (-24, 8, 7), 11, 11, torn=(0, 17))
    p.board((-34, 62, 6), (-6, 20, 9), 11, 11, torn=(0, 15))
    on_floor(p, first)
    crumpled(cloth, (18, 84, 0), (150, 92), 14, 12.0)
    crumpled(cloth, (40, -118, 0), (96, 62), -24, 9.0, 8, 7)
    flat = {"back_right": ((-150, -58, 5), (88, 0, 30)), "back_left": ((-104, 92, 5.0), (86, 0, 100)), "front_right": ((132, -92, 4.6), (91, 0, 10)), "front_left": ((40, 40, 0), None)}
    parts = {}
    for k, name in enumerate(flat):
        at, tilt = flat[name]
        if tilt is None:
            continue
        parts[name] = (wheel(720 + k, AXLES[name.split("_")[0]][1], name != "back_left"), at, tilt)
    # A WRECK DOES NOT MOVE: its wheels lie in the same file as everything else.
    for piece, at, tilt in parts.values():
        first = p.piece()
        for corners, faces, places, colours in [piece.done()]:
            p.faces += [tuple(j + p.count for j in f) for f in faces]
            p.places += places
            p.colours += colours
            p.corners.append(corners)
            p.count += len(corners)
        p.move(first, lambda c, tilt=tilt, at=at: turn(turn(c, AHEAD, tilt[0]), UP, tilt[2]) + np.asarray(at, float) * (1, 1, 0))
        on_floor(p, first)
    return {"broken": (p, NOWHERE, NOWHERE), "cloth_broken": (cloth, NOWHERE, NOWHERE)}


#: Each state: what makes its parts, and how much life the material shows (War has none).
STATES = {"whole": (whole, 0.0), "damaged": (damaged, 0.0), "broken": (wreck, 0.0)}

if __name__ == "__main__":
    for name, (make, _) in STATES.items():
        parts = make()
        each = {part: one[0].triangles() for part, one in parts.items()}
        low = np.min([p.size()[0] + at for p, at, _ in parts.values()], 0)
        high = np.max([p.size()[1] + at for p, at, _ in parts.values()], 0)
        print(name, sum(each.values()), each, "from", low.round(), "to", high.round())
