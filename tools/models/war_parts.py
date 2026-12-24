"""What War's machines are put together from: beams, bands with rivets, pots and wheels, rope, chain, blades, torn cloth, heaps of earth.

Plain numpy, no Blender, so that a test can count triangles and measure sizes. Lengths are centimeters, z is up, a machine looks along +x.
A `Pile` collects parts. No two parts it makes are alike: every one draws its own dents, chips, grain and shade from the pile's own seed.

What each corner of a face carries: its place in the shared pictures (`war_surfaces.py`), and a colour: red how far it is from the end that
is held (cloth and rope sway by it), green 1 on a worn edge, blue the part's own shade.
"""

from __future__ import annotations

import numpy as np
from field import sides_for
from war_surfaces import EDGE, LONG_CM, STRIPS


def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def turn(points, axis, degrees, about=(0, 0, 0)):
    """Points turned about a line."""
    k, a = unit(axis), np.radians(degrees)
    p = np.asarray(points, float) - about
    return p * np.cos(a) + np.cross(k, p) * np.sin(a) + k * (p @ k)[..., None] * (1 - np.cos(a)) + about


def smooth_way(points, count):
    """`count` places, evenly spaced, on a soft curve through the points."""
    p = np.asarray(points, float)
    if len(p) == 2:
        return p[0] + (p[1] - p[0]) * np.linspace(0, 1, count)[:, None]
    q = np.vstack((2 * p[0] - p[1], p, 2 * p[-1] - p[-2]))
    t = np.linspace(0, len(p) - 1, 16 * len(p))
    k = np.minimum(t.astype(int), len(p) - 2)
    s = (t - k)[:, None]
    a, b, c, d = (q[k + j] for j in range(4))
    fine = 0.5 * (2 * b + (c - a) * s + (2 * a - 5 * b + 4 * c - d) * s**2 + (3 * b - a - 3 * c + d) * s**3)
    far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(fine, axis=0), axis=1))))
    return np.stack([np.interp(np.linspace(0, far[-1], count), far, fine[:, j]) for j in range(3)], 1)


def frames(way, up=(0, 0, 1), closed=False):
    """For every place on a way: ahead, side and top, each one long and square to the others. `up` may differ from place to place."""
    way = np.asarray(way, float)
    ahead = unit(np.roll(way, -1, 0) - np.roll(way, 1, 0)) if closed else unit(np.gradient(way, axis=0))
    side = unit(np.cross(np.broadcast_to(np.asarray(up, float), way.shape), ahead))
    return ahead, side, np.cross(ahead, side)


#: The corners of a section with cut edges, as shares of half the width and height, and how much of the cut each takes.
CUT = np.array([(1, -1, 0, 1), (1, 1, 0, -1), (1, 1, -1, 0), (-1, 1, 1, 0), (-1, 1, 0, -1), (-1, -1, 0, 1), (-1, -1, 1, 0), (1, -1, -1, 0)], float)
CUT_WEAR = (0, 1, 0, 1, 0, 1, 0, 1)


