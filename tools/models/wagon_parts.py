"""What a wagon is built from, each piece as a carpenter, a cooper, a wheelwright or a smith makes it: a thing of its own, with thickness and narrow round edges.

Numbers only, no Blender. Lengths are centimetres, z is up. `Stack` is War's `Pile` in the wagon's own pictures (`wagon_surfaces.py`).
WHAT IS ROUND keeps to the owner's rule of 2026-12-23: no edge lies further than 2 mm from the true circle (`field.sides_for`).
"""

from __future__ import annotations

import numpy as np
from wagon_surfaces import EDGE, LONG_CM, STRIPS
from war_parts import Pile, turn, unit

AHEAD, LEFT, UP = np.eye(3)
#: A board's section, seen from its far end: right side, top, left side, bottom, with the middle of top and bottom, and which way each corner is cut.
SECTION = np.array([(1, -1, 0, 1), (1, 1, 0, -1), (1, 1, -1, 0), (0, 1, 0, 0), (-1, 1, 1, 0), (-1, 1, 0, -1), (-1, -1, 0, 1), (-1, -1, 1, 0), (0, -1, 0, 0), (1, -1, -1, 0)], float)
WHOLE = [0, 1, 2, 4, 5, 6, 7, 9]


def square_to(axis):
    axis = unit(axis)
    one = unit(np.cross(axis, UP if abs(axis[2]) < 0.9 else LEFT))
    return axis, one, np.cross(axis, one)


