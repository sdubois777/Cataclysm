"""The town's houses as the game gets them: plain bodies of 8,000 to 14,000 triangles that wear the one set of pictures of `void_piece_atlas.py`.

A house here is the approved pictures' own house (`void_town.Town.house` and `roof`): the same measures, the same openings, the same line along which it
has fallen in, out of the same seed. What its outline shows is a real shape: every slate of the roof, the steps and loose stones of a torn wall, the
stones of its corners, doors and windows, plaster as plates, rafters and battens where the roof is open. What lies inside a surface is in the pictures.
One look, so one slot and one draw. Origin on the ground in its middle, front toward its own -y, four-sided faces only. Lengths are centimetres.

    python void_piece_house.py                      counts the triangles of the house of picture 1
"""

from __future__ import annotations

import pathlib
import sys
from collections import Counter

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_piece_atlas as atlas  # noqa: E402
import void_town_plan as planning  # noqa: E402
from broken_ground import smooth  # noqa: E402
from field import noise  # noqa: E402
from void_town_parts import Opening, turns  # noqa: E402

EAVES, THICK, FOOT, OVER = 285.0, 46.0, -14.0, 34.0
OUT = THICK / 2 + 1.5
#: How light a face is drawn: 0.5 leaves the picture as it is.
PLAIN = 0.5
#: Edges sharper than this stay sharp: a box's do, those round a worn stone (60 degrees) do not.
SHARP = 70.0


class Body:
    """Corners, four-sided faces, a place on the pictures (cm) for each corner of each face, and a tone for each corner."""

    def __init__(self):
        self.corners, self.faces, self.laid, self.tone, self.names, self.many, self.count = [], [], [], [], [], 0, Counter()

    def add(self, name, corners, faces, laid, tone):
        corners, faces = np.asarray(corners, float).reshape(-1, 3), np.asarray(faces, int).reshape(-1, 4)
        self.names.append(name)
        self.corners.append(corners)
        self.faces.append(faces + self.many)
        self.laid.append(np.asarray(laid, float).reshape(-1, 4, 2))
        self.tone.append(np.broadcast_to(np.asarray(tone, float), (len(corners),)))
        self.many += len(corners)
        self.count[name] += 2 * len(faces)

    def quad(self, name, four, laid, tone=PLAIN):
        self.add(name, four, [(0, 1, 2, 3)], laid, tone)

    def all(self):
        return np.vstack(self.corners), np.vstack(self.faces), np.concatenate(self.tone), np.vstack(self.laid)


def rect(panel, left, right, low, high):
    """A rectangle of a panel, from its lower left corner round."""
    return atlas.PANELS[panel].at(np.array((left, right, right, left)), np.array((low, low, high, high)))


#: A box's faces: the axis it looks along, which way, and the two axes along its picture, so that its corners run round it as seen from outside.
SIDES = {"-y": (1, -1, 0, 2, 1), "+y": (1, 1, 0, 2, -1), "+x": (0, 1, 1, 2, 1), "-x": (0, -1, 1, 2, -1), "+z": (2, 1, 0, 1, 1), "-z": (2, -1, 0, 1, -1)}


def box(body, name, middle, half, turn, places, tone=PLAIN, rough=0.0, rng=None, without=()):
    """A box whose sides wear what `places(width, height)` gives for them: left, right, low, high on a panel. `rough` pushes its corners about."""
    middle, half = np.asarray(middle, float), np.asarray(half, float)
    unit = np.array([(x, y, z) for z in (-1, 1) for y in (-1, 1) for x in (-1, 1)], float)
    p = unit * half
    if rough:
        p = p + rng.uniform(-rough, rough, p.shape)
    p = p @ np.asarray(turn, float).reshape(3, 3).T + middle
    faces, laid = [], []
    for key, (axis, way, a, b, hand) in SIDES.items():
        if key in without:
            continue
        ring = []
        for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            at = [0, 0, 0]
            at[axis], at[a], at[b] = way, s * hand, t
            ring.append(int((at[0] + 1) / 2 + (at[1] + 1) + 2 * (at[2] + 1)))
        faces.append(ring)
        laid.append(places(2 * half[a], 2 * half[b]))
    body.add(name, p, faces, laid, tone)


def stone_places(rng):
    """One of the single stones for a whole block: its broad side takes the whole stone, the others as much of it as they are large."""
    i, j = int(rng.integers(atlas.CELLS[0])), int(rng.integers(atlas.CELLS[1]))
    (wide, high), rim = atlas.CELL, 1.0

    def places(w, h):
        across = h > w
        long, short = (h, w) if across else (w, h)
        long = wide - 2 * rim if long > 0.55 * wide else long
        short = high - 2 * rim if short > 0.55 * high else short
        left, low = i * wide + rim, j * high + rim
        at = rect("dressed", left, left + long, low, low + short)
        return np.roll(at, 1, 0) if across else at

    return places


#: WHAT HAS FALLEN is the paving's own grey and no lighter: measured in the game's pictures of 2027-01-01, where it was 1.8 times as light as the setts
#: beside it. A doorstep lies flat in the light and was 2.5 times as light.
FALLEN, LOOSE, STEP = 0.50, 0.70, 0.38