class Pile:
    #: Whether what is round keeps to the owner's rule: no edge further than 2 mm from the true circle (`field.sides_for`).
    fine = False

    def __init__(self, seed):
        self.rng = np.random.default_rng(seed)
        #: Every round thing in here: its radius and how many sides a full circle of it has. A test reads this.
        self.circles = []
        #: While this is set, a circle's corners stand outside it as far as the middles of its edges stand inside: half the sides keep to the same 2 mm.
        self.astride = False
        self.circles_astride = []
        self.corners, self.faces, self.places, self.colours, self.count = [], [], [], [], 0

    def sides(self, radius, wanted=0):
        """How many sides a circle of this radius gets, and the note of it for the test."""
        if self.astride:
            many = max(wanted, sides_for(radius, 0.4))
            self.circles_astride.append((float(radius), many))
            return many
        many = max(wanted, sides_for(radius)) if self.fine else wanted
        self.circles.append((float(radius), many))
        return many

    # the ground of everything ------------------------------------------------------------------------------------

    def add(self, corners, faces, places, held=None, wear=None, shade=None):
        """`places` are, for each face, its corners' places in the pictures; `held` one number for each corner; `wear` one for each face.

        `shade`, one number for each corner, makes it darker or lighter; without it the whole piece takes a chance one."""
        shade = np.full(len(corners), self.rng.uniform()) if shade is None else np.asarray(shade, float)
        for k, face in enumerate(faces):
            self.faces.append(tuple(int(j) + self.count for j in face))
            self.places.append(np.asarray(places[k], float))
            red = np.zeros(len(face)) if held is None else np.asarray(held, float)[list(face)]
            green = 0.0 if wear is None else float(wear[k])
            self.colours.append(np.column_stack((red, np.full(len(face), green), shade[list(face)], np.ones(len(face)))))
        self.corners.append(np.asarray(corners, float))
        self.count += len(corners)

    def done(self):
        return np.vstack(self.corners), self.faces, self.places, self.colours

    def triangles(self):
        return sum(len(f) - 2 for f in self.faces)

    def size(self):
        c = np.vstack(self.corners)
        return c.min(0), c.max(0)

    # what no one can see -----------------------------------------------------------------------------------------

    def samples(self, step=1.2):
        """Points strewn over every face: where they lie, which way the face looks, and whose they are."""
        points, whose, corners = [], [], np.vstack(self.corners)
        for number, face in enumerate(self.faces):
            for k in range(1, len(face) - 1):
                whose.append(number)
                points.append((face[0], face[k], face[k + 1]))
        three, whose = corners[np.array(points)], np.array(whose)
        # ITS LONGEST SIDE FIRST: rows of points along it, and as many rows as the triangle is high.
        sides = np.linalg.norm(np.roll(three, -1, 1) - three, axis=2)
        first = sides.argmax(1)
        three = three[np.arange(len(three))[:, None], (first[:, None] + (0, 1, 2)) % 3]
        normal = np.cross(three[:, 1] - three[:, 0], three[:, 2] - three[:, 0])
        double = np.linalg.norm(normal, axis=1)
        normal /= double[:, None] + 1e-9
        along = np.clip(np.ceil(sides.max(1) / step).astype(int), 1, 400)
        high = np.clip(np.ceil(double / (sides.max(1) + 1e-9) / step).astype(int), 1, 200)
        at, look, owner = [], [], []
        for n, m in np.unique(np.column_stack((along, high)), axis=0):
            of = np.flatnonzero((along == n) & (high == m))
            s, up = ((np.arange(k) + 0.5) / k for k in (n, m))
            s, up = (one.ravel() for one in np.meshgrid(s, up, indexing="ij"))
            a, b, c = (three[of, k][:, None] for k in range(3))
            at.append(((1 - up)[None, :, None] * (a + s[None, :, None] * (b - a)) + up[None, :, None] * c).reshape(-1, 3))
            look.append(np.repeat(normal[of], len(s), 0))
            owner.append(np.repeat(whose[of], len(s)))
        return np.concatenate(at), np.concatenate(look), np.concatenate(owner)

    def drop_unseen(self, *others, step=1.2, until=None):
        """Faces that nobody can see from the side or from above are left out: the underside of a floor, the back of a board that lies on another.

        It looks at the pile from 56 sides, from a little above it to right over it. `others` stand before it and hide it too. Whatever is in doubt stays. With `until` only the faces before that one can go."""
        at, look, owner = self.samples(step)
        views, points = np.zeros(len(self.faces)), np.bincount(owner, minlength=len(self.faces))
        cover = np.concatenate([at, *(one.samples(step)[0] for one in others)])
        for up, many in ((10, 16), (25, 14), (42, 12), (62, 8), (82, 6)):
            for turned in np.arange(many) / many * 2 * np.pi + np.radians(up):
                e = np.radians(up)
                way = np.array((np.cos(turned) * np.cos(e), np.sin(turned) * np.cos(e), np.sin(e)))
                one = np.array((-np.sin(turned), np.cos(turned), 0.0))
                two = np.cross(way, one)
                flat = np.stack((cover @ one, cover @ two), 1)
                low = flat.min(0)
                cell = ((flat - low) / step).astype(int)
                wide = cell[:, 0].max() + 1
                cell = cell[:, 0] + cell[:, 1] * wide
                near = np.full(cell.max() + 1, -np.inf)
                deep = cover @ way
                np.maximum.at(near, cell, deep)
                facing = look @ way
                # A FACE seen aslant reaches through many depths inside one cell.
                slack = 0.5 + 1.5 * step * np.sqrt(1 - np.minimum(facing, 1) ** 2) / np.maximum(facing, 0.12)
                good = (facing > 0.03) & (deep[: len(at)] > near[cell[: len(at)]] - slack)
                views += np.bincount(owner[good], minlength=len(self.faces))
        # A GLIMPSE of less than a twelfth of a face, from two or three of the 56 sides, is not worth its triangles.
        seen = views > np.maximum(1, 0.2 * points)
        if until is not None:
            seen[until:] = True
        for name in ("faces", "places", "colours"):
            setattr(self, name, [one for one, keep in zip(getattr(self, name), seen, strict=True) if keep])
        if getattr(self, "round", None):
            number = np.cumsum(seen) - 1
            self.round = {int(number[k]) for k in self.round if seen[k]}
        used = np.unique([j for face in self.faces for j in face])
        new = np.zeros(self.count, int)
        new[used] = np.arange(len(used))
        self.faces = [tuple(int(new[j]) for j in face) for face in self.faces]
        self.corners, self.count = [np.vstack(self.corners)[used]], len(used)
        if getattr(self, "looks", None):
            self.looks = [np.vstack(self.looks)[used]]

    @staticmethod
    def strip(surface):
        """A strip's lower end in the picture, and how many cm of it may be used."""
        low, high = STRIPS[surface]
        return low + EDGE, (high - low - 2 * EDGE) * LONG_CM

    def flat(self, points, surface):
        """The places in the pictures of a flat face, laid on as it is and made smaller only when the strip is too low for it."""
        p = np.asarray(points, float)
        middle = p.mean(0)
        normal = unit(np.cross(p - middle, np.roll(p, -1, 0) - middle).sum(0))
        one = unit(np.cross(normal, (0, 0, 1) if abs(normal[2]) < 0.9 else (1, 0, 0)))
        q = np.column_stack(((p - middle) @ one, (p - middle) @ np.cross(normal, one)))
        low, tall = self.strip(surface)
        q *= min(1.0, tall / max(np.ptp(q[:, 1]), 1e-6))
        free = tall - np.ptp(q[:, 1])
        # END GRAIN has its heart in the middle of every 20 cm.
        up, along = (tall / 2, 10 + 20 * self.rng.integers(10)) if surface == "oak_end" else (-q[:, 1].min() + free * self.rng.uniform(), self.rng.uniform(0, 200))
        return np.column_stack(((q[:, 0] + along) / LONG_CM, low + (q[:, 1] + up) / LONG_CM))

    def loft(self, rings, surface, ends=None, own_sides=False, wear=None, closed=False, held=None, wrap=False, seen_from=None):
        """A skin over rings of corners that run counterclockwise seen from the far end. `ends`: the surface of the two ends, or None for open.

        `own_sides` gives each side its own piece of the picture, as sawn wood has it; `wrap` lays the strip exactly once round, as rope needs.
        `seen_from` is an axis: where the skin runs across it rather than along it, as on a lid, the picture is laid on from that side.
        """
        rings = np.asarray(rings, float)
        many, around = rings.shape[:2]
        low, tall = self.strip(surface)
        far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(np.vstack((rings, rings[:1])).mean(1), axis=0), axis=1))))
        wide = np.linalg.norm(np.roll(rings, -1, 1) - rings, axis=2).max(0)
        start = self.rng.uniform(0, LONG_CM)
        if wrap:
            foot = np.arange(around) / around * tall
            head = foot + tall / around
        elif own_sides:
            wide = np.minimum(wide, tall)
            foot = self.rng.uniform(0, 1, around) * (tall - wide)
            head = foot + wide
        else:
            edge = np.concatenate(([0], np.cumsum(wide))) + self.rng.uniform(0, tall)
            edge = tall - np.abs(edge % (2 * tall) - tall)
            foot, head = edge[:-1], edge[1:]
        if seen_from is not None:
            one = unit(np.cross(seen_from, (0.2, 0.9, 0.3)))
            plan = np.stack((rings @ one, rings @ np.cross(seen_from, one)), -1)
            plan -= plan.reshape(-1, 2).min(0)
            plan = plan * min(1.0, tall / plan[..., 1].max()) + (self.rng.uniform(0, 200), 0)
            plan = plan / LONG_CM + (0, low)
            thick = np.linalg.norm(rings - rings.mean(1, keepdims=True), axis=2).mean(1)
            across = np.abs(np.diff(thick)) > np.abs(np.diff(rings.mean(1) @ np.asarray(seen_from, float)))
        faces, places, worn = [], [], []
        for i in range(many if closed else many - 1):
            below, above = i * around, (i + 1) % many * around
            u, v = (start + far[i]) / LONG_CM, (start + far[i + 1]) / LONG_CM
            for j in range(around):
                k = (j + 1) % around
                faces.append((below + j, below + k, above + k, above + j))
                a, b = low + foot[j] / LONG_CM, low + head[j] / LONG_CM
                if seen_from is not None and across[i]:
                    places.append((plan[i, j], plan[i, k], plan[(i + 1) % many, k], plan[(i + 1) % many, j]))
                else:
                    places.append(((u, a), (u, b), (v, b), (v, a)))
                worn.append(0 if wear is None else wear[j])
        if ends and not closed:
            for ring in (range(around - 1, -1, -1), range((many - 1) * around, many * around)):
                faces.append(tuple(ring))
                places.append(self.flat(rings.reshape(-1, 3)[list(ring)], ends))
                worn.append(0)
        self.add(rings.reshape(-1, 3), faces, places, None if held is None else np.repeat(held, around), worn)

    # wood and iron -----------------------------------------------------------------------------------------------

    def beam(self, points, wide, high, up=(0, 0, 1), surface="oak", ends="oak_end", cut=1.3, every=15, rough=0.35, chips=0.25):
        """A sawn beam along a way, with cut and chipped edges. `wide` and `high` are single numbers or one at each given point."""
        long = np.linalg.norm(np.diff(np.asarray(points, float), axis=0), axis=1).sum()
        count = max(2, int(round(long / every)) + 1)
        way = smooth_way(points, count)
        ahead, side, top = frames(way, up)
        at = np.linspace(0, 1, count)
        size = np.stack([np.interp(at, np.linspace(0, 1, np.size(a)), np.atleast_1d(np.asarray(a, float))) for a in (wide, high)], 1) / 2
        # THE ENDS are cut too: a second, smaller ring a little beyond.
        lip = min(cut * 0.8, long / 5)
        way = np.vstack((way[0], way, way[-1]))
        way[1] += ahead[0] * lip
        way[-2] -= ahead[-1] * lip
        ahead, side, top = (np.vstack((a[:1], a, a[-1:])) for a in (ahead, side, top))
        size = np.vstack((size[0] - lip * 0.7, size, size[-1] - lip * 0.7))
        n = len(way)
        bite = cut * self.rng.uniform(0.55, 1.35, (n, 4))
        bite = np.where(self.rng.uniform(size=(n, 4)) < chips, bite * self.rng.uniform(1.4, 2.6, (n, 4)), bite)
        bite = np.minimum(np.repeat(bite, 2, 1), size.min(1, keepdims=True) * 0.8)
        across = CUT[:, 0] * size[:, :1] + CUT[:, 2] * bite + self.rng.uniform(-rough, rough, (n, 8))
        upward = CUT[:, 1] * size[:, 1:] + CUT[:, 3] * bite + self.rng.uniform(-rough, rough, (n, 8))
        rings = way[:, None] + across[..., None] * side[:, None] + upward[..., None] * top[:, None]
        rings[[0, -1]] += (ahead[[0, -1]] * self.rng.uniform(-rough, rough, (2, 1)))[:, None]
        self.loft(rings, surface, ends or surface, own_sides=True, wear=CUT_WEAR)

    def iron(self, points, wide, high, up=(0, 0, 1), cut=0.35, every=9, rough=0.13, surface="iron", **more):
        """A forged bar or plate."""
        self.beam(points, wide, high, up, surface, surface, cut, every, rough, 0.12, **more)

    def sheet(self, middle, one, two, wide, high, thick=1.0, rivets=(3, 2), surface="iron"):
        """A riveted plate: `one` and `two` are the directions of its width and its height. It shows its rivets on the side of `one` x `two`."""
        middle, one, two = np.asarray(middle, float), unit(one), unit(two)
        out = np.cross(one, two)
        self.iron([middle - two * high / 2, middle + two * high / 2], wide, thick, out, 0.4, 24, 0.35, surface)
        for i in range(rivets[0]):
            for j in range(rivets[1]):
                off = [(k / max(n - 1, 1) - 0.5) * (s - 5) for k, n, s in ((i, rivets[0], wide), (j, rivets[1], high))]
                self.rivet(middle + one * off[0] + two * off[1] + out * thick / 2, out, 1.5, 3)

    def rivet(self, at, out, radius=1.1, sides=5):
        out = unit(out)
        sides = self.sides(radius, sides)
        one = unit(np.cross(out, (0.3, 0.5, 0.81)))
        a = np.arange(sides) / sides * 2 * np.pi + self.rng.uniform(0, 1)
        ring = np.cos(a)[:, None] * one + np.sin(a)[:, None] * np.cross(out, one)
        lean = out + self.rng.uniform(-0.12, 0.12, 3)
        head = np.asarray(at) + lean * radius * 0.6 + ring * radius * 0.6
        # THIRTEEN TRIANGLES, and seven with three `sides` for plates that carry many: there are more rivets on these machines than anything
        # else, and their undersides are never seen.
        first = self.count
        self.loft([np.asarray(at) - out * 0.2 + ring * radius, head], "iron", wear=[1] * sides)
        self.faces.append(tuple(range(first + sides, first + 2 * sides)))
        self.places.append(self.flat(head, "iron"))
        self.colours.append(np.repeat(self.colours[-1][:1], sides, 0))

    def band(self, at, ahead, wide, high, long=5.0, thick=0.7, up=(0, 0, 1), rivets=1, surface="iron", nailed=(0, 1, 2, 3)):
        """An iron band round a beam, with rivets on those of its four sides (two beside, above, below) that are `nailed`."""
        at = np.asarray(at, float) + unit(ahead) * self.rng.uniform(-0.5, 0.5)
        ahead, side, top = (a[0] for a in frames([at, at + unit(ahead)], up))
        tilt = self.rng.uniform(-0.05, 0.05)
        rings = []
        for along, more in ((-0.5, -0.4), (-0.44, 1.0), (0.44, 1.0), (0.5, -0.4)):
            grow = thick * more + self.rng.uniform(-0.1, 0.1, 8)
            rings.append(at + ahead * along * long + (CUT[:, 0] * (wide / 2 + grow) + CUT[:, 2])[:, None] * side
                         + (CUT[:, 1] * (high / 2 + grow) + CUT[:, 3])[:, None] * top + (CUT[:, 0] * wide * tilt)[:, None] * ahead)
        self.loft(rings, surface, None, own_sides=True, wear=[0.5, 1] * 4)
        four = ((side, wide, high), (-side, wide, high), (top, high, wide), (-top, high, wide))
        for face, half, reach in (four[k] for k in nailed):
            other = np.cross(ahead, face)
            for k in range(rivets):
                off = (k + 0.5) / rivets - 0.5
                self.rivet(at + face * (half / 2 + thick) + other * off * reach * 0.8 + ahead * self.rng.uniform(-0.6, 0.6), face)

    def turned(self, start, axis, profile, surface="iron", around=16, dents=0.02, ends=True, wear=None, squash=1.0):
        """A round body: `profile` holds (how far along the axis, how thick) from one end to the other."""
        axis = unit(axis)
        one = unit(np.cross(axis, (0, 0, 1) if abs(axis[2]) < 0.9 else (0, 1, 0)))
        two = np.cross(axis, one)
        around = self.sides(max(thick for _, thick in profile), around)
        a = np.arange(around) / around * 2 * np.pi
        lean = self.rng.uniform(0, 7, 4)
        rings = []
        for along, thick in profile:
            wave = np.sin(2 * a + lean[0] + along * 0.11) + np.sin(3 * a + lean[1] - along * 0.17) + 0.7 * np.sin(5 * a + lean[2] + along * 0.3)
            r = thick * (1 + dents * (0.5 * wave + self.rng.uniform(-0.6, 0.6, around)))
            rings.append(np.asarray(start) + axis * along + (np.cos(a) * r)[:, None] * one + (np.sin(a) * r * squash)[:, None] * two)
        self.loft(rings, surface, surface if ends else None, wear=None if wear is None else [wear] * around, seen_from=axis)

    def hoop(self, middle, axis, radius, wide, high, around=20, surface="iron", rough=0.2):
        """A flat iron ring: `wide` from inside to outside, `high` along its axis."""
        axis = unit(axis)
        one = unit(np.cross(axis, (0, 1, 0) if abs(axis[1]) < 0.9 else (1, 0, 0)))
        around = self.sides(radius + wide / 2, around)
        a = -np.arange(around) / around * 2 * np.pi
        out = np.cos(a)[:, None] * one + np.sin(a)[:, None] * np.cross(axis, one)
        c = min(wide, high) * 0.22
        across = CUT[:, 0] * wide / 2 + CUT[:, 2] * c + self.rng.uniform(-rough, rough, (around, 8))
        upward = CUT[:, 1] * high / 2 + CUT[:, 3] * c + self.rng.uniform(-rough, rough, (around, 8))
        rings = np.asarray(middle) + (radius + across)[..., None] * out[:, None] + upward[..., None] * axis
        self.loft(rings, surface, None, own_sides=True, wear=CUT_WEAR, closed=True)

    # rope, chain, leather ----------------------------------------------------------------------------------------

    def rope(self, points, radius=1.4, around=6, every=6.0, count=None, surface="rope", closed=False, sway=False, soft=0.06):
        way = np.asarray(points, float)
        if not closed:
            long = np.linalg.norm(np.diff(way, axis=0), axis=1).sum()
            way = smooth_way(way, count or max(2, int(long / every) + 1))
        ahead = unit(np.roll(way, -1, 0) - np.roll(way, 1, 0)) if closed else unit(np.gradient(way, axis=0))
        # THE FRAME IS CARRIED ALONG, so that a rope through a tight bend does not twist on itself.
        side = [unit(np.cross(ahead[0], (0.31, 0.2, 0.93) if abs(ahead[0][2]) < 0.9 else (1, 0.1, 0)))]
        for d in ahead[1:]:
            side.append(unit(side[-1] - d * (side[-1] @ d)))
        side = np.array(side)
        around = self.sides(radius, around)
        a = np.arange(around) / around * 2 * np.pi
        r = radius * (1 + self.rng.uniform(-soft, soft, (len(way), around)))
        rings = way[:, None] + (np.cos(a) * r)[..., None] * side[:, None] + (np.sin(a) * r)[..., None] * np.cross(ahead, side)[:, None]
        held = np.linspace(0, 1, len(way)) if sway else None
        self.loft(rings, surface, None if closed else surface, wrap=surface == "rope", closed=closed, held=held)

    def coil(self, start, axis, long, radius, turns, thick=1.3, around=5, steps=10, wide=None, up=(0, 0, 1)):
        """Rope wound round a post or a drum. With `wide` (two numbers) it lies round a beam of that size, `up` being the beam's own up."""
        if not wide:
            steps = self.sides(radius + thick, steps)
        axis = unit(axis)
        side = unit(np.cross(up if abs(unit(up) @ axis) < 0.9 else (0, 1, 0), axis))
        top = np.cross(axis, side)
        n = int(turns * steps) + 1
        a = np.linspace(0, turns * 2 * np.pi, n) + self.rng.uniform(0, 6)
        x, y = np.cos(a), np.sin(a)
        if wide:
            grow = np.maximum(np.abs(x), np.abs(y)) ** 0.8
            x, y = x / grow * (wide[0] / 2 + thick * 0.6), y / grow * (wide[1] / 2 + thick * 0.6)
        else:
            x, y = x * radius, y * radius
        along = np.linspace(0, long, n) + self.rng.uniform(-0.25, 0.25, n)
        way = np.asarray(start) + along[:, None] * axis + x[:, None] * side + y[:, None] * top
        self.rope(way, thick, around, count=n)

    def chain(self, points, link=7.0, thick=0.8, around=5):
        long = np.linalg.norm(np.diff(np.asarray(points, float), axis=0), axis=1).sum()
        way = smooth_way(points, max(2, int(round(long / (link * 0.72))) + 1))
        ahead, side, top = frames(way)
        a = np.arange(10) / 10 * 2 * np.pi
        for k in range(len(way) - 1):
            middle, other = (way[k] + way[k + 1]) / 2, unit((side if k % 2 else top)[k] + self.rng.uniform(-0.25, 0.25, 3))
            self.rope(middle + (np.cos(a) * link / 2)[:, None] * ahead[k] + (np.sin(a) * link * 0.29)[:, None] * other, thick, around,
                      surface="iron", closed=True)

    # blades ------------------------------------------------------------------------------------------------------

    def blade(self, points, wide, thick=1.0, edge=(0, 1, 0), count=9, both=False, nicks=0.05, surface="steel"):
        """A blade along a way, its cutting edge toward `edge`; `wide` one number at each given point. With `both` it cuts on both sides."""
        way = smooth_way(points, count)
        ahead = unit(np.gradient(way, axis=0))
        out = np.broadcast_to(np.asarray(edge, float), way.shape)
        out = unit(out - ahead * (out * ahead).sum(1, keepdims=True))
        flat = np.cross(ahead, out)
        w = np.interp(np.linspace(0, 1, count), np.linspace(0, 1, len(wide)), wide)
        bitten = w * (1 - np.abs(self.rng.normal(0, nicks, count)))
        t = thick * np.clip(w / max(wide), 0.25, 1) / 2
        zero = np.zeros(count)
        if both:
            section = ((bitten / 2, zero), (zero, t), (-w / 2 * (1 - np.abs(self.rng.normal(0, nicks, count))), zero), (zero, -t))
            wear = (1, 1, 1, 1)
        else:
            section = ((bitten * 0.62, zero), (w * 0.12, t), (-w * 0.38, t), (-w * 0.38, -t), (w * 0.12, -t))
            wear = (1, 0, 0.5, 0, 1)
        rings = np.stack([way + x[:, None] * out + y[:, None] * flat for x, y in section], 1)
        self.loft(rings, surface, surface, own_sides=True, wear=wear)

    # earth and cloth ---------------------------------------------------------------------------------------------

    def clod(self, at, size, surface="earth", flat=0.75):
        g = (1 + 5**0.5) / 2
        c = unit(np.array([(-1, g, 0), (1, g, 0), (-1, -g, 0), (1, -g, 0), (0, -1, g), (0, 1, g), (0, -1, -g), (0, 1, -g), (g, 0, -1), (g, 0, 1),
                           (-g, 0, -1), (-g, 0, 1)], float))
        f = ((0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8), (3, 9, 4),
             (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1))
        c = turn(c * self.rng.uniform(0.6, 1.25, (12, 1)) * self.rng.uniform(0.7, 1.3, 3) * size, self.rng.normal(size=3), self.rng.uniform(0, 360))
        c = c * (1, 1, flat) + at
        self.add(c, f, [self.flat(c[list(k)], surface) for k in f])

    def heap(self, middle, radius, high, around=18, clods=10, hole=0.0):
        """Broken earth thrown up round something that was driven into the floor. Its edge lies a little under the floor."""
        a = np.arange(around) / around * 2 * np.pi
        reach = radius * (1 + 0.28 * np.sin(2 * a + self.rng.uniform(0, 6)) * self.rng.uniform(0.4, 1) + self.rng.uniform(-0.2, 0.2, around))
        rings = []
        for share, up in ((1.0, -0.12), (0.74, 0.34), (0.44, 0.86), (0.12, 1.0)):
            r = np.maximum(reach * share * (1 + self.rng.uniform(-0.12, 0.12, around)), hole)
            rings.append(np.column_stack((np.cos(a) * r, np.sin(a) * r, high * up * (1 + self.rng.uniform(-0.3, 0.3, around)) * (up > 0) - 1.5 * (up < 0))))
        rings = np.array(rings) + middle
        corners, faces = rings.reshape(-1, 3), []
        for i in range(3):
            faces += [(i * around + j, i * around + (j + 1) % around, (i + 1) * around + (j + 1) % around, (i + 1) * around + j) for j in range(around)]
        faces.append(tuple(range(3 * around, 4 * around)))
        # LAID ON FROM ABOVE, because a heap is no round body: the picture would run in circles.
        low, tall = self.strip("earth")
        u = (corners[:, 0] + self.rng.uniform(0, 200)) / LONG_CM
        v = low + (tall - np.abs((corners[:, 1] + 300) % (2 * tall) - tall)) / LONG_CM
        self.add(corners, faces, [np.column_stack((u[list(f)], v[list(f)])) for f in faces])
        for _ in range(clods):
            b, r = self.rng.uniform(0, 2 * np.pi), radius * self.rng.uniform(0.35, 1.25)
            size = self.rng.uniform(0.08, 0.2) * radius
            self.clod(np.asarray(middle) + (np.cos(b) * r, np.sin(b) * r, max(0.0, high * (0.9 - r / radius)) + size * 0.25), size)

    def cloth(self, left, right, long, strips=6, rows=14, sag=4.0, folds=5.0, ragged=0.5, surface="cloth"):
        """Torn cloth hanging from a line between two points: strips that hold together above and part below, each torn off at its own length."""
        left, right = np.asarray(left, float), np.asarray(right, float)
        wide = np.linalg.norm(right - left)
        out = unit(np.cross(right - left, (0, 0, 1)))
        cuts = np.concatenate(([0], np.cumsum(self.rng.uniform(0.45, 1.7, strips))))
        cuts /= cuts[-1]
        part = self.rng.uniform(0.25, 0.8, strips + 1)
        ends = 1 - ragged * self.rng.uniform(0, 1, strips) ** 1.4
        lean = self.rng.uniform(0, 6, 3)
        u0, (low, tall) = self.rng.uniform(0, 200), self.strip(surface)

        def spot(s, d):
            """Where the cloth's point lies: `s` from left to right, `d` cm below the line."""
            hang = sag * np.sin(np.pi * s) * (0.4 + 0.6 * np.abs(np.sin(np.pi * 4 * s)))
            wave = folds * (0.35 + 0.65 * d / long) * (np.sin(s * 11 + lean[0] + d * 0.012) + 0.5 * np.sin(s * 23 + lean[1] - d * 0.03))
            return left + (right - left) * s + out * (wave + 0.10 * d * np.sin(s * 3 + lean[2])) - np.array((0, 0, d + hang))

        for k in range(strips):
            a, b, end = cuts[k], cuts[k + 1], long * ends[k]
            columns = 4
            grid, held, uv = [], [], []
            fray = self.rng.uniform(-1, 1, (rows, 2)) * 0.03
            tips = end * (1 - self.rng.uniform(0, 0.3, columns))
            twist = self.rng.uniform(-7, 7)
            for i in range(rows):
                share = i / (rows - 1)
                loose = [max(0.0, share * end / long - part[k + e]) for e in (0, 1)]
                lo = a + (loose[0] > 0) * (0.012 + 0.10 * loose[0] + fray[i, 0])
                hi = b - (loose[1] > 0) * (0.012 + 0.10 * loose[1] + fray[i, 1])
                for j in range(columns):
                    s, d = lo + (hi - lo) * j / (columns - 1), share * tips[j] if i == rows - 1 else share * end * 0.95
                    away = max(loose) * twist * (j / (columns - 1) - 0.5) * 3 + max(loose) * twist
                    grid.append(spot(s, d) + out * away)
                    held.append(d / long)
                    # THE CLOTH'S LENGTH runs along the strip of the picture, its width across it.
                    uv.append(((u0 + d) / LONG_CM, low + (tall - abs((s * wide) % (2 * tall) - tall)) / LONG_CM))
            uv = np.array(uv)
            faces = [(i * columns + j, i * columns + j + 1, (i + 1) * columns + j + 1, (i + 1) * columns + j) for i in range(rows - 1) for j in range(columns - 1)]
            # LIGHTER TOWARD ITS LOWER END, which turns away from the lamp and would look black on a dark floor.
            self.add(grid, faces, [uv[list(f)] for f in faces], held, shade=np.minimum(0.22 + 0.36 * self.rng.uniform() + 0.6 * np.array(held), 1))