class Stack(Pile):
    fine = True

    def __init__(self, seed):
        super().__init__(seed)
        #: How each corner looks outward, for cloth whose folds were drawn onto it: the light must fall on it as it was reckoned with (`wagon_cloth.folds`).
        self.looks = []

    @staticmethod
    def strip(surface):
        low, high = STRIPS[surface]
        return low + EDGE, (high - low - 2 * EDGE) * LONG_CM

    # moving what is built ----------------------------------------------------------------------------------------

    def piece(self):
        return len(self.corners)

    def move(self, first, how):
        """Every piece since `first` moved by a function of its corners."""
        for k in range(first, len(self.corners)):
            self.corners[k] = np.asarray(how(self.corners[k]), float)

    def lay(self, first, axis=UP, degrees=0.0, to=(0, 0, 0), about=(0, 0, 0)):
        self.move(first, lambda p: turn(p, axis, degrees, about) + np.asarray(to, float))

    def stand(self, first, out, at, spun=0.0):
        """What was built round z since `first` now looks along `out` and has its zero at `at`."""
        out = unit(out)
        self.lay(first, UP, spun)
        self.lay(first, np.cross(UP, out) + (1e-7, 0, 0), np.degrees(np.arccos(np.clip(out[2], -1, 1))))
        self.lay(first, to=at)

    # how it has aged ---------------------------------------------------------------------------------------------

    def dirty(self, first=0, soot=(), least=0.0):
        """What was built since `first` gets dark where smoke or a fire was: `soot` holds places and how far each reaches."""
        start = sum(len(c) for c in self.corners[:first])
        points = np.vstack(self.corners)
        dark = np.ones(len(points))
        for at, reach in soot:
            dark = np.minimum(dark, np.clip(np.linalg.norm(points - at, axis=1) / reach - 0.25, least, 1))
        for face, colour in zip(self.faces, self.colours, strict=True):
            if min(face) >= start:
                colour[:, 1:3] *= dark[list(face)][:, None]

    def join(self, other, how=lambda corners: corners):
        """Everything of another pile, moved by `how`, becomes a part of this one."""
        corners, faces, places, colours = other.done()
        self.faces += [tuple(j + self.count for j in f) for f in faces]
        self.places += places
        self.colours += [c.copy() for c in colours]
        self.corners.append(np.asarray(how(corners), float))
        self.count += len(corners)
        self.circles += other.circles

    def rubbed(self, *places, first=0, least=0.12):
        """Iron is bright only where something rubs or strikes: near `places` (place, reach). Everywhere else hardly at all."""
        points = np.vstack(self.corners)
        bright = np.full(len(points), least)
        for at, reach in places:
            bright = np.maximum(bright, np.clip(1.4 - np.linalg.norm(points - at, axis=1) / reach, 0, 1))
        low, high = STRIPS["iron"][0], STRIPS["tyre"][1]
        for k in range(first, len(self.faces)):
            if low < self.places[k][:, 1].mean() < high:
                self.colours[k][:, 1] *= bright[list(self.faces[k])]

    # skins -------------------------------------------------------------------------------------------------------

    def grid(self, points, along, across, surface, closed=False, skip=(), wear=0.0, shade=None, turned_over=False):
        """A net of corners, rows x columns, with its places in the picture given in centimetres: `along` the strip and `across` it.

        `closed` sews the last column to the first; then `along` and `across` have one column more than there are corners."""
        points = np.asarray(points, float)
        rows, columns = points.shape[:2]
        low, tall = self.strip(surface)
        along, across = (np.broadcast_to(np.asarray(a, float), (rows, columns + closed)) for a in (along, across))
        size = min(1.0, tall / max(np.ptp(across), 1e-6))
        up = (across - across.min()) * size + self.rng.uniform(0, 1) * (tall - np.ptp(across) * size)
        spots = np.stack(((along * size + self.rng.uniform(0, LONG_CM)) / LONG_CM, low + up / LONG_CM), -1)
        faces, places = [], []
        for i in range(rows - 1):
            for j in range(columns if closed else columns - 1):
                if (i, j) in skip:
                    continue
                k = (j + 1) % columns
                corner = [(i, j, j), (i, k, j + 1), (i + 1, k, j + 1), (i + 1, j, j)][:: -1 if turned_over else 1]
                faces.append(tuple(a * columns + b for a, b, _ in corner))
                places.append(np.array([spots[a, c] for a, _, c in corner]))
        wear = np.broadcast_to(wear, (rows - 1, columns if closed else columns - 1))
        worn = [wear[i, j] for i in range(rows - 1) for j in range(wear.shape[1]) if (i, j) not in skip]
        self.add(points.reshape(-1, 3), faces, places, wear=worn, shade=None if shade is None else np.broadcast_to(shade, (rows, columns)).ravel())

    # wood --------------------------------------------------------------------------------------------------------

    def board(self, a, b, wide, high, up=UP, torn=(0.0, 0.0), bow=0.6, rows=2, surface="oak", cut=0.45, uneven=0.7, aside=None):
        """A plank from a to b, its edges rubbed round, its ends sawn by hand and so never square. An end that is `torn` runs out in splinters
        up to twice as long as that number.

        `aside`: how far its middle line lies to the side at each row."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        rng, share = self.rng, np.linspace(0, 1, rows)
        ahead, up = unit(b - a), np.asarray(up, float)
        side = unit(np.cross(up, ahead))
        top = np.cross(ahead, side)
        section = SECTION if any(torn) else SECTION[WHOLE]
        many = len(section)
        half = np.array((wide, high)) / 2
        cut = min(cut, half.min() * 0.7)
        rings = []
        for k in range(rows):
            way = a + (b - a) * share[k] + top * bow * np.sin(np.pi * share[k]) * rng.uniform(0.3, 1) + (0 if aside is None else aside[k]) * side
            flat = section[:, :2] * half + section[:, 2:] * cut * rng.uniform(0.7, 1.5, (many, 1)) + rng.uniform(-0.10, 0.10, (many, 2))
            rings.append(way + flat[:, :1] * side + flat[:, 1:] * top)
        rings = np.array(rings)
        for ring, sign, deep in ((0, -1, torn[0]), (-1, 1, torn[1])):
            s, t = section[:, 0], section[:, 1]
            if deep:
                # A BREAK RUNS ASLANT, or leaves a notch: with its point in the middle it looked like a fence's pale.
                sides = rng.permutation((-0.9, 1.0)) if rng.uniform() < 0.65 else rng.uniform(0.4, 1.0, 2)
                reach = np.interp(s, (-1, 0, 1), (sides[0], min(sides) - rng.uniform(-0.3, 0.5), sides[1])) * deep * rng.uniform(0.7, 1.15, many) - 0.1 * deep * t
                if deep >= 8:
                    # THE STUMP itself is short and only a little uneven: the splinters before it make the break.
                    reach *= 0.22
                    self.splinters(b if sign > 0 else a, ahead * sign, side, top, wide, high, deep, surface)
            else:
                reach = uneven * (rng.uniform(-1, 1) * s + 0.4 * rng.uniform(-1, 1) * t + rng.uniform(-0.8, 0.5)) + rng.uniform(-0.12, 0.12, many)
            rings[ring] += sign * ahead * reach[:, None]
        narrow = [bool(np.linalg.norm(section[k, 2:] - section[(k + 1) % many, 2:]) > 1.2 and (section[k, :2] == section[(k + 1) % many, :2]).all()) for k in range(many)]
        self.loft(rings, surface, "oak_end" if surface in ("oak", "mud") and not any(torn) else surface, own_sides=True, wear=[0.8 if n else 0.15 for n in narrow])

    def splinters(self, end, out, side, top, wide, high, deep, surface):
        """Wood breaks along its grain: from the end of a board single fibres stand out, long ones beside short ones, each with its own slant, some only half as thick as the board."""
        # ITS OWN NUMBERS, drawn from its place, so that nothing else of the wagon moves by them.
        rng, count = np.random.default_rng(np.abs(np.round(np.append(end, wide) * 10)).astype(int)), int(np.clip(round(wide / 3.4), 2, 6))
        # WIDE WEDGES beside thin fibres.
        cuts = np.concatenate(([0], np.cumsum(rng.dirichlet(np.full(count, 1.6))))) - 0.5
        long_one, slant = rng.integers(count), rng.uniform(-0.6, 0.6)
        for k, (low, up) in enumerate(zip(cuts[:-1], cuts[1:], strict=True)):
            middle, half = (low + up) / 2 * wide * 0.98, (up - low) / 2 * wide * 0.98
            blunt = k != long_one and rng.uniform() < 0.45
            long = deep * (rng.uniform(1.2, 2.0) if k == long_one else rng.uniform(0.08, 0.35) if blunt else 0.55 + slant * (low + up) + rng.uniform(-0.2, 0.4))
            # ONE SIDE of it runs straight along the grain, the other comes to it aslant; a blunt one has snapped across.
            to, tip = rng.choice((-1, 1)) * half, rng.uniform(0.5, 0.9) if blunt else min(1.0, 0.35 / half)
            thick, off = (high * 0.94, 0.0) if rng.uniform() < 0.55 else (high * rng.uniform(0.35, 0.6), high * rng.choice((-0.2, 0.2)))
            bends = rng.uniform(-0.05, 0.09) * long
            first, then = rng.uniform(0.12, 0.45), rng.uniform(0.6, 0.85)
            rings = []
            for share, broad, tall in ((-1, 1.0, 1.0), (first, 1 - (1 - tip) * first * rng.uniform(0.3, 1.0), 0.97), (then, 1 - (1 - tip) * then * rng.uniform(0.75, 1.0), 0.75), (1.0, tip, 0.65 if blunt else 0.2)):
                far = -min(4.0, 0.6 * deep) if share < 0 else share * long
                place = end + out * far + side * (middle + to * (1 - broad)) + top * (off + bends * max(share, 0) ** 2)
                # BLUNT ENDS are not square either.
                rings.append([place + side * s * half * broad + top * t * thick / 2 * tall + out * (s * rng.uniform(-0.5, 0.5) if share > 0 else 0) for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
            rings = np.array(rings)
            # COUNTERCLOCKWISE seen from its far end.
            if np.cross(side, top) @ out < 0:
                rings = rings[:, ::-1]
            keep = self.rng
            self.rng = rng
            self.loft(rings, surface, surface, own_sides=True, wear=(0.5, 0.5, 0.5, 0.5))
            self.rng = keep

    def split_board(self, a, b, wide, high, up=UP, at=0.55, open_=2.6, rows=6, **more):
        """A plank that has split from its end b on, as far back as `at`: two halves that part."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        side = unit(np.cross(up, b - a))
        part = open_ * np.clip((np.linspace(0, 1, rows) - at) / (1 - at), 0, 1) ** 1.3
        for sign, share in ((1, 0.42), (-1, 0.58)):
            off = side * sign * wide * (1 - share) / 2
            self.board(a + off, b + off, wide * share, high, up, bow=0, rows=rows, aside=sign * part * (0.5 if sign > 0 else 0.35), cut=0.3, **more)

    def nail(self, at, out, size=1.0):
        """A forged nail's head: four slopes that meet at a blunt point, where the hammer struck, a little beside its middle."""
        out, one, two = square_to(out)
        a = np.arange(4) * np.pi / 2 + self.rng.uniform(0, 1.6)
        ring = np.cos(a)[:, None] * one + np.sin(a)[:, None] * two
        at = np.asarray(at, float)
        points = np.vstack((at - out * 0.2 + ring * size, at + (out * 0.42 + (one * self.rng.uniform(-0.2, 0.2) + two * self.rng.uniform(-0.2, 0.2))) * size))
        faces = [(k, (k + 1) % 4, 4) for k in range(4)]
        self.add(points, faces, [self.flat(points[list(f)], "iron") for f in faces], wear=[1] * 4)

    def nails(self, at, out, way, apart, size=1.0):
        """Two nails at one crossing, `apart` along `way`, neither quite where it should be."""
        for s in (-0.5, 0.5):
            self.nail(np.asarray(at, float) + unit(way) * apart * (s + self.rng.uniform(-0.09, 0.09)) + np.cross(unit(way), unit(out)) * self.rng.uniform(-1.1, 1.1), out, size * self.rng.uniform(0.85, 1.15))

    def boards_in_circle(self, middle, out, along, radius, cuts, surface, dome=0.0, gap=0.35, columns=5, deep=0.9, turned_over=False):
        """Boards side by side, cut to a round: a barrel's lid, a shield. `cuts` are the seams, from -1 to 1; `dome` is how far the middle stands out."""
        out = unit(out)
        along = unit(np.asarray(along, float) - out * (np.asarray(along, float) @ out))
        side = np.cross(out, along)
        for low, high in zip(cuts[:-1], cuts[1:], strict=True):
            y0, y1 = low * radius + gap / 2 * (low > -1), high * radius - gap / 2 * (high < 1)
            y = np.array((y0, y0 + 0.3, (y0 + y1) / 2, y1 - 0.3, y1))
            reach = np.sqrt(np.maximum(radius**2 - y**2, 0.0))
            x = np.linspace(-1, 1, columns)[:, None] * reach
            y = np.broadcast_to(y, x.shape)
            z = dome * (1 - (x**2 + y**2) / radius**2) + self.rng.uniform(-0.15, 0.15) - deep * np.array((low > -1, 0, 0, 0, high < 1))
            points = np.asarray(middle, float) + x[..., None] * along + y[..., None] * side + z[..., None] * out
            self.grid(points, x, y, surface, turned_over=not turned_over, wear=np.array((0.5, 0.0, 0.0, 0.5)))

    def barrel(self, foot, axis=UP, long=60.0, thick=21.0, staves=14, open_=False, hoops=(0.10, 0.31, 0.92), floor=False, lost=()):
        """Staves with a belly, hoops whose end lies over their beginning, and a lid set back into the rim. `lost` staves are missing."""
        rng, foot = self.rng, np.asarray(foot, float)
        axis, one, two = square_to(axis)
        self.sides(thick * 1.04, 2 * staves)
        wide = rng.uniform(0.86, 1.14, staves)
        seams = np.concatenate(([0], np.cumsum(wide))) / wide.sum() * 2 * np.pi + rng.uniform(0, 7)
        belly = lambda s: thick * (0.865 + 0.175 * np.sin(np.pi * np.clip(s, 0, 1)) ** 0.85)  # noqa: E731
        rows = np.array((0, 0.2, 0.5, 0.8, 1.0))

        def at(turned, s, r):
            r, s = np.asarray(r, float), np.asarray(s, float)
            return foot + axis * (s * long)[..., None] + (np.cos(turned) * r)[..., None] * one + (np.sin(turned) * r)[..., None] * two

        for k in range(staves):
            if k in lost:
                continue
            a0, a1 = seams[k], seams[k + 1]
            small, sunk, top, low = 0.42 / thick, rng.uniform(-0.28, 0.12), rng.uniform(-0.011, 0.007), rng.uniform(-0.006, 0.006)
            turned = np.array((a0, a0 + small, (a0 + a1) / 2, a1 - small, a1))
            closer = np.array((a0 + small / 3, (a0 + a1) / 2, a1 - small / 3))
            s = rows + np.where(rows == 1, top, 0) + np.where(rows == 0, low, 0)
            shade = rng.uniform(0.1, 1)
            r = belly(rows)[:, None] + sunk - np.array((0.75, 0, -0.02, 0, 0.75))
            self.grid(at(turned[None], s[:, None], r), s[:, None] * long, turned * thick, "oak", shade=shade, wear=np.array((0.35, 0, 0, 0.35)))
            for end, sign in ((1, 1), (0, -1)) if open_ or floor else ((1, 1),):
                # THE RIM: the stave's sawn end, and its inner side down to the lid.
                deep = 0.94 if open_ and end else 0.075
                inner = closer
                rim = np.stack([at(inner, np.full(3, s[-1 if end else 0] - sign * d), np.full(3, belly(end) + sunk - inward)) for d, inward in ((0, 0), (0, 0), (0.004, 1.9), (deep, 2.2 - (2.0 if deep > 0.5 else 0)))])
                rim[1] = rim[0]
                self.grid(rim[1:3], inner * thick, np.array((0, 1.9))[:, None], "oak_end", shade=shade, wear=0.5, turned_over=end == 0)
                self.grid(rim[2:], np.array((0, deep * long))[:, None], inner * thick, "oak", shade=0.25 * shade, turned_over=end == 0)
        cuts = np.array((-1, -0.42, 0.13, 0.55, 1)) + np.concatenate(([0], rng.uniform(-0.08, 0.08, 3), [0]))
        for end, sign in ((1, 1), (0, -1)) if floor or open_ else ((1, 1),):
            deep = 0.93 if open_ and end else 0.065
            self.boards_in_circle(foot + axis * long * (end - sign * deep), axis * sign, turn(one, axis, rng.uniform(0, 180)), belly(end) - (0.6 if deep > 0.5 else 1.8), cuts, "oak", 0.0)
        for s in hoops:
            s += rng.uniform(-0.012, 0.012)
            high = rng.uniform(3.3, 4.1)
            self.band_round(foot + axis * s * long, axis, belly(s - high / 2 / long) + 0.12, belly(s + high / 2 / long) + 0.12, high, 0.42)

    def band_round(self, middle, axis, low, high, wide, thick, surface="iron", lap=None, rivets=2, over=17.0):
        """An iron hoop: its end lies over its beginning and is riveted there. `low` and `high` are the radii at its two edges."""
        axis, one, two = square_to(axis)
        many = self.sides(max(low, high) + thick)
        start = self.rng.uniform(0, 2 * np.pi) if lap is None else np.radians(lap)
        a = start + np.concatenate((np.arange(many) / many * 2 * np.pi, 2 * np.pi + np.radians((0, over / 2, over))))
        lift = np.where(np.arange(len(a)) >= many, thick + 0.05, 0.0)
        lift[many - 1] = 0.35 * thick
        out = np.cos(a)[:, None] * one + np.sin(a)[:, None] * two
        cut = min(0.35, thick * 0.6)
        section = ((-wide / 2, low - 0.4), (-wide / 2 + cut * 0.3, low + thick - cut * 0.5), (-wide / 2 + cut * 1.6, low + thick), (wide / 2 - cut * 1.6, high + thick), (wide / 2 - cut * 0.3, high + thick - cut * 0.5), (wide / 2, high - 0.4))
        if thick < 0.6:
            section = (section[0], section[2], section[3], section[5])
        points = np.stack([np.asarray(middle, float) + axis * s + out * (r + lift + self.rng.uniform(-0.05, 0.05, len(a)))[:, None] for s, r in section], 1)
        across = np.concatenate(([0], np.cumsum([np.hypot(p[0] - q[0], p[1] - q[1]) for p, q in zip(section[1:], section[:-1], strict=True)])))
        self.grid(points, ((a - start) * max(low, high))[:, None], across, surface, wear=np.array([1.0] + [0.0] * (len(section) - 3) + [1.0]), turned_over=True)
        end = points[-1][::-1]
        self.add(end, [tuple(range(len(end)))], [self.flat(end, surface)], wear=[1])
        for k in range(rivets):
            turned = start + np.radians(over * (k + 0.6) / (rivets + 0.2))
            way = np.cos(turned) * one + np.sin(turned) * two
            self.rivet(np.asarray(middle, float) + way * ((low + high) / 2 + 2 * thick), way, min(1.0, wide * 0.24), 6)

    def crate(self, middle, size, degrees=0.0, lid=True):
        """A box of boards with battens at its edges, two nails wherever a batten crosses. Without `lid` one looks into it."""
        first, rng = self.piece(), self.rng
        x, y, z = np.asarray(size, float) / 2
        rows = 2
        tall = 2 * z / rows
        for k in range(rows):
            up = -z + tall * (k + 0.5)
            for s in (-1, 1):
                self.board((-x + 1, s * (y - 1.6), up), (x - 1, s * (y - 1.6), up + rng.uniform(-0.3, 0.3)), tall - rng.uniform(0.5, 1.1), 1.6, LEFT * s, uneven=0.3)
                self.board((s * (x - 1.6), -y + 1, up), (s * (x - 1.6), y - 1, up + rng.uniform(-0.3, 0.3)), tall - rng.uniform(0.5, 1.1), 1.6, AHEAD * s, uneven=0.3)
        for sx in (-1, 1):
            for sy in (-1, 1):
                self.board((sx * (x - 3.2), sy * (y - 0.1), -z), (sx * (x - 3.2), sy * (y - 0.1), z + rng.uniform(-0.6, 0.6)), 6, 1.7, LEFT * sy, uneven=0.4)
                for k in range(rows):
                    self.nails((sx * (x - 3.2), sy * (y + 0.75), -z + tall * (k + 0.5)), LEFT * sy, UP, 7.0, 0.7)
        if lid:
            for k in range(4):
                self.board((-x - 0.5, (k - 1.5) * y / 2, z + 0.9), (x + 0.5, (k - 1.5) * y / 2 + rng.uniform(-0.4, 0.4), z + 0.9), y / 2 - rng.uniform(0.3, 1.2), 1.7, uneven=0.6)
            for s in (-1, 1):
                self.board((s * x * 0.62, -y + 1, z + 2.5), (s * x * 0.62 + rng.uniform(-1, 1), y - 1, z + 2.5), 5.5, 1.6)
                for k in range(4):
                    self.nails((s * x * 0.62, (k - 1.5) * y / 2, z + 3.3), UP, LEFT, 4.5, 0.7)
        else:
            self.board((-x + 2, 0, -z + 1), (x - 2, 0, -z + 1), 2 * y - 4, 1.4)
        self.lay(first, UP, degrees, middle)

    # rope --------------------------------------------------------------------------------------------------------

    def seized(self, a, b, across, radius=0.45, turns=5, reach=(2.6, 1.9)):
        """Thin cord wound tight round two ropes that lie side by side: how a loop in a rope is closed."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        axis = unit(b - a)
        one = unit(np.asarray(across, float) - axis * (np.asarray(across, float) @ axis))
        two = np.cross(axis, one)
        n = turns * 6 + 1
        t = np.linspace(0, turns * 2 * np.pi, n)
        way = a + (b - a) * np.linspace(0, 1, n)[:, None] + (np.cos(t) * reach[0])[:, None] * one + (np.sin(t) * reach[1])[:, None] * two
        self.rope(way, radius, 4, count=n)

    # what soldiers hang on a wagon -------------------------------------------------------------------------------

    def shield(self, at, out, wide=31.0, spun=0.0, surface="paint", dented=0.0):
        """A round shield: five boards bent to a dome, a rim of hide nailed round them, and an iron boss held by five rivets."""
        first, rng = self.piece(), self.rng
        dome = wide * 0.17
        cuts = np.array((-1, -0.58, -0.17, 0.24, 0.62, 1)) + np.concatenate(([0], rng.uniform(-0.05, 0.05, 4), [0]))
        self.boards_in_circle((0, 0, 0), UP, AHEAD, wide - 0.6, cuts, surface, dome, 0.4, 5, 0.8)
        self.boards_in_circle((0, 0, -1.6), -UP, AHEAD, wide - 0.6, (-1, 0.1, 1), "oak", -dome, 0.4, 3, 0.8)
        many = self.sides(wide + 0.9, 40)
        a = np.arange(many) / many * 2 * np.pi
        flat = np.stack((np.cos(a), np.sin(a), 0 * a), 1)
        wave = 1 + 0.006 * np.sin(3 * a + 1) - dented * np.exp(-(((a - 2.2 + np.pi) % (2 * np.pi) - np.pi) / 0.16) ** 2)
        section = ((wide - 3.2, 1.15), (wide - 2.7, 1.55), (wide - 0.2, 0.95), (wide + 0.8, -0.3), (wide - 1.6, -2.1))
        points = np.stack([flat * (r * wave)[:, None] + UP * (z + 0.12 * np.sin(5 * a + r))[:, None] for r, z in section], 1)
        self.grid(points.transpose(1, 0, 2), np.arange(many + 1) / many * 2 * np.pi * wide, np.array((0, 0.7, 3.3, 4.9, 7.6))[:, None], "leather", closed=True, turned_over=True, wear=np.array((0, 0, 0.8, 0.8))[:, None])
        for k in range(9):
            b = 2 * np.pi * (k + rng.uniform(-0.12, 0.12)) / 9
            self.nail(((wide - 1.5) * np.cos(b), (wide - 1.5) * np.sin(b), 1.3), (0.15 * np.cos(b), 0.15 * np.sin(b), 1), 0.8)
        # THE BOSS: a flat brim, a wall and a dome that has been beaten out from behind.
        self.turned((0, 0, dome - 1.1), UP, [(0.2, wide * 0.33), (1.4, wide * 0.325), (1.7, wide * 0.245), (4.0, wide * 0.215), (5.6, wide * 0.15), (6.7, wide * 0.05)], "iron", 0, 0.012, wear=0.25)
        for k in range(5):
            b = 2 * np.pi * k / 5 + 0.4
            self.rivet((wide * 0.285 * np.cos(b), wide * 0.285 * np.sin(b), dome + 0.4), UP, 1.0, 5)
        self.stand(first, out, at, spun)

    def stuck_bolt(self, at, way, long=52.0):
        """A bolt that hit the wood and stayed: `way` runs from its point to its end."""
        at, way = np.asarray(at, float), unit(way)
        self.rope([at - way * 4, at + way * long], 0.75, 5, count=2, surface="oak")
        self.turned(at - way * 1.5, way, [(0, 0.9), (3.4, 1.25)], "iron", 6, 0.02)
        for degrees in (20, 140, 260):
            out = turn(unit(np.cross(way, (0.3, 0.2, 1))), way, degrees)
            self.board(at + way * (long - 15) + out * 2.2, at + way * (long - 1) + out * 2.6, 3.6, 0.35, np.cross(way, out), bow=0, surface="leather", cut=0.1)
        self.twisted_cord(at + way * (long - 17), way)

    def twisted_cord(self, at, way):
        """A few turns of thread that hold the feathers."""
        self.turned(at, way, [(0, 0.85), (0.5, 1.05), (2.0, 1.05), (2.5, 0.85)], "rope", 6, 0.03, ends=False)


# wheels ----------------------------------------------------------------------------------------------------------------------


def round_y(a):
    return np.stack((np.cos(a), 0 * a, np.sin(a)), -1)


def rim_part(p, radius, wide, high, a0, a1, surface="mud"):
    """One of the bent blocks a wheel's rim is made of. Its outer side lies under the tyre."""
    many = max(2, round(p.sides(radius) * (a1 - a0) / (2 * np.pi)))
    a = np.linspace(a0, a1, many + 1)
    c, inner = 0.8, radius - wide
    # ITS INNER EDGE is broken on the side one sees.
    section = ((radius, high / 2), (inner + c, high / 2), (inner, high / 2 - c), (inner, -high / 2), (radius, -high / 2))
    sunk, aside = p.rng.uniform(-0.2, 0.2), p.rng.uniform(-0.25, 0.25)
    points = np.stack([round_y(a) * (r + sunk * (r < radius)) + LEFT * (y + aside) for r, y in section], 1) + p.rng.uniform(-0.06, 0.06, (many + 1, 5, 3))
    p.grid(points, (a * radius)[:, None], np.array((0, wide - c, wide, wide + high - c, 2 * wide + high - c)), surface, turned_over=False, wear=np.array((0, 0.5, 0, 0)), shade=p.rng.uniform(0.15, 1))
    for end, way in ((0, -1), (-1, 1)):
        ring = points[end][::way]
        p.add(ring, [tuple(range(5))], [p.flat(ring, "oak_end")], shade=np.full(5, 0.25))