def stone(body, name, rng, middle, half, turn, tone=PLAIN, around=6):
    """A broken sett: straight sides, a narrow worn rim, a flat top that leans a little, and corners struck off: two of them where `around` is 6, one pushed in
    where it is 4. No under side. It takes the dice it took when it was round, so everything set down after it lies where it lay."""
    a = 2 * np.pi * (np.arange(around) + rng.uniform(0.3, 0.7)) / around + rng.uniform(-0.16, 0.16, around)
    for _ in range(3):
        rng.uniform(0.93, 1.05, (around, 1)), rng.uniform(-0.1, 0.1, around)
    left, low = (int(rng.integers(n)) * c for n, c in zip(atlas.CELLS, atlas.CELL, strict=True))
    for _ in range(2 * around + (2 if around == 6 else 1)):
        rng.uniform(0, 1, 2)
    own = np.random.default_rng(int(a[0] * 1e9))
    square = np.array(((-1, -1), (1, -1), (1, 1), (-1, 1)), float) * own.uniform(0.84, 1.0, (4, 2))
    struck = own.permutation(4)[:2] if around == 6 else ()
    ring = []
    for k, at in enumerate(square):
        if k in struck:
            ring += [at + own.uniform(0.12, 0.75) * 0.9 * (square[k - 1] - at) / 2, at + own.uniform(0.12, 0.75) * 0.9 * (square[(k + 1) % 4] - at) / 2]
        else:
            ring.append(at)
    ring = np.array(ring)
    if around == 4:
        ring[int(own.integers(4))] *= own.uniform(0.45, 0.9)
    lean = own.uniform(-0.16, 0.16, 2)
    rows = [np.c_[ring * s, np.full(around, z) + (ring @ lean if z > 0 else 0)] for s, z in ((own.uniform(0.88, 1.0), -1.0), (1.0, 0.72), (0.86, 1.0))]
    corners = np.vstack(rows) * half @ np.asarray(turn, float).reshape(3, 3).T + middle
    faces = [(i + k * around, (i + 1) % around + k * around, (i + 1) % around + (k + 1) * around, i + (k + 1) * around) for k in (0, 1) for i in range(around)]
    top = 2 * around
    faces += [(top, top + 1, top + 2, top + 3)] + ([(top, top + 3, top + 4, top + 5)] if around == 6 else [])
    # EACH FACE wears a piece of one stone's own middle, at its true size.
    laid = []
    for face in faces:
        q = corners[list(face)]
        along = q[1] - q[0]
        along /= max(np.linalg.norm(along), 1e-6)
        up = np.cross(np.cross(q[1] - q[0], q[2] - q[0]), along)
        up /= max(np.linalg.norm(up), 1e-6)
        flat = np.stack(((q - q[0]) @ along, (q - q[0]) @ up), 1)
        flat -= flat.min(0)
        room = np.array(atlas.CELL) - 4
        flat *= min(1.0, *(room / np.maximum(flat.max(0), 1e-6)))
        laid.append(atlas.PANELS["dressed"].at(*(flat + (left + 2, low + 2) + own.uniform(0, 1, 2) * (room - flat.max(0))).T))
    body.add(name, corners, faces, laid, tone)


def timber_places(rng, panel, high, count, many=1):
    """A strip of a beam, or several planks side by side, laid along the timber's longest side."""
    row = int(rng.integers(count - many + 1))
    start = rng.uniform(0, 1)

    def places(w, h):
        across = h > w
        long, short = min(max(w, h), atlas.WIDE - 1), min(w, h)
        left = start * (atlas.WIDE - long)
        tall = many * high if short > 0.5 * high else short
        at = rect(panel, left, left + long, row * high + 0.3, row * high + tall - 0.3)
        return np.roll(at, 1, 0) if across else at

    return places


def timber(body, rng, a, b, wide, high, name):
    a, b = np.asarray(a, float), np.asarray(b, float)
    way = b - a
    long = np.linalg.norm(way)
    turn = turns(np.zeros(1), np.zeros(1), np.array([np.arctan2(way[1], way[0])])) @ turns(np.array([rng.normal(0, 0.03)]), np.array([-np.arcsin(way[2] / long)]), np.zeros(1))
    box(body, name, (a + b) / 2, (long / 2, wide / 2, high / 2), turn[0], timber_places(rng, "beams", atlas.BEAM, atlas.BEAMS), rng.uniform(0.35, 0.65), 0.7, rng)