def tyre(p, radius, high, a0=0.0, a1=2 * np.pi, joint=1.1, bent=None, nails=()):
    """The iron round a wheel, its corners rolled round by the road. Where the smith closed it one end lies aslant over the other, with two nails."""
    whole = bent is None
    many = max(3, round(p.sides(radius) * (a1 - a0) / (2 * np.pi)))
    a = np.linspace(a0, a1, many + 1) + (joint if whole else 0)
    lift = np.zeros(many + 1) if whole else np.interp(np.linspace(0, 1, many + 1), np.linspace(0, 1, len(bent)), bent)
    if whole:
        lift[-1], lift[-2] = 0.55, 0.5
    thick, c = 1.5, 0.55
    section = ((radius - thick, -high / 2), (radius - c, -high / 2 - 0.1), (radius, -high / 2 + c), (radius, high / 2 - c), (radius - c, high / 2 + 0.1), (radius - thick, high / 2))
    if not whole:
        section = (*section, (radius - thick, high / 2 - 0.1))
    points = np.stack([round_y(a) * (r + lift + 0.10 * np.sin(5 * a + y))[:, None] + LEFT * y for r, y in section], 1)
    if whole:  # the seam runs aslant over the tread
        points[-1] += np.stack([np.cross(LEFT, round_y(a[-1])) * -0.35 * y for _, y in section])
    across = np.concatenate(([0], np.cumsum([np.hypot(q[0] - r[0], q[1] - r[1]) for q, r in zip(section[1:], section[:-1], strict=True)])))
    p.grid(points, (a * radius)[:, None], across, "tyre", turned_over=False, wear=np.array((0, 1, 0.35, 1, 0) if whole else (0, 1, 0.35, 1, 0, 0)))
    if whole:
        p.add(points[-1], [tuple(range(6))], [p.flat(points[-1], "tyre")], wear=[1])
        nails = (*nails, joint - 0.05, joint + 0.10)
    else:
        for end, way in ((0, 1), (-1, -1)):
            ring = points[end][::way]
            p.add(ring, [tuple(range(len(ring)))], [p.flat(ring, "tyre")])
        inner = np.stack((points[:, 0], points[:, 5]), 1)
        p.grid(inner, (a * radius)[:, None], np.array((0, high)), "tyre", turned_over=True)
    for k, one in enumerate(nails):
        p.nail(round_y(np.array(one)) * (radius + (0.45 if whole and k >= len(nails) - 2 else 0)) + LEFT * p.rng.uniform(-1.4, 1.4), round_y(np.array(one)), 0.8)


def spoke(p, a, near, far, lean, end="round"):
    """Hewn from cleft oak: square where it enters the hub, a slim waist, and wider again toward the rim. `end`: "torn" is a stump."""
    out = round_y(np.array(a))
    side = np.cross(LEFT, out)
    rows = ((0.0, 3.0, 3.6), (0.17, 3.0, 3.5), (0.36, 1.9, 2.5), (0.68, 1.75, 2.2), (1.0, 2.5, 2.7))
    if end == "torn":
        rows = ((0.0, 3.0, 3.6), (0.4, 3.0, 3.4), (0.8, 2.1, 2.7), (1.0, 1.7, 2.2))
    a = np.arange(6) / 6 * 2 * np.pi + np.pi / 6
    rings = []
    for s, w, t in rows:
        square = 1 + 0.22 * np.clip(1 - 5 * s, 0, 1)
        x, y = np.cos(a) * w * square, np.sin(a) * t * square
        rings.append(out * (near + (far - near) * s) + lean * (1 - s) + x[:, None] * side + y[:, None] * LEFT + p.rng.uniform(-0.08, 0.08, (6, 3)))
    rings = np.array(rings)
    if end == "torn":
        rings[-1] += out * p.rng.permutation((-5.0, -1.5, 1.0, 5.5, 3.0, -3.0))[:, None]
    p.loft(rings, "mud" if p.rng.uniform() < 0.6 else "oak", "oak" if end == "torn" else None, own_sides=False, wear=[0.25] * 6)