class House:
    """One house in its own directions. `frame` is a `void_town_plan.House`; its dice and its place in the plan give the form."""

    def __init__(self, frame, door=None, held=None, arm=None, plastered=0.0, fallen=None, reach=None, gable_front=False, roofless=False, much=None):
        """`held(places)` says where the ground bears a stone, `arm(places)` how far the Void's nearest arm lies; both for the pictures' own house only.
        `plastered` adds to its plaster (0.2: most of the walls) or takes from it. `fallen` (in
        halves of the house) and `reach` (cm) say where it has fallen in instead of the seed, a `reach` of 0: nowhere. `gable_front`: the door is in a gable."""
        self.frame, self.body, self.plastered = frame, Body(), plastered
        self.hx, self.hy = frame.half
        #: How many loose stones: a low wall is all torn line and may cost a fifth of a house.
        self.much = much if much is not None else 0.15 if frame.low else 1.0
        self.held = held or (lambda p: np.ones(len(p), bool))
        self.arm = arm or (lambda p: np.full(len(p), 400.0))
        # THE SAME DICE IN THE SAME ORDER as `Town.house`, so the same corner has fallen in and the same windows stand open.
        dice = np.random.default_rng(frame.seed)
        self.fallen = np.array((dice.choice((-1, 1)), dice.choice((-1, 1)))) * frame.half * dice.uniform(0.8, 1.0)
        self.reach = dice.uniform(150, 300)
        self.fallen = self.fallen if fallen is None else np.asarray(fallen, float) * frame.half
        self.reach = self.reach if reach is None else reach or -400.0
        self.roofless = roofless
        self.ridge = EAVES + self.hy * 0.86
        a, b, c, d = (np.array(v, float) * frame.half for v in ((-1, -1), (1, -1), (1, 1), (-1, 1)))
        long = [(a, b, 0, self.hx + door if door is not None and not gable_front else None), (b, c, 1, self.hy + door if door is not None and gable_front else None), (c, d, 0, None), (d, a, 1, None)]
        self.sides = [(p, q, gable, self.openings(dice, np.linalg.norm(q - p), at)) for p, q, gable, at in long]
        self.rng = np.random.default_rng(frame.seed + 9)

    @staticmethod
    def openings(rng, long, door):
        """`Town.openings`, word for word."""
        out = [] if door is None else [Opening(door - 57, door + 57, -20, 206)]
        for u in np.arange(115, long - 100, rng.uniform(165, 215)):
            u = u + rng.uniform(-18, 18)
            if all(abs(u - (o.left + o.right) / 2) > 128 for o in out) and rng.random() < 0.8 and u < long - 95:
                out.append(Opening(u - 37, u + 37, 98, 196))
        return sorted(out, key=lambda o: o.left)

    def full(self, q, gable):
        return EAVES - 34 + gable * np.clip(1 - np.abs(q[:, 1]) / self.hy, 0, 1) * (self.ridge - EAVES)

    def height(self, q, gable=0.0):
        """How high the wall stands at a place, as in `Town.house`: whole, or a stump no higher than 84 cm, and a steep torn line between."""
        flat = np.c_[self.frame.world(q), np.zeros(len(q))]
        stump = 46 + 32 * noise(flat, 95, self.frame.seed % 97) + 14 * noise(flat, 30, 6)
        if self.frame.low:
            return np.clip(stump, 14, 84)
        past = np.linalg.norm(q - self.fallen, axis=1) - self.reach + 60 * noise(flat, 90, 8)
        return np.where(past > 0, np.minimum(self.full(q, gable), 262 + 3.4 * past), np.clip(stump, 14, 84))

    def make(self):
        for side in self.sides:
            self.wall(*side)
            shift, covered = self.shift, lambda u, z: np.zeros(len(u), bool)
            for hole in side[3]:
                self.opening(*side, hole)
            if not self.frame.low:
                covered = self.plaster(*side)
            self.raised(*side, covered, shift)
            if side[2] and not self.frame.low and not self.roofless:
                self.verge(*side[:2])
        self.corners()
        if not self.frame.low and not self.roofless:
            self.roof()
        self.inside()
        return self.body

    # walls ---------------------------------------------------------------------------------------------------------------

    def wall(self, a, b, gable, holes):
        """Its two faces, the steps of its torn line, its top, and the stones that lie loose on that."""
        rng, body = self.rng, self.body
        long = np.linalg.norm(b - a)
        way = (b - a) / long
        side = np.array((-way[1], way[0]))
        shift = self.shift = rng.uniform(0, atlas.WIDE)

        def place(u, across, z):
            u, across, z = np.broadcast_arrays(*(np.asarray(v, float) for v in (u, across, z)))
            return np.c_[a + u.reshape(-1, 1) * way + across.reshape(-1, 1) * side, z.ravel()]

        def at(u):
            return a + np.asarray(u, float).reshape(-1, 1) * way

        def torn(u):
            return self.height(at(u), gable) < self.full(at(u), gable) - 5

        # THE COLUMNS: narrow where the wall is torn, as wide as it goes where it is whole.
        edges = [o.left for o in holes] + [o.right for o in holes] + ([long / 2] if gable else [])
        if gable:
            # WHERE THE SLANT CROSSES the line on which the picture of the wall begins again.
            far = self.hy * (1 - (FOOT + atlas.WALL_HIGH - EAVES + 34) / (self.ridge - EAVES))
            edges += [long / 2 - far, long / 2 + far]
        edges += [v for v in np.arange(-shift, long + OUT, atlas.WIDE) if -OUT < v < long + OUT]
        fine = np.arange(0, long, 4.0)
        gone = torn(fine)
        switch = fine[1:][gone[1:] != gone[:-1]]
        cuts = np.unique(np.r_[-OUT, edges, switch, long + OUT].round(2))
        cuts = np.r_[cuts[0], [v for p, v in zip(cuts[:-1], cuts[1:], strict=True) if v - p > 2.5 or v in np.round(edges, 2)]]
        cuts[-1] = long + OUT
        columns = []
        for left, right in zip(cuts[:-1], cuts[1:], strict=True):
            broken = bool(torn(np.clip((left + right) / 2, 0, long))[0])
            count = max(1, round((right - left) / (21.0 if broken else 130.0)))
            inner = np.linspace(left, right, count + 1)
            if broken:
                inner[1:-1] += rng.uniform(-6, 6, count - 1)
            columns += [(x, y, broken) for x, y in zip(inner[:-1], inner[1:], strict=True)]
        lines = np.r_[atlas.COURSES[:-1], atlas.COURSES + atlas.WALL_HIGH] + FOOT
        levels = sorted({o.low for o in holes if o.low > FOOT} | {o.high for o in holes} | {FOOT + atlas.WALL_HIGH})
        tops = []
        for left, right, broken in columns:
            m = np.clip((left + right) / 2, 0, long)
            if not self.held(np.c_[self.frame.world(at(m)), 0.0])[0]:
                tops.append((FOOT, FOOT, broken))
            elif broken:
                # A TORN WALL ENDS WITH A WHOLE COURSE.
                h = self.height(at(m), gable)[0] + rng.normal(0, 7)
                h = lines[max(2, int(np.searchsorted(lines, h)) - 1)]
                tops.append((h, h, broken))
            else:
                tops.append((*self.full(at(np.clip((left, right), 0, long)), gable), broken))
        inside = long - OUT + 1.5
        for (left, right, _), (high, high_, _) in zip(columns, tops, strict=True):
            if high <= FOOT:
                continue
            m = (left + right) / 2
            spans, low = [], FOOT
            for hole in holes:
                if hole.left < m < hole.right:
                    spans, low = [(FOOT, hole.low)] if hole.low > FOOT else [], hole.high
            spans.append((low, np.inf))
            turned = (m + shift) // atlas.WIDE * atlas.WIDE - shift
            for low, top in spans:
                stops = [low, *[v for v in levels if low + 1 < v < min(top, max(high, high_)) - 1], top]
                for z0, z1 in zip(stops[:-1], stops[1:], strict=True):
                    l1, r1 = min(z1, high), min(z1, high_)
                    l0, r0 = min(z0, high), min(z0, high_)
                    if l1 - l0 < 0.5 and r1 - r0 < 0.5:
                        continue
                    base = FOOT + atlas.WALL_HIGH * ((z0 - FOOT + 0.01) // atlas.WALL_HIGH)
                    panel = atlas.PANELS["wall"]
                    for face in (-1, 1):
                        x0, x1 = (left, right) if face < 0 else np.clip((left, right), OUT - 1.5, inside)
                        if x1 - x0 < 1:
                            continue
                        four = place((x0, x1, x1, x0), face * OUT, (l0, r0, r1, l1))
                        laid = panel.at(np.array((x0, x1, x1, x0)) - turned, np.array((l0, r0, r1, l1)) - base)
                        foot = np.clip(0.5 * PLAIN + PLAIN * 0.5 * (four[:, 2] - FOOT) / 60, 0, PLAIN) * (1 if face < 0 else 0.72)
                        if face < 0:
                            body.quad("wall", four, laid, foot)
                        else:
                            body.quad("wall", four[::-1], laid[::-1], foot[::-1])
            # ITS TOP, and the steps between two columns.
            four = place((left, right, right, left), (-OUT, -OUT, OUT, OUT), (high, high_, high_, high))
            body.quad("crown", four, atlas.PANELS["crown"].at(np.array((left, right, right, left)) - turned, (0, 0, 50, 50)), 0.5)
        for k in range(len(columns) + 1):
            h0 = tops[k - 1][1] if k else FOOT
            h1 = tops[k][0] if k < len(columns) else FOOT
            if abs(h0 - h1) < 1 or (k in (0, len(columns)) and self.height(at(0 if not k else long), gable)[0] > 90):
                continue
            u = columns[k][0] if k < len(columns) else columns[-1][1]
            # NOT ACROSS AN OPENING: there the frame's stones stand.
            low, high = min(h0, h1), max(h0, h1)
            four = place(u, (-OUT, OUT, OUT, -OUT), (low, low, high, high))
            # WHAT ONE SEES in a wall's torn end is its inside: two heads and rubble between them, the picture of its top set upright.
            tall = min(high - low, atlas.WIDE - 1)
            start = rng.uniform(0, atlas.WIDE - tall)
            laid = atlas.PANELS["crown"].at((start, start, start + tall, start + tall), (0, 50, 50, 0))
            z, out_ = low + rng.uniform(0, 5), 1 if h0 > h1 else -1
            while high - low > 30 and z < high - 9 and not any(o.left - 30 < u < o.right + 30 for o in holes):
                # STONES OF WHOLE COURSES still stand out of it, now of the one face, now of the other.
                h = rng.uniform(11.5, 19)
                for face in (-1, 1):
                    if rng.random() < 0.6:
                        half = np.array((rng.uniform(7, 15), rng.uniform(9, 11.3), h / 2 - 0.6))
                        flat = turns(rng.normal(0, 0.03, 1), rng.normal(0, 0.03, 1), np.arctan2(way[1], way[0]) + rng.normal(0, 0.05, 1))[0]
                        box(body, "torn step", place(u + out_ * (half[0] - 5 - 3 * rng.random()), face * 12.6, z + h / 2)[0], half, flat, stone_places(rng), rng.uniform(0.42, 0.62), 1.3, rng, ("-x" if out_ > 0 else "+x",))
                z += h
            body.quad("torn step", four if h0 > h1 else four[::-1], laid if h0 > h1 else laid[::-1], 0.42)
        # LOOSE STONES on the torn line, over each of the two faces, and rubble between them: they make its outline.
        angle = np.arctan2(way[1], way[0])
        for (left, right, broken), (high, _, _) in zip(columns, tops, strict=True):
            if not broken or high <= FOOT or right - left < 9:
                continue
            m = (left + right) / 2
            if any(o.left - 8 < m < o.right + 8 and o.low - 5 < high < o.high + 26 for o in holes):
                continue
            for face in (-1, 1):
                if rng.random() < 0.52 * self.much:
                    half = np.array((rng.uniform(0.40, 0.60) * (right - left), rng.uniform(8.5, 12), rng.uniform(5, 8.5))) * np.clip(rng.lognormal(-0.05, 0.30), 0.55, 1.6)
                    turn = turns(*(np.array([v]) for v in (rng.normal(0, 0.12), rng.normal(0, 0.12), angle + rng.normal(0, 0.33))))[0]
                    stone(body, "loose stone", rng, place(m + rng.normal(0, 2), face * (13 + rng.normal(0, 2)), high + half[2] - 1)[0], half, turn, rng.uniform(0.34, 0.6) * LOOSE)
            for _ in range(rng.integers(1, 4) if rng.random() < self.much else 0):
                half = rng.uniform(2.8, 7.0) * np.array((1.15, 0.9, 0.7))
                stone(body, "loose stone", rng, place(rng.uniform(left, right), rng.normal(0, 8), high + 0.5 * half[2])[0], half, turns(*rng.normal(0, 0.4, (2, 1)), rng.uniform(0, 6.28, 1))[0], rng.uniform(0.34, 0.56) * LOOSE, 4)

    def raised(self, a, b, gable, holes, covered, shift):
        """Some of the wall's own stones stand a little out of it: the very stone of the picture, as a body. Most of them near its upper end, where the roof's side shows them."""
        rng = self.rng
        long = np.linalg.norm(b - a)
        way = (b - a) / long
        side, angle = np.array((-way[1], way[0])), np.arctan2(way[1], way[0])
        for turned in np.arange(-shift, long, atlas.WIDE):
            for base in (FOOT, FOOT + atlas.WALL_HIGH):
                for row, cuts in enumerate(atlas.STONES):
                    low, high = atlas.COURSES[row : row + 2]
                    u, z = turned + (cuts[:-1] + cuts[1:]) / 2, base + (low + high) / 2
                    ends = (u > 6) & (u < long - 6)
                    top = np.full(len(u), -99.0)
                    top[ends] = self.height(a + u[ends, None] * way, gable)
                    luck = rng.random(len(u))
                    for k in np.nonzero((z + (high - low) / 2 < top) & (luck < np.where(top < 90, 0.36 * max(self.much, 0.5), np.where(top - z < 42, 0.50, 0.085))) & ~covered(u, np.full(len(u), z)))[0]:
                        half = (cuts[k + 1] - cuts[k]) / 2
                        if z < (-4 if top[k] < 90 else 20) or any(o.left - 16 - half < u[k] < o.right + 16 + half and o.low - 16 < z < o.high + 34 for o in holes) or not self.held(np.r_[self.frame.world((a + way * u[k])[None])[0], 0][None])[0]:
                            continue

                        def places(w, h, left=cuts[k] + 0.9, wide=2 * half - 1.8, low=low + 0.8, tall=high - low - 1.6):
                            return rect("wall", left, left + min(w, wide), low, low + min(h, tall))

                        # A STUMP'S ROWS are pushed about, so no straight line is left of them.
                        pushed = top[k] < 90
                        out = OUT + rng.uniform(1.4, 8.0 if pushed else 4.2)
                        turn = turns(rng.normal(0, 0.03, 1), rng.normal(0, 0.02, 1), angle + rng.normal(0, 0.13 if pushed else 0.04, 1))[0]
                        box(self.body, "raised stone", np.r_[a + way * u[k] - side * (out - 5), z], (half - 0.9, 5, (high - low) / 2 - 0.8), turn, places, rng.uniform(0.46, 0.66), 0.5, rng, ("+y", "-z"))

    def verge(self, a, b):
        """Single stones of uneven size along the upper edge of a gable, half under the slates: what a whole gable's outline lives from."""
        rng = self.rng
        long = np.linalg.norm(b - a)
        way = (b - a) / long
        side, angle = np.array((-way[1], way[0])), np.arctan2(way[1], way[0])
        for u in np.linspace(14, long - 14, 26) + rng.uniform(-9, 9, 26):
            q = (a + way * u)[None]
            high, full = self.height(q, 1)[0], self.full(q, 1)[0]
            if high < full - 5 or not self.held(np.r_[self.frame.world(q)[0], 0][None])[0]:
                continue
            half = np.array((rng.uniform(7, 15), rng.uniform(6, 9), rng.uniform(4.5, 8))) * np.clip(rng.lognormal(0, 0.25), 0.6, 1.5)
            at = np.r_[a + way * u - side * (OUT + rng.uniform(1, 7) - half[1]), high + rng.uniform(-9, 5)]
            stone(self.body, "verge stone", rng, at, half, turns(rng.normal(0, 0.12, 1), rng.normal(0, 0.12, 1), angle + rng.normal(0, 0.25, 1))[0], rng.uniform(0.44, 0.66), 4)

    def opening(self, a, b, gable, holes, hole):
        """`parts.frame_stones` and `Town.fill`: the stones round it, a door half open, shutters of which one hangs loose."""
        rng, body = self.rng, self.body
        way = (b - a) / np.linalg.norm(b - a)
        side, angle = np.array((-way[1], way[0])), np.arctan2(way[1], way[0])
        middle = (hole.left + hole.right) / 2
        if not self.held(np.r_[self.frame.world((a + way * middle)[None])[0], 0][None])[0]:
            return
        blocks = []
        for u, s in ((hole.left, -1), (hole.right, 1)):
            z = hole.low
            while z < hole.high - 4:
                h = min(rng.uniform(17, 31), hole.high - z)
                blocks.append(((u + s * 5, z + h / 2), (rng.uniform(9, 13), THICK / 2 + 3, h / 2 - 0.4)))
                z += h
        blocks.append(((middle, hole.high + 12), ((hole.right - hole.left) / 2 + 20, THICK / 2 + 3.5, 12.5)))
        if hole.low > 20:
            blocks.append(((middle, hole.low - 6), ((hole.right - hole.left) / 2 + 14, THICK / 2 + 8, 6)))
        flat = turns(np.zeros(1), np.zeros(1), np.array([angle]))[0]
        for (u, z), half in blocks:
            if z + half[2] < self.height((a + way * u)[None], gable)[0] + 12:
                box(body, "frame", np.r_[a + way * u + side * rng.normal(0, 0.8), z], half, flat, stone_places(rng), rng.uniform(0.5, 0.72), 0.8, rng)
        wide, high = hole.right - hole.left, hole.high - hole.low
        if self.frame.low or self.height((a + way * middle)[None], gable)[0] < hole.high:
            return

        def about_z(v):
            return turns(np.zeros(1), np.zeros(1), np.array([v]))[0]

        if hole.low < 0:
            turn = about_z(angle + rng.uniform(0.5, 1.9))
            hinge = np.r_[a + way * (hole.left + 3), 0]
            box(body, "door", hinge + turn @ (wide / 2, 3, 103), (wide / 2 - 2, 2.4, 99), turn, timber_places(rng, "planks", atlas.PLANK, atlas.PLANKS, 4), 0.45, 0.5, rng)
            for z in (45, 160):
                box(body, "door", hinge + turn @ (wide / 2, -1.2, z), (wide / 2 - 5, 1.8, 7), turn, timber_places(rng, "beams", atlas.BEAM, atlas.BEAMS), 0.4, 0.3, rng)
            box(body, "door", np.r_[a + way * middle - side * 46, 2], (68, 24, 9), about_z(angle + rng.normal(0, 0.03)), stone_places(rng), 0.6 * STEP, 1.5, rng, ("-z",))
            return
        for s in (-1, 1):
            if rng.random() < 0.25:
                continue
            swing = s * (np.pi - rng.uniform(0.05, 0.6)) if rng.random() < 0.7 else s * rng.uniform(0.3, 1.2)
            roll = rng.normal(0, 0.03) if rng.random() < 0.75 else rng.uniform(0.15, 0.4)
            hinge = np.r_[a + way * (hole.left if s < 0 else hole.right) - side * 25, (hole.low + hole.high) / 2]
            turn = about_z(angle + (0 if s < 0 else np.pi) + swing * (1 if s < 0 else 1)) @ turns(np.zeros(1), np.array([roll]), np.zeros(1))[0]
            box(body, "shutter", hinge + turn @ (wide / 4, 0, 0), (wide / 4 - 1, 1.6, high / 2 - 1), turn, timber_places(rng, "planks", atlas.PLANK, atlas.PLANKS, 2), rng.uniform(0.4, 0.6), 0.5, rng)
            for z in (-0.3, 0.3):
                box(body, "shutter", hinge + turn @ (wide / 4, -2.6, z * high), (wide / 4 - 2, 1.1, 3.4), turn, timber_places(rng, "beams", atlas.BEAM, atlas.BEAMS), 0.45, 0.2, rng, ("+y",))

    def corners(self):
        """Large pale stones up each corner, in turn long and short (`Town.house`, its quoins)."""
        rng = self.rng
        for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            corner = np.array((sx, sy)) * self.frame.half
            if not self.held(np.r_[self.frame.world(corner[None])[0], 0][None])[0]:
                continue
            z, k, top = -12.0, 0, float(self.height(corner[None])[0])
            while z < top - 12:
                h = rng.uniform(17, 26)
                half = np.array(((23, 15), (15, 23))[k % 2]) * rng.uniform(0.88, 1.1)
                at = (sx * (self.hx + 24 + 1.5 - half[0]), sy * (self.hy + 24 + 1.5 - half[1]))
                last = z + h >= top - 12
                # ITS INNER SIDES stand in the wall and are left out; an upper side is seen where the next stone is shorter.
                hidden = ("-z", "-x" if sx > 0 else "+x", "-y" if sy > 0 else "+y") if not last else ("-z",)
                box(self.body, "corner stone", (*at, z + h / 2), (*half, h / 2 - 0.3), turns(np.zeros(1), np.zeros(1), rng.normal(0, 0.01, 1))[0], stone_places(rng), rng.uniform(0.48, 0.72), 0.9, rng, hidden)
                z, k = z + h, k + 1

    def plaster(self, a, b, gable, holes):
        """`Town.plaster`: what is left of it, as plates with a broken edge 3.4 cm thick. Whole pieces are few large faces, only the edge has small ones."""
        rng, step = self.rng, atlas.WIDE / 24
        long = np.linalg.norm(b - a)
        way = (b - a) / long
        side = np.array((-way[1], way[0]))
        dice = rng.uniform(0, 1e4, 3)
        n, m = int((long + 12) / step) + 1, int((EAVES - 4) / step) + 1
        u, z = np.meshgrid(-6 + step * np.arange(n), 6 + step * np.arange(m), indexing="ij")

        def left(u, z):
            """Above 0 where there is plaster."""
            u, z = np.asarray(u, float).ravel(), np.asarray(z, float).ravel()
            flat = np.stack((u, z, 0 * u), -1) + dice
            f = noise(flat, 130, 61) + 0.42 * noise(flat, 38, 62) + 0.18 * noise(flat, 12, 63) + 0.55 * smooth(20, 190, z) - 0.36 + self.plastered
            q = a + np.clip(u, 0, long)[:, None] * way
            f = np.minimum(f, (self.height(q, gable) - 14 - z) / 30)
            for hole in holes:
                f = np.minimum(f, np.maximum(np.abs(u - (hole.left + hole.right) / 2) - (hole.right - hole.left) / 2 - 17, np.abs(z - (hole.low + hole.high) / 2) - (hole.high - hole.low) / 2 - 20) / 30)
            return np.where(self.held(np.c_[self.frame.world(q), 0 * u]), f, -1.0)

        f = left(u, z).reshape(u.shape)
        u, z, f = u.copy(), z.copy(), f.copy()
        # A CORNER NEAR THE EDGE MOVES ONTO IT, so the outline is the patch's own and not the grid's.
        best = np.full(f.shape, 0.5)
        move = np.zeros((*f.shape, 2))
        for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            i, j = np.meshgrid(np.arange(max(0, -di), n - max(0, di)), np.arange(max(0, -dj), m - max(0, dj)), indexing="ij")
            here, there = f[i, j], f[i + di, j + dj]
            share = np.where(here * there < 0, here / np.where(here == there, 1, here - there), 9)
            nearer = share < best[i, j]
            best[i, j] = np.where(nearer, share, best[i, j])
            move[i, j] = np.where(nearer[..., None], share[..., None] * np.array((di, dj)) * step, move[i, j])
        moved = best < 0.5
        u, z = u + move[..., 0], z + move[..., 1]
        inside = (f > 0) | moved
        cells = inside[:-1, :-1] & inside[1:, :-1] & inside[1:, 1:] & inside[:-1, 1:]
        whole = ~moved
        plain = cells & whole[:-1, :-1] & whole[1:, :-1] & whole[1:, 1:] & whole[:-1, 1:]
        panel, out = atlas.PANELS["plaster"], 26.6
        tone = rng.uniform(0.42, 0.62)
        # THE PICTURE COMES AGAIN after 24 of the grid's steps: there, and nowhere else, a plate is cut for it.
        first = int(rng.integers(24))

        def put(four, i):
            four = np.asarray(four, float)
            start = -6 + step * ((i + first) // 24 * 24 - first)
            laid = panel.at(np.clip(four[:, 0] - start, -atlas.RIM, atlas.WIDE + atlas.RIM), 4 + 0.68 * four[:, 1])
            self.body.quad("plaster", np.c_[a + four[:, :1] * way - side * out, four[:, 1]], laid, tone)

        free = plain.copy()
        for i in range(n - 1):
            for j in range(m - 1):
                if not free[i, j]:
                    continue
                right = i
                while right + 1 < n - 1 and free[right + 1, j] and right - i < 8 and (right + 1 + first) % 24:
                    right += 1
                high = j
                while high + 1 < m - 1 and free[i : right + 1, high + 1].all():
                    high += 1
                free[i : right + 1, j : high + 1] = False
                put([(u[p, q], z[p, q]) for p, q in ((i, j), (right + 1, j), (right + 1, high + 1), (i, high + 1))], i)
        for i, j in np.argwhere(cells & ~plain):
            put([(u[p, q], z[p, q]) for p, q in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))], i)
        # ITS EDGE.
        padded = np.pad(cells, 1)
        for (di, dj), (p, q) in {(0, -1): ((0, 0), (1, 0)), (1, 0): ((1, 0), (1, 1)), (0, 1): ((1, 1), (0, 1)), (-1, 0): ((0, 1), (0, 0))}.items():
            for i, j in np.argwhere(cells & ~padded[1 + di : n + di, 1 + dj : m + dj]):
                (u0, z0), (u1, z1) = ((u[i + s, j + t], z[i + s, j + t]) for s, t in (p, q))
                far = np.hypot(u1 - u0, z1 - z0)
                if far < 0.5:
                    continue
                four = [(*(a + v * way - side * o), h) for v, h, o in ((u0, z0, out - 3.4), (u1, z1, out - 3.4), (u1, z1, out), (u0, z0, out))]
                self.body.quad("plaster", four, panel.at((0, far, far, 0), (0, 0, 3.4, 3.4)), 0.4)
        return lambda u, z: left(u, z) > -0.06

    # roof ----------------------------------------------------------------------------------------------------------------

    def roof(self):
        """`Town.roof`: every slate is there, as its upper side, its lower edge, and its two sides where a neighbour is missing."""
        rng, body, hx, hy = self.rng, self.body, self.hx, self.hy
        slope = np.arctan2(self.ridge - EAVES, hy)
        long = (hy + OVER) / np.cos(slope)
        c, s_ = np.cos(slope), np.sin(slope)

        def place(u, s, side, lift=0.0):
            u, s, lift = np.broadcast_arrays(*(np.asarray(v, float) for v in (u, s, lift)))
            sag = 9 * (1 - (u / hx) ** 2)
            return np.stack((u, side * (s * c + lift * s_), self.ridge - s * s_ + lift * c - sag * 0.8), -1).reshape(-1, 3)

        def left(p, more=0.0):
            q = p[:, :2]
            bare = np.linalg.norm(q - self.fallen, axis=1) - self.reach * 1.12 + 70 * noise(np.c_[q, 0 * q[:, :1]], 95, 71)
            patch = noise(np.c_[q, q[:, :1] * 0 + self.frame.seed % 991], 150, 72) + 0.35 * noise(np.c_[q, 0 * q[:, :1]], 42, 73)
            world = np.c_[self.frame.world(q), p[:, 2]]
            return (bare > -more) & (patch < 0.12 + 0.62 * self.frame.whole + more / 260) & (self.arm(world) > 14 - more * 0.12) & self.held_far(world)

        self.left = left
        for side in (-1, 1):
            for u in np.arange(-hx - 8, hx + 9, 58.0):
                u += rng.normal(0, 4)
                end = long - rng.uniform(8, 20)
                a, b = place(u, 4, side, -9)[0], place(u, end, side, -9)[0]
                middle = (a + b)[None] / 2
                if not (left(middle, 150)[0] or rng.random() < 0.3):
                    continue
                broken = not left(middle, 40)[0] and rng.random() < 0.6
                if broken:
                    b = a + (b - a) * rng.uniform(0.25, 0.8)
                # ONLY WHERE ONE CAN SEE IT: a rafter under whole slates is left out.
                along = a + (b - a) * np.linspace(0, 1, 12)[:, None]
                if not left(along, -45).all():
                    timber(body, rng, a, b, 11, 13, "rafter")
            for s in np.arange(16, long, 25.0):
                for u in np.arange(-hx - 26, hx + 26, 116.0):
                    p = place(u + 58, s, side, -1.4)
                    ends = place((u, u + 29, u + 58, u + 87, u + 116), s, side)
                    if left(p, 62)[0] and not left(ends, -22).all() and rng.random() < 0.94:
                        turn = turns(np.array([-side * slope]), np.zeros(1), np.zeros(1))[0] @ turns(np.zeros(1), rng.normal(0, 0.012, 1), rng.normal(0, 0.02, 1))[0]
                        box(body, "batten", p[0], (59, 2.2, 1.5), turn, timber_places(rng, "planks", atlas.PLANK, atlas.PLANKS), rng.uniform(0.35, 0.6), 0.0, rng, ("-z", "-x", "+x"))
            self.slates(rng, side, place, left, long)
        u = np.arange(-hx - 20, hx + 22, 37.0)
        p = place(u, 0, 1, 3.5)
        there = left(p) & (rng.random(len(p)) > 0.08)
        each = atlas.WIDE / 11
        for middle in p[there]:
            for lean in (-1, 1):
                k, row = int(rng.integers(11)), int(rng.integers(2))

                def places(w, h, k=k, row=row):
                    return rect("ridge", k * each + 0.6, (k + 1) * each - 0.6, 24 * row + 1, 24 * row + (23 if h > 9 else 4))

                turn = turns(np.array([-lean * slope * 0.9]), rng.normal(0, 0.02, 1), np.zeros(1))[0]
                box(body, "ridge tile", middle + (0, lean * 8.5, 0), (19.5, 11.5, 1.7), turn, places, rng.uniform(0.5, 0.75), 0.5, rng, ("-z",))

    def held_far(self, world):
        return np.ones(len(world), bool) if not hasattr(self, "near_ground") else self.near_ground(world) > -95

    def slates(self, rng, side, place, left, long):
        body, hx, rows = self.body, self.hx, atlas.SLATE_ROWS
        panel, order = atlas.PANELS["slate"], list(rng.permutation(rows))
        for row, s in enumerate(np.arange(long - 4, 6, -atlas.SLATE_STEP)):
            # A ROW OF THE ROOF is one of the pictures' rows, begun at another slate: no stretch of it comes again within a view.
            which = order[row % rows]
            cuts = atlas.SLATES[which]
            n = len(cuts) - 1
            first = int(rng.integers(n))
            u = -hx - 30 - rng.uniform(0, 12)
            cells = []
            while u < hx + 30:
                k = (first + len(cells)) % n
                wide = cuts[k + 1] - cuts[k]
                cells.append((u, u + wide, k))
                u += wide
            edges = np.array([(x, y) for x, y, _ in cells])
            middle = edges.mean(1)
            there = left(place(middle, s, side, 1.6)) & (rng.random(len(cells)) > (0.005 if self.frame.whole > 1.2 else 0.014))
            covered = np.ones(len(cells), bool)
            upper = left(place(middle, s - atlas.SLATE_STEP, side, 1.6)) & (s > 6 + atlas.SLATE_STEP)
            covered = upper
            # TWO SLATES SIDE BY SIDE are one face here and there on a long roof; their joint is in the picture.
            paired, taken = 0.0 if hx < 400 else 0.62, -1
            for i in np.nonzero(there)[0]:
                if i == taken:
                    continue
                x0, x1, k = cells[i]
                last = k
                if i + 1 < len(cells) and there[i + 1] and covered[i] and covered[i + 1] and k + 1 < n and rng.random() < paired:
                    x1, last, taken = cells[i + 1][1], k + 1, i + 1
                mid, half = (x0 + x1) / 2, (x1 - x0) / 2 - 0.25
                slip = last == k and rng.random() < 0.04
                loose = slip or (last == k and rng.random() < 0.10)
                yaw = rng.normal(0, 0.012) + slip * np.clip(rng.normal(0, 0.16), -0.3, 0.3)
                roll, lift = rng.normal(0, 0.016), 1.6 + 1.1 * rng.random() + loose * rng.uniform(0.3, 1.1)
                # FROM ITS LOWER EDGE up to where the next row covers it, or to its own end where that row is gone.
                low, high = s + 17 + slip * rng.uniform(0, 7), s + 17 - (atlas.SLATE_STEP + 3.0 if covered[i] else 34.0)
                along = np.array((-half, half, half, -half)) if side < 0 else np.array((half, -half, -half, half))
                down = np.array((low, low, high, high)) - s
                uu, dd = along * np.cos(yaw) - (down - 17) * np.sin(yaw), 17 + along * np.sin(yaw) + (down - 17) * np.cos(yaw)
                up = lift + 0.055 * dd + roll * uu + 1.0
                top = place(mid + uu, s + dd, side, up)
                base = place(mid + uu, s + dd, side, up - 2.3)
                l, r = cuts[k] + 0.3, cuts[last + 1] - 0.3
                v0 = which * atlas.SLATE_STEP
                tone = np.clip(0.5 + rng.normal(0, 0.10) + (rng.random() < 0.05) * 0.22, 0.25, 0.8)
                corners = np.vstack((top, base))
                faces = [(0, 1, 2, 3), (4, 5, 1, 0)]
                laid = [panel.at((l, r, r, l), (v0, v0, v0 + 21, v0 + 21)), panel.at((l, r, r, l), (v0 + 0.4, v0 + 0.4, v0 + 2.4, v0 + 2.4))]
                beyond = i + 1 + last - k
                for near, a, b in ((i - 1, 3, 0), (beyond, 1, 2)) if side < 0 else ((beyond, 3, 0), (i - 1, 1, 2)):
                    if loose or not (0 <= near < len(cells)) or not there[near]:
                        faces.append((a + 4, b + 4, b, a))
                        laid.append(panel.at((l, l, l + 2, l + 2), (v0 + 21, v0, v0, v0 + 21)))
                if not covered[i]:
                    faces.append((6, 7, 3, 2))
                    laid.append(panel.at((r, l, l, r), (v0 + 1, v0 + 1, v0 + 3, v0 + 3)))
                body.add("slate", corners, faces, laid, np.r_[np.full(4, tone), np.full(4, tone * 0.7)])

    # what fell -----------------------------------------------------------------------------------------------------------

    def lie(self, body, rng, q, high, stones, small, slates):
        """Sets down what has fallen: worn blocks, broken pieces and slates, in the order of the places `q`; `high` is how deep they lie on each other there."""
        size = iter(zip(q, high, strict=True))

        def level(lean):
            return turns(rng.normal(0, lean, 1), rng.normal(0, lean, 1), rng.uniform(0, 6.28, 1))[0]

        for _, (at, up) in zip(range(stones), size, strict=False):
            half = np.array((rng.uniform(8, 18), rng.uniform(6.5, 11), rng.uniform(5.5, 9)))
            stone(body, "fallen stone", rng, (*at, half[2] * 0.6 + up * rng.random()), half, level(0.32), rng.uniform(0.38, 0.6) * FALLEN)
        for _, (at, up) in zip(range(small), size, strict=False):
            half = rng.uniform(3, 8) * np.array((1.1, 0.9, 0.75))
            stone(body, "fallen stone", rng, (*at, half[2] * 0.5 + up * rng.random()), half, level(0.4), rng.uniform(0.34, 0.58) * FALLEN, 4)
        for _, (at, up) in zip(range(slates), size, strict=False):
            row, k = int(rng.integers(atlas.SLATE_ROWS)), int(rng.integers(12))
            left, right = atlas.SLATES[row][k : k + 2]

            def places(w, h, left=left, right=right, row=row):
                return rect("slate", left + 0.4, right - 0.4, row * 21 + 0.5, row * 21 + (20 if h > 9 else 2.5))

            box(body, "fallen slate", (*at, 2.0 + up * rng.random()), (rng.uniform(7, 14), rng.uniform(8, 16), 0.9), level(0.24), places, rng.uniform(0.42, 0.75), 0.8, rng, ("-z",))

    def inside(self):
        """Stones, slates and ends of rafters on its floor below the hole. What fell outward is a piece of its own: `heap`."""
        rng, body = self.rng, self.body
        room = self.frame.half - 42
        if self.reach < 1:
            return

        def lies(q):
            return (np.abs(q) < room).all(1) & self.held(np.c_[self.frame.world(q), 0 * q[:, 0]])

        q = self.fallen * 0.72 + rng.normal(0, min(self.reach, 320) * 0.40, (400, 2))
        q = q[lies(q)]
        self.lie(body, rng, q, 22 * np.exp(-np.linalg.norm(q - self.fallen * 0.8, axis=1) / (0.5 * self.reach)), *(int(v * self.much) for v in (22, 20, 62)))
        for _ in range(5):
            at, angle = self.fallen * rng.uniform(0.3, 0.8) + rng.normal(0, 40, 2), rng.uniform(0, 6.28)
            tip = at + rng.uniform(110, 210) * np.array((np.cos(angle), np.sin(angle)))
            if lies(np.array((at, tip))).all():
                timber(body, rng, (*at, 7), (*tip, rng.uniform(7, 42)), 11, 13, "rafter")

    def heap(self, free=None):
        """What fell outward from the torn corner, over its stump and before it: thick at the wall, thin farther out. `free(places)` says where nobody walks."""
        rng, body = np.random.default_rng(self.frame.seed + 31), Body()
        t = rng.uniform(0, 4, 2600)
        k, s = t.astype(int), 2 * (t % 1) - 1
        edge = np.stack((np.choose(k, (s, np.ones_like(s), s, -np.ones_like(s))), np.choose(k, (-np.ones_like(s), s, np.ones_like(s), s))), 1) * self.frame.half
        away = np.sign(edge) * (np.abs(edge) / self.frame.half > 0.999)
        far = np.abs(rng.normal(0, 52, len(t)))
        q = edge + away * (30 + far)[:, None] + rng.normal(0, 16, (len(t), 2))
        gone = self.height(edge) < 90
        world = np.c_[self.frame.world(q), 0 * t]
        good = gone & self.held(world) & (np.ones(len(t), bool) if free is None else free(world)) & (rng.random(len(t)) < 0.35 + 0.65 * np.exp(-far / 50))
        self.lie(body, rng, q[good], 30 * np.exp(-far[good] / 28), 42, 46, 105)
        return body


def of_picture_1(near=None, held=None, arm=None):
    """The house on the left of the first approved picture."""
    plan = planning.make_plan(4)
    frame = plan.houses[5]
    made = House(frame, planning.door_of(frame), held, arm, 0.2)
    if near is not None:
        made.near_ground = near
    return plan, frame, made.make()


if __name__ == "__main__":
    _, which, body_ = of_picture_1()
    corners_, faces_, tone_, laid_ = body_.all()
    print("half", which.half.round(), "triangles", 2 * len(faces_), dict(body_.count))
    print("box", corners_.min(0).round(), corners_.max(0).round(), "pictures used", laid_.min((0, 1)).round(1), laid_.max((0, 1)).round(1))