def branch(p, a, near, far, lean):
    """The spoke that broke on the road was replaced by a branch with its bark on: crooked, with the stumps of twigs, tied to the rim with cord."""
    out = round_y(np.array(a))
    side = np.cross(LEFT, out)
    s = np.linspace(0, 1, 8)
    off = np.array((0, 0.9, 2.1, 1.4, -0.6, -1.3, -0.4, 0.3))
    way = out * (near + (far - near) * s)[:, None] + lean * (1 - s)[:, None] + side * off[:, None] + LEFT * (0.9 * np.sin(s * 5))[:, None]
    around = p.sides(2.7, 8)
    a = np.arange(around) / around * 2 * np.pi
    r = np.array((2.5, 2.6, 2.3, 2.75, 2.2, 2.1, 2.3, 1.9))[:, None] * (1 + p.rng.uniform(-0.10, 0.10, (8, around)))
    rings = way[:, None] + (np.cos(a) * r)[..., None] * side + (np.sin(a) * r)[..., None] * LEFT
    p.loft(rings, "bark", None, wear=[0] * around)
    for k, twist in ((3, 0.6), (5, 3.4)):
        twig = np.cos(twist) * side + np.sin(twist) * LEFT + 0.6 * out
        p.turned(way[k] + twig * 1.4, twig, [(0, 1.25), (1.6, 0.95), (3.0, 0.8)], "bark", 6, 0.05)
    p.seized(out * (far - 1.0) + side * off[-1], out * (far - 5.0) + side * off[-2], side, 0.5, 3, (2.35, 2.35))


def hub(p, far=11.0):
    """A turned block, its shoulders cut in rings, two iron rings shrunk onto it, and the iron cap over the axle's end with its pin."""
    p.turned(-LEFT * far, LEFT, [(0, 7.2), (4.9, 8.0), (5.4, 9.7), (8.4, 10.6), (13.6, 10.6), (16.6, 9.7), (17.1, 8.0), (22, 7.2)], "mud", 0, 0.008, wear=0.1)
    for middle, r in ((-far + 2.9, 7.8), (far - 2.9, 7.8)):
        p.band_round(LEFT * middle, LEFT, r, r, 3.0, 0.59, rivets=1)
    # ONLY ONE SIDE has the axle's end: which one, the wagon says by the way it puts the wheel on.
    p.turned(LEFT * (far - 1.0), LEFT, [(0, 4.6), (4.0, 4.3), (4.7, 3.5)], "iron", 0, 0.015, wear=0.4)
    p.board((-5.6, far + 1.8, 0.4), (5.4, far + 1.8, -0.2), 1.3, 1.1, LEFT, surface="iron", bow=0, cut=0.25)


def wheel(seed, radius, broken=False, spokes=10, patched=None):
    """One wheel, its middle at nought, turning about y. `broken`: a third of the rim is gone, some spokes are stumps, and the tyre stands off, bent.

    `patched`: which spoke is a branch."""
    p, tau = Stack(seed), 2 * np.pi
    rim, wide, felloes = radius - 1.5, 7.6, 5
    joints = np.arange(felloes) / felloes * tau + 0.31 + p.rng.uniform(-0.05, 0.05, felloes)
    for k in range(felloes):
        a0, a1 = joints[k] + 0.006, joints[(k + 1) % felloes] + (tau if k == felloes - 1 else 0) - 0.006
        if broken and k in (0, 1):
            # THE GAP is a good third of the turn, and at the end the wheel is put down on it.
            if k == 0:
                a1 = a0 + 0.18
            else:
                a0 = a1 - 0.12
        rim_part(p, rim, wide, 7.8, a0, a1)
    if broken:
        tyre(p, radius, 8.6, 2.5, 0.62 + tau, bent=(7, 1, 0, 0, 0, 0, 0, 0, 0, 2, 9), nails=joints[2:])
    else:
        tyre(p, radius, 8.6, joint=joints[1] + 0.5, nails=joints - 0.09)
    for k in range(spokes):
        a = tau * (k + p.rng.uniform(-0.05, 0.05)) / spokes
        gone = broken and 0.45 < a < 2.7
        lean = LEFT * (k % 2 - 0.5) * 2.2
        if gone:
            spoke(p, a, 8.5, radius * p.rng.uniform(0.34, 0.5), lean, "torn")
        elif k == patched:
            branch(p, a, 8.5, rim - wide + 0.6, lean)
        else:
            spoke(p, a, 8.5, rim - wide + 0.6, lean)
    hub(p)
    if broken:
        p.lay(0, LEFT, 180)
    # THE ROAD rubs the tread; everything else on a wheel is dull.
    points = np.vstack(p.corners)
    out = np.hypot(points[:, 0], points[:, 2]) > radius - 0.9
    for face, colour in zip(p.faces, p.colours, strict=True):
        colour[:, 1] *= np.where(out[list(face)], 0.9, 0.18)
    return p


__all__ = ["AHEAD", "LEFT", "UP", "Stack", "branch", "hub", "wheel"]
