"""Death's silent village as a dungeon floor made by chance: what each cell is and where every piece stands. Numbers only, no Blender.

    python tools/models/village_plan.py <seed> [floor] [picture.png]      # the rules it keeps, and a drawing from above

THE MODEL OF WHAT THE GAME WILL DO (`FCataclysmVillagePlan`, stage 2 of `docs/Death_Village_Plan.md`): `village_floor.py` draws its floors, and the
tests hold it to the rules. A cell is 4 x 4 m, as on every floor. X IS UP THE SCREEN, toward the chapel; the camera looks along +X, 60 degrees down, and
never turns; the city the player comes from lies at -X. Y is across. Cells are `cells[x, y]`; places are metres from the grid's corner.

WHAT A FLOOR IS. A dirt road with cart tracks comes in at the near side and winds up to the chapel, which has the stairs. Back lanes run along both
sides and cross lanes join them to the road, so every block of houses can be walked round. Blocks are farms (a house in its dead garden) or yards of
20 to 28 m with houses on two sides; one yard has the open shed with the coffins, one has the well. Before the chapel lie the graves in beds, two ranks
deep: the bed nearest to the city is open. Round all of it the land falls away into mist, and bare trees stand on its brink.

ONLY `GROUND` IS WALKED ON. A garden, a bed of graves and the border stop bodies at their edge and let shots pass; open graves and hollows are drops:
leaps go over them as well. Houses, the shed and the chapel are solid. NOTHING HIGH STANDS BEFORE WALKED GROUND: every roof has ground behind it that
nobody walks on, as far as the camera's line reaches (`hidden`).
"""

from __future__ import annotations

import dataclasses
import sys

import numpy as np

CELL = 4.0
BORDER, GROUND, HOUSE, GARDEN, GRAVES, OPEN, HOLLOW, SHED, THING, CHAPEL = range(10)
NAMES = ("border", "ground", "house", "garden", "graves", "open graves", "hollow", "shed", "thing", "chapel")
OUTLINES = ("street", "bend", "green", "fork")

#: As the lava islands: a carved floor has 969 cells to walk on, and a creature must be able to see across a floor (300 m).
LEAST_GROUND, MOST_GROUND, MOST_DIAGONAL = 850, 1050, 75
#: `FCataclysmFloorPopulation::EnemiesPerWalkableCell`: the same in every tier, so a village holds what a hall of its size holds.
ENEMIES_PER_CELL = 0.24
#: The walk from the gate to the stairs in cells, and its least share of the longest walk on the floor, in tenths.
LEAST_STEPS, LEAST_TENTHS_OF_LONGEST = 44, 7
#: Yards: 20 to 28 m. Paths: no walked cell lies outside a square of 2 x 2 walked cells, which is 8 m.
YARD_SIDES = (5, 7)
LEAST_YARDS, LEAST_LOOPS, LEAST_HOUSES = 2, 6, 6
#: What the camera hides behind a point that stands so high: its height times this (the tangent of 30 degrees).
BEHIND = 0.5774
#: Every gravestone looks at the city: toward -X, turned by this many degrees. One number for a whole dungeon.
CITY_DEGREES = 8.0
MOST_ATTEMPTS = 400
#: A tree of this size or more is grown. No cell is walked this many cells before it, behind it (as the camera looks) and to each side; a sapling's.
GROWN, TREE_ROOM, SAPLING_ROOM = 0.6, (1, 5, 3), (0, 2, 0)
#: Trees stand to so many cells outside the plan.
TREES_REACH = 8

#: A house's width, length, wall height and roof height in metres. Its long side is its own X, its door is in its own -Y side.
FORMS = {"chimney": (6.8, 9.5, 2.9, 4.6), "prop": (7.4, 11.0, 3.1, 4.6), "fallen": (7.6, 11.6, 3.3, 4.7), "barn": (8.0, 15.6, 3.5, 4.4), "small": (6.0, 7.4, 2.7, 4.0)}
#: The open shed: 6.4 x 13.6 m, its roof's upper side 3.5 m high. The chapel: 12 x 24 m of cells, its tower over the door.
SHED_SIZE, SHED_HIGH = (6.4, 13.6), 3.5
CHAPEL_CELLS = (6, 3)


@dataclasses.dataclass
class House:
    x: float
    y: float
    #: Degrees its long side is turned from +X, against the clock seen from above.
    turn: float
    form: str
    lit: bool = False
    #: Below the edge, half in the mist: seen, never reached.
    far: bool = False


@dataclasses.dataclass
class Plan:
    seed: int
    floor: int
    outline: str
    cells: np.ndarray
    start: tuple
    stairs: tuple
    #: The road's middle in metres, a point for every metre; and the fainter tracks of the lanes.
    road: np.ndarray
    tracks: list
    houses: list
    #: Middle x, y in metres and turn of the shed, the chapel and the well.
    shed: tuple
    chapel: tuple
    well: tuple
    #: Beds of graves in cells (x0, x1, y0, y1, open), yards and plots in cells (x0, x1, y0, y1).
    beds: list
    yards: list
    plots: list
    #: x, y in metres, 0 closed, 1 open or 2 just being opened, kind of stone 0 to 4, size, lean.
    graves: list
    #: x, y, radius in metres and depth in centimetres of the dips: in the border, and the walked round one of a green.
    hollows: list
    #: x, y in metres and turn in degrees.
    carts: list
    #: x, y in metres, turn in degrees, how far its lid is turned aside in degrees (None: it has none) and how high it stands in centimetres.
    coffins: list
    #: Along the side of a cell: x0, y0, x1, y1 in metres and "fence" or "wall".
    fences: list
    #: x, y in metres and size.
    trees: list
    #: What else stands about, by the name of its piece: name, x, y in metres and turn in degrees.
    props: list = dataclasses.field(default_factory=list)

    @property
    def walked(self):
        return self.cells == GROUND

    def enemies(self):
        return int(round(self.walked.sum() * ENEMIES_PER_CELL))


def smooth(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def spline(points, each=1.0):
    """A line through all points (Catmull-Rom), a place about every `each` metres."""
    p = np.asarray(points, float)
    p = np.vstack((2 * p[0] - p[1], p, 2 * p[-1] - p[-2]))
    long = np.linalg.norm(np.diff(p[1:-1], axis=0), axis=1).sum()
    t = np.linspace(0, len(p) - 3 - 1e-9, max(2, int(long / each)))
    k, f = t.astype(int), (t % 1)[:, None]
    a, b, c, d = (p[k + i] for i in range(4))
    return 0.5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f**2 + (3 * b - a - 3 * c + d) * f**3)


def to_line(p, line):
    """Metres from each place to a line of points."""
    p, line = np.asarray(p, float), np.asarray(line, float)
    best = np.full(p.shape[:-1], np.inf)
    for a, b in zip(line, line[1:], strict=False):
        way = b - a
        t = np.clip(((p - a) @ way) / max(way @ way, 1e-9), 0, 1)
        best = np.minimum(best, np.linalg.norm(p - a - t[..., None] * way, axis=-1))
    return best


def corners(x, y, turn, long, wide):
    """The four corners of a turned oblong, in metres."""
    a = np.radians(turn)
    c, s = np.cos(a), np.sin(a)
    local = np.array(((-long, -wide), (long, -wide), (long, wide), (-long, wide))) / 2
    return np.c_[x + c * local[:, 0] - s * local[:, 1], y + s * local[:, 0] + c * local[:, 1]]


def roof_points(house):
    """Places on a house's eaves and ridge: x, y and height in metres."""
    wide, long, walls, roof = FORMS[house.form]
    a = np.radians(house.turn)
    c, s = np.cos(a), np.sin(a)
    out = []
    for u in np.linspace(-long / 2 - 0.55, long / 2 + 0.55, 9):
        for v, high in ((-wide / 2 - 0.48, walls - 0.3), (0.0, walls + roof), (wide / 2 + 0.48, walls - 0.3)):
            out.append((house.x + c * u - s * v, house.y + s * u + c * v, high))
    return np.array(out)


def hidden(points):
    """The cells behind high points that the camera cannot see the ground of: (x, y) in cells."""
    cells = set()
    for x, y, high in points:
        for far in np.arange(0.0, high * BEHIND + 0.5, 1.0):
            cells.add((int((x + min(far, high * BEHIND)) // CELL), int(y // CELL)))
    return cells


def outline_of(seed, floor):
    """Two floors of a dungeon that follow each other never have the same."""
    return OUTLINES[(int(np.random.default_rng(seed).integers(len(OUTLINES))) + floor) % len(OUTLINES)]


def lit_floor(seed, floors):
    """ONE LIT WINDOW IN THE WHOLE DUNGEON: the floor that has it, 1 to `floors`."""
    return 1 + int(np.random.default_rng([seed, 77]).integers(floors))


class Maker:
    def __init__(self, rng, seed, floor, lit):
        self.rng, self.seed, self.floor, self.lit = rng, seed, floor, lit
        self.outline = outline_of(seed, floor)
        self.houses, self.plots, self.yards, self.beds, self.tracks, self.used = [], [], [], [], [], []
        self.shed = self.well = None

    # the frame ------------------------------------------------------------------------------------------------------

    def frame(self):
        rng = self.rng
        self.high = high = int(rng.integers(42, 47))
        self.depths = depths = [int(d) for d in rng.integers(8, 11, 3)]
        self.wide = wide = 7 + sum(d + 2 for d in depths) + 8 + CHAPEL_CELLS[0] + 3
        if wide * wide + high * high > MOST_DIAGONAL**2:
            return False
        self.cells = np.full((wide, high), BORDER, np.uint8)
        # WHERE EACH BAND OF BLOCKS BEGINS: after the gate (3 of border, 2 of road alone) and the first cross lane, each followed by its own lane.
        self.bands, x = [], 7
        for d in depths:
            self.bands.append((x, x + d))
            x += d + 2
        self.yard0 = x
        self.left = [int(2 + rng.integers(0, 3)) for _ in range(4)]
        self.right = [int(high - 2 - rng.integers(0, 3)) for _ in range(4)]
        self.middle = middle = high // 2 + int(rng.integers(-2, 3))
        self.stairs = (self.yard0 + 7, middle)
        # WHERE THE ROAD RUNS: its middle cell in the gate, in each band and at the chapel.
        side = int(rng.choice((-1, 1)))
        self.special = int(rng.integers(0, 2)) if self.outline in ("green", "fork") else -1
        if self.outline == "bend":
            runs = [middle + side * int(rng.integers(3, 6)), middle - side * int(rng.integers(2, 5)), middle + side * int(rng.integers(1, 4))]
        else:
            runs = [middle + int(rng.integers(-2, 3)) for _ in range(3)]
        if self.special >= 0:
            self.island = int(rng.integers(4, 6))
            runs[self.special] = middle + side * (self.island + 2 if self.outline == "fork" else int(rng.integers(8, 10)))
        self.runs, self.side = runs, side
        gate = runs[0] + int(rng.integers(-1, 2))
        points = [(3.0, gate + 0.5), (6.0, gate + 0.5)] + [((a + b) / 2, r + 0.5) for (a, b), r in zip(self.bands, runs, strict=True)]
        points += [(self.yard0 + 1.0, middle + 0.5), (self.yard0 + 7.5, middle + 0.5)]
        self.road = spline(np.array(points) * CELL)
        self.start = (3, gate)
        return True

    def inside(self, x0, x1, band):
        return slice(x0, x1), slice(self.left[band], self.right[band])

    def lanes(self):
        cells = self.cells
        # THE ROAD: every cell whose middle is within 6.2 m of its line, so it is three cells wide and more where it bends.
        gx, gy = np.meshgrid(np.arange(self.wide), np.arange(self.high), indexing="ij")
        far = to_line(np.stack((gx + 0.5, gy + 0.5), -1) * CELL, self.road[::2])
        self.on_road = (far <= 6.2) & (gx >= 3) & (gx <= self.stairs[0])
        for k, (x0, x1) in enumerate(self.bands):
            before, after = max(k - 1, 0), k
            cells[x0 - 2 : x0, min(self.left[before], self.left[after]) : max(self.right[before], self.right[after])] = GROUND
            # ALL OF A BAND IS GROUND until a block stands on it: what lies between a block and the bending road is the road's verge.
            cells[x0:x1, self.left[k] : self.right[k]] = GROUND
        g = self.yard0
        cells[g - 2 : g, min(self.left[2], self.left[3]) : max(self.right[2], self.right[3])] = GROUND
        cells[g : g + 8, self.left[3] : self.right[3]] = GROUND
        cells[self.on_road] = GROUND
        # THE LANES' TRACKS, fainter than the road: along both sides and across.
        for side in (self.left, self.right):
            off = 1.0 if side is self.left else -1.0
            line = [((x0 - 1) * CELL, (side[k] + off) * CELL) for k, (x0, _) in enumerate(self.bands)] + [((g - 1) * CELL, (side[3] + off) * CELL), ((g + 7) * CELL, (side[3] + off) * CELL)]
            self.tracks.append(spline(np.array(line), 2.0))
        for k, (x0, _) in enumerate([*self.bands, (g, 0), (g + 8, 0)]):
            band = min(k, 3)
            before = max(band - 1, 0) if k < 4 else 3
            self.tracks.append(np.array([((x0 - 1) * CELL, (max(self.left[before], self.left[band]) + 1) * CELL), ((x0 - 1) * CELL, (min(self.right[before], self.right[band]) - 1) * CELL)]))

    # blocks ---------------------------------------------------------------------------------------------------------

    def house(self, x0, x1, y0, y1, facing, front=None):
        """A house on a plot of cells. `facing` "across": its ridge lies across the screen and its door looks at the camera; "along": its gable does,
        and its door looks toward `front` (+1 or -1 along Y). False when none fits."""
        rng = self.rng
        deep, broad = (x1 - x0) * CELL, (y1 - y0) * CELL
        fits = []
        for form, (wide, long, walls, roof) in FORMS.items():
            if facing == "across" and long + 1.2 <= broad and wide + 1.6 + BEHIND * walls <= deep:
                fits.append(form)
            if facing == "along" and wide + 1.2 <= broad and long + 1.2 + BEHIND * (walls + roof) <= deep:
                fits.append(form)
        if not fits:
            return False
        # NO TWO ALIKE while another form fits, and the largest that fits is likelier.
        fresh = [f for f in fits if f not in self.used] or fits
        weight = np.array([FORMS[f][1] for f in fresh]) ** 2
        form = str(rng.choice(fresh, p=weight / weight.sum()))
        wide, long, walls, roof = FORMS[form]
        base = -90.0 if facing == "across" else (0.0 if (front or 1) < 0 else 180.0)
        for attempt in range(24):
            turn = base + float(np.clip(rng.normal(0, 9.0), -16, 16)) * (1 - attempt / 24)
            box = corners(0, 0, turn, long + 1.1, wide + 1.0)
            reach = np.ptp(box, axis=0)
            if reach[0] > deep - 0.6 or reach[1] > broad - 0.6:
                continue
            # AS NEAR TO THE CAMERA AS ITS PLOT ALLOWS, so that the ground its roof hides lies within its own garden.
            x = x0 * CELL + 0.3 + reach[0] / 2 + rng.uniform(0, 0.15) * (deep - 0.6 - reach[0])
            y = y0 * CELL + 0.3 + reach[1] / 2 + rng.uniform(0, 1) * (broad - 0.6 - reach[1])
            house = House(float(x), float(y), float(turn), form)
            if (roof_points(house)[:, 0] + BEHIND * roof_points(house)[:, 2]).max() <= x1 * CELL - 0.2:
                self.houses.append(house)
                self.used.append(form)
                self.under(corners(x, y, turn, long + 0.6, wide + 0.6), HOUSE)
                return True
        return False

    def under(self, box, kind):
        """Every cell whose middle lies within a turned oblong becomes `kind`."""
        low, high = np.floor(box.min(0) / CELL).astype(int), np.ceil(box.max(0) / CELL).astype(int)
        for x in range(low[0], high[0]):
            for y in range(low[1], high[1]):
                p = np.array((x + 0.5, y + 0.5)) * CELL
                edge = np.roll(box, -1, 0) - box
                if np.all(edge[:, 0] * (p - box)[:, 1] - edge[:, 1] * (p - box)[:, 0] >= 0):
                    self.cells[x, y] = kind

    def plot(self, x0, x1, y0, y1, facing, front=None):
        """A farm's plot: its dead garden, and a house when one fits."""
        self.cells[x0:x1, y0:y1] = GARDEN
        self.plots.append((x0, x1, y0, y1))
        return self.house(x0, x1, y0, y1, facing, front) or self.house(x0, x1, y0, y1, "across" if facing == "along" else "along", front)

    def farm(self, x0, x1, y0, y1, front, facing=None):
        """Plots side by side and behind each other, a house on each that has room for one."""
        deep, broad = x1 - x0, y1 - y0
        if broad >= 8:
            cut = y0 + broad // 2
            self.farm(x0, x1, y0, cut, front, facing)
            self.farm(x0, x1, cut, y1, front, facing)
        elif deep >= 8:
            cut = x0 + deep // 2 + int(self.rng.integers(0, 2)) * (deep % 2)
            self.farm(x0, cut, y0, y1, front, facing)
            self.farm(cut, x1, y0, y1, front, facing)
        else:
            self.plot(x0, x1, y0, y1, facing or ("across" if broad >= 4 and (deep < 5 or self.rng.random() < 0.5) else "along"), front)

    def yard(self, x0, x1, y0, y1, front):
        """A yard within a block, 20 to 28 m, closed on three sides: plots at its outer side, across its far end the shed or houses whose doors look down
        the yard at the camera, and between it and the road a plot more. IT IS OPEN TO THE CROSS LANE BEFORE IT, where the camera looks in, and a
        gap of 8 m at its far end leads to the road: two ways into every yard."""
        deep, broad = x1 - x0, y1 - y0
        outer = 4 if broad >= 9 else broad - 5
        rest = broad - outer
        wide = int(np.clip(rest - 3, *YARD_SIDES)) if rest >= 8 else min(rest, YARD_SIDES[1])
        by_road = rest - wide
        long = int(np.clip(deep - 4, *YARD_SIDES))
        # ALONG Y, from the outer side to the road's: the outer plots, the yard, the plot by the road.
        cuts = [0, outer, outer + wide, broad]
        (o0, o1), (a, b), (r0, r1) = [(y0 + cuts[k], y0 + cuts[k + 1]) if front > 0 else (y1 - cuts[k + 1], y1 - cuts[k]) for k in range(3)]
        self.cells[x0:x1, y0:y1] = GARDEN
        self.cells[x0 : x0 + long, a:b] = GROUND
        self.yards.append((x0, x0 + long, a, b))
        if by_road:
            self.cells[x0 + long - 2 : x0 + long, r0:r1] = GROUND
            self.plot(x0, x0 + long - 2, r0, r1, "across")
        far = (min(a, r0), max(b, r1))
        if self.shed is None and far[1] - far[0] >= 4:
            self.plots.append((x0 + long, x1, *far))
            room = (far[1] - far[0]) * CELL - SHED_SIZE[1] - 1.6
            x, y = (x0 + long) * CELL + 0.7 + SHED_SIZE[0] / 2, sum(far) / 2 * CELL + float(self.rng.uniform(-1, 1)) * room / 2
            self.shed = (x, y, -90.0 + float(self.rng.uniform(-4, 4)))
            self.under(corners(*self.shed, SHED_SIZE[1], SHED_SIZE[0]), SHED)
        else:
            self.farm(x0 + long, x1, *far, front, "across")
            if self.well is None:
                self.well = ((x0 + long // 2 + 0.5) * CELL, (a + wide // 2 + 0.5) * CELL, float(self.rng.uniform(0, 360)))
                self.cells[x0 + long // 2, a + wide // 2] = THING
        if outer >= 2:
            self.farm(x0, x1, o0, o1, front)

    def block(self, x0, x1, y0, y1, front):
        """What stands between the lanes: `front` is the side of the road, +1 when it lies at the block's higher Y."""
        deep, broad = x1 - x0, y1 - y0
        if broad <= 2:
            return
        if broad >= 7 and deep >= 8 and broad <= 15 and (len(self.yards) < 2 or self.rng.random() < 0.65):
            self.yard(x0, x1, y0, y1, front)
        elif broad >= 11:
            # TOO BROAD FOR A ROW OF FARMS: a lane runs through it.
            cut = y0 + broad // 2 + int(self.rng.integers(-1, 2))
            self.tracks.append(np.array([((x0 - 1) * CELL, cut * CELL), ((x1 + 1) * CELL, cut * CELL)]))
            self.block(x0, x1, y0, cut - 1, front)
            self.block(x0, x1, cut + 1, y1, front)
        else:
            self.farm(x0, x1, y0, y1, front)

    def blocks(self):
        for k, (x0, x1) in enumerate(self.bands):
            rows = np.flatnonzero(self.on_road[x0:x1].any(0))
            low, high = rows.min(), rows.max() + 1
            if k == self.special and self.outline == "green":
                self.green(x0, x1, k, low, high)
                continue
            if k == self.special:
                # THE ROAD FORKS round an island of houses and meets again behind it.
                a, b = self.middle - self.island, self.middle + self.island
                if self.side > 0:
                    high, low = b + 3, a - 3
                else:
                    low, high = a - 3, b + 3
                self.cells[x0:x1, a - 3 : b + 3] = GROUND
                self.farm(x0, x1, a, b, self.side)
                other = (a - 1.5 if self.side > 0 else b + 1.5) * CELL
                self.tracks.append(spline(np.array([((x0 - 3) * CELL, self.middle * CELL), (x0 * CELL, other), (x1 * CELL, other), ((x1 + 3) * CELL, self.middle * CELL)]), 2.0))
            self.block(x0, x1, self.left[k] + 2, low, 1)
            self.block(x0, x1, high, self.right[k] - 2, -1)

    def green(self, x0, x1, k, low, high):
        """A green with a hollow in its middle: the land dips there, mist and black water lie in it, and one walks round it. The road passes at one
        side, and farms stand at the other."""
        if self.side > 0:
            self.block(x0, x1, high, self.right[k] - 2, -1)
            edge = self.left[k] + 2
            self.farm(x0, x1, edge, edge + 4, 1)
            a, b = edge + 4, low
        else:
            self.block(x0, x1, self.left[k] + 2, low, 1)
            edge = self.right[k] - 6
            self.farm(x0, x1, edge, edge + 4, -1)
            a, b = high, edge
        middle = np.array(((x0 + x1) / 2, (a + b) / 2))
        reach = np.array(((x1 - x0) / 2 - 2.2, (b - a) / 2 - 2.2))
        gx, gy = np.meshgrid(np.arange(self.wide), np.arange(self.high), indexing="ij")
        away = np.hypot((gx + 0.5 - middle[0]) / reach[0], (gy + 0.5 - middle[1]) / reach[1])
        self.cells[(away < 1) & (self.cells == GROUND) & ~self.on_road] = HOLLOW
        self.green_hollow = (*(middle * CELL), *(reach * CELL))

    def graveyard(self):
        """Beds two ranks deep on both sides of the road: the nearest is open. Then the chapel, with old graves at its sides."""
        g, cells, rng = self.yard0, self.cells, self.rng
        rows = np.flatnonzero(self.on_road[g : g + 6].any(0))
        for first, open_ in ((g, True), (g + 4, False)):
            for edge, step, limit in ((rows.min(), -1, self.left[3] + 2), (rows.max() + 1, 1, self.right[3] - 2)):
                at = edge
                while (at - limit) * -step >= 3:
                    long = min(int(rng.integers(3, 6)), (at - limit) * -step)
                    y0, y1 = (at - long, at) if step < 0 else (at, at + long)
                    cells[first : first + 2, y0:y1] = OPEN if open_ else GRAVES
                    self.beds.append((first, first + 2, y0, y1, open_))
                    at += step * (long + 2)
        c0, m = g + 8, self.middle
        cells[c0 : c0 + CHAPEL_CELLS[0], self.left[3] + 1 : self.right[3] - 1] = GARDEN
        cells[c0 : c0 + CHAPEL_CELLS[0], m - 1 : m + 2] = CHAPEL
        for y0, y1 in ((max(self.left[3] + 1, m - 7), m - 2), (m + 3, min(self.right[3] - 1, m + 8))):
            cells[c0 : c0 + 2, y0:y1] = GRAVES
            self.beds.append((c0, c0 + 2, y0, y1, False))
        self.chapel = ((c0 + CHAPEL_CELLS[0] / 2) * CELL, (m + 0.5) * CELL, float(rng.uniform(-3, 3)))

    # what stands about ----------------------------------------------------------------------------------------------

    def keeps_its_paths(self):
        """Whether every walked cell lies in a square of 2 x 2 walked cells and can be reached."""
        return not narrow(self.cells).any() and not pinches(self.cells) and reached(self.cells, self.start).count() == (self.cells == GROUND).sum()

    def things(self):
        """Carts beside the road and in the yards, their shafts toward the city; coffins set down before the chapel's steps."""
        rng, cells, self.carts, self.coffins = self.rng, self.cells, [], []
        solid = ~np.isin(cells, (GROUND, BORDER))
        beside = np.zeros_like(solid)
        beside[:, 1:] |= solid[:, :-1]
        beside[:, :-1] |= solid[:, 1:]
        spots = [(x, y) for x, y in np.argwhere(beside & (cells == GROUND)) if 8 <= x < self.yard0 - 3 and cells[x + 1, y] == GROUND and beside[x + 1, y]]
        rng.shuffle(spots)
        for x, y in spots:
            if len(self.carts) == 4 or any(abs(x - cx / CELL) < 6 and abs(y - cy / CELL) < 4 for cx, cy, _ in self.carts):
                continue
            if to_line(np.array(((x + 1.0) * CELL, (y + 0.5) * CELL)), self.road) < 5.0:
                continue
            cells[x : x + 2, y] = THING
            if self.keeps_its_paths():
                self.carts.append(((x + 1.0) * CELL, (y + 0.5) * CELL, float(rng.normal(0, 5))))
            else:
                cells[x : x + 2, y] = GROUND
        # ON THE GARDEN BESIDE THE STEPS, where nobody walks.
        sx, sy = self.stairs
        for y, turn, lid in ((sy - 2, 74.0, 0.0), (sy + 2, 101.0, 27.0), (sy - 2, 96.0, None)):
            self.coffins.append(((sx + 1.3 + 0.35 * len(self.coffins)) * CELL, (y + 0.5) * CELL, turn, lid, 0.0))
        # UNDER THE SHED: two rows across it, some set on others, a third of the places empty.
        x, y, turn = self.shed
        c, s = np.cos(np.radians(turn)), np.sin(np.radians(turn))
        for u in np.arange(-5.6, 5.7, 0.86):
            for v in (-1.3, 1.3):
                if rng.random() < 0.36:
                    continue
                at = (x + c * u - s * v + rng.normal(0, 0.04), y + s * u + c * v + rng.normal(0, 0.05))
                two = rng.random() < 0.3
                for high in (0.0, 41.0)[: 1 + two]:
                    lid = 0.0 if two and not high else (0.0, 27.0, None)[int(rng.choice(3, p=(0.70, 0.20, 0.10)))]
                    self.coffins.append((*at, turn + 90.0 + float(rng.normal(0, 4)), lid, high))
        # SUPPER, LEFT STANDING before three doors, where the garden has room for it.
        self.props = []
        for house in self.houses:
            a = np.radians(house.turn)
            at = np.array((house.x, house.y)) + np.array((np.sin(a), -np.cos(a))) * (FORMS[house.form][0] / 2 + 1.7)
            if len(self.props) < 3 and cells[int(at[0] // CELL), int(at[1] // CELL)] == GARDEN and rng.random() < 0.5:
                self.props.append(("table", float(at[0]), float(at[1]), house.turn + float(rng.normal(0, 12))))

    def verge(self):
        """NO WAY IS WIDER THAN 12 M. Ground beside the road's three cells that is no yard and no lane becomes rough verge: nobody walks there, things
        lie there. A cell is given up only when every walked cell round it keeps a way 8 m wide and they stay joined to one another."""
        rng, cells = self.rng, self.cells
        for _ in range(6):
            spots = [(int(x), int(y)) for x, y in np.argwhere((cells == GROUND) & ~self.on_road) if 7 <= x < self.yard0 - 2]
            rng.shuffle(spots)
            changed = False
            for x, y in spots:
                if any(x0 <= x < x1 and y0 <= y < y1 for x0, x1, y0, y1 in self.yards):
                    continue
                if all(cells[x + dx, y + dy] == GROUND for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                    continue
                beside = [cells[x + dx, y + dy] for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))]
                cells[x, y] = BORDER if BORDER in beside else GARDEN
                part = cells[x - 2 : x + 3, y - 2 : y + 3]
                walked = part == GROUND
                ring = walked.copy()
                ring[[0, -1], :] = ring[:, [0, -1]] = False
                reach = np.zeros_like(walked)
                if ring.any():
                    reach[tuple(np.argwhere(ring)[0])] = True
                    for _ in range(12):
                        grown = reach.copy()
                        grown[1:] |= reach[:-1]
                        grown[:-1] |= reach[1:]
                        grown[:, 1:] |= reach[:, :-1]
                        grown[:, :-1] |= reach[:, 1:]
                        reach = grown & walked
                # NO PINCH: two cells nobody walks never meet at a corner with walked ground on both sides of it.
                pinch = any(not walked[2 + dx, 2 + dy] and walked[2 + dx, 2] and walked[2, 2 + dy] for dx in (-1, 1) for dy in (-1, 1))
                if part.shape != (5, 5) or pinch or (narrow(part) & ring).any() or (ring & ~reach).any():
                    cells[x, y] = GROUND
                else:
                    changed = True
            if not changed:
                break

    def scatter(self):
        """NO WIDE EMPTY GROUND. Where more than 16 m lie open, off the road and outside a yard, something lies in the middle with 8 m round it:
        two graves, open or closed, as they were dug beside the road when the graveyard was full; or coffins set down in a pile."""
        rng, cells = self.rng, self.cells
        spots = [(int(x), int(y)) for x, y in np.argwhere(cells == GROUND)]
        rng.shuffle(spots)
        for x, y in spots:
            if open_round(cells, self.road, self.yards, x, y):
                if rng.random() < 0.6:
                    open_ = bool(rng.random() < 0.6)
                    cells[x, y] = OPEN if open_ else GRAVES
                    self.beds.append((x, x + 1, y, y + 1, open_))
                else:
                    cells[x, y] = THING
                    at, turn = np.array((x + 0.5, y + 0.5)) * CELL, float(rng.uniform(0, 180))
                    c, s = np.cos(np.radians(turn)), np.sin(np.radians(turn))
                    for k, (u, v, high) in enumerate(((0.0, -0.42, 0.0), (0.05, 0.42, 0.0), (0.0, 0.0, 41.0), (0.3, 1.25, 0.0))[: int(rng.integers(2, 5))]):
                        lid = 0.0 if k < 2 else (0.0, 27.0, None)[int(rng.integers(3))]
                        self.coffins.append((at[0] + c * u - s * v, at[1] + s * u + c * v, turn + float(rng.normal(0, 5)), lid, high))

    def dress(self):
        """What was set down beside the ways and never fetched: in every third cell of garden that lies at walked ground, a coffin, a few of
        them, a lid or a spade. Nothing of it stands where one walks."""
        rng, cells = self.rng, self.cells
        for x, y in np.argwhere(cells == GARDEN):
            if not (cells[x - 1 : x + 2, y - 1 : y + 2] == GROUND).any() or rng.random() > 0.5:
                continue
            at = np.array((x + rng.uniform(0.3, 0.7), y + rng.uniform(0.3, 0.7))) * CELL
            if any(np.hypot(at[0] - h.x, at[1] - h.y) < FORMS[h.form][1] / 2 + 1.3 for h in self.houses):
                continue
            what, turn = rng.choice(("coffin", "coffins", "lid", "spade"), p=(0.40, 0.25, 0.25, 0.10)), float(rng.uniform(0, 180))
            c, s = np.cos(np.radians(turn)), np.sin(np.radians(turn))
            if what == "coffin":
                self.coffins.append((*at, turn, (0.0, 27.0, None)[int(rng.integers(3))], 0.0))
            elif what == "coffins":
                for u, v, high in ((0.0, -0.42, 0.0), (0.05, 0.42, 0.0), (0.0, 0.0, 41.0))[: int(rng.integers(2, 4))]:
                    self.coffins.append((at[0] + c * u - s * v, at[1] + s * u + c * v, turn + float(rng.normal(0, 5)), 0.0, high))
            else:
                self.props.append(("coffin_lid" if what == "lid" else "spade", float(at[0]), float(at[1]), turn))

    def graves(self):
        """Two files on every cell of a bed, one rank on each row; every stone at the far end of its grave."""
        rng, out = self.rng, []
        for x0, x1, y0, y1, open_ in self.beds:
            old = x0 >= self.yard0 + 8
            for x in range(x0, x1):
                for y in range(y0, y1):
                    for off in (1.0, 3.0):
                        if rng.random() < (0.16 if old else 0.05):
                            continue
                        state = 1 if open_ or (x == self.yard0 + 4 and rng.random() < 0.45) else 0
                        lean = rng.normal(0, 0.06) if rng.random() < (0.5 if old else 0.8) else rng.choice((-1, 1)) * rng.uniform(0.16, 0.34)
                        kind = rng.choice(5, p=(0.2, 0.1, 0.2, 0.25, 0.25) if old else (0.40, 0.17, 0.17, 0.13, 0.13))
                        out.append([x * CELL + 3.2 + rng.normal(0, 0.10), y * CELL + off + rng.normal(0, 0.10), state, int(kind), rng.uniform(0.82, 1.2), float(lean)])
        closed = [g for g in out if not g[2] and g[0] > (self.yard0 + 5) * CELL and g[0] < (self.yard0 + 6) * CELL]
        if closed:
            # ONE IS JUST BEING BROKEN OPEN, in the last rank before the chapel, nearest to the road.
            min(closed, key=lambda g: abs(g[1] - (self.middle + 0.5) * CELL))[2] = 2
        # A FEW OLD ONES IN THE GARDENS: they look the same way.
        for x0, _, y0, _ in self.plots:
            if rng.random() < 0.4 and self.cells[x0, y0] == GARDEN and self.cells[x0, y0 + 1] == GARDEN:
                for off in (1.0, 2.9, 4.8)[: int(rng.integers(2, 4))]:
                    out.append([x0 * CELL + 2.9 + rng.normal(0, 0.1), y0 * CELL + off, 0, int(rng.choice(5)), rng.uniform(0.8, 1.0), float(rng.normal(0, 0.12))])
        return out

    def fences(self):
        """Where a garden or the border meets walked ground: a fence or a dry wall along the cell's side, each plot's side in one kind, with gaps."""
        rng, cells, out = self.rng, self.cells, []
        kind = {}
        for (dx, dy) in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            for x, y in np.argwhere(cells == GROUND):
                other = cells[x + dx, y + dy]
                # A HOUSE'S WALL AND THE SHED'S OPEN SIDE need none.
                if other not in (GARDEN, BORDER):
                    continue
                # THE NEAR SIDE OF THE LAND STAYS LOW AND OPEN: walls there, never fences with rags.
                key = (int(other), dx, dy, (x if dx else y) + (dx + dy > 0), (y if dx else x) // 6)
                if key not in kind:
                    kind[key] = rng.choice(("wall", "fence", ""), p=(0.62, 0.23, 0.15) if other == BORDER else (0.2, 0.62, 0.18))
                if not kind[key] or rng.random() < 0.10:
                    continue
                # NOTHING HIGHER THAN A WALL between the camera and walked ground: a fence there becomes a wall.
                sort = "wall" if dx == -1 else str(kind[key])
                a = np.array((x + 0.5 + dx / 2, y + 0.5 + dy / 2)) * CELL
                half = np.array((dy, dx)) * CELL / 2
                out.append((*(a - half), *(a + half), sort))
        return out

    def trees(self):
        """Bare trees round the land, to 32 m outside it, and a few in the gardens. NONE BEFORE WALKED GROUND: a grown tree stands where it hides none,
        a sapling where it hides a line of it at most."""
        rng, out, pad = self.rng, [], TREES_REACH
        cells = np.pad(self.cells, pad, constant_values=BORDER)
        inside = cells != BORDER
        near, far = np.zeros_like(inside), np.zeros_like(inside)
        for dx in range(-6, 7):
            for dy in range(-6, 7):
                shifted = np.roll(inside, (dx, dy), (0, 1))
                far |= shifted
                if max(abs(dx), abs(dy)) <= 2:
                    near |= shifted

        def free(x, y, before, behind, aside):
            return not (cells[max(x - before, 0) : x + behind + 1, max(y - aside, 0) : y + aside + 1] == GROUND).any()

        def place(x, y, low, high):
            return (x - pad + rng.uniform(low, high)) * CELL, (y - pad + rng.uniform(low, high)) * CELL

        for x, y in np.argwhere(~inside):
            if rng.random() > (0.62 if near[x, y] else 0.34 if far[x, y] else 0.10):
                continue
            # A GROWN TREE hides 9 m behind it and its branches reach 9 m to each side: it stands where none of that is walked. A sapling hides a line.
            if free(x, y, *TREE_ROOM):
                out.append((*place(x, y, 0.2, 0.8), float(rng.uniform(0.75, 1.35))))
            elif free(x, y, *SAPLING_ROOM) and rng.random() < 0.7:
                out.append((*place(x, y, 0.2, 0.8), float(rng.uniform(0.28, 0.42))))
        for x, y in np.argwhere(cells == GARDEN):
            if free(x, y, *TREE_ROOM) and rng.random() < 0.3:
                at = place(x, y, 0.3, 0.7)
                if all(np.hypot(at[0] - h.x, at[1] - h.y) > FORMS[h.form][1] / 2 + 2.5 for h in self.houses) and np.hypot(at[0] - self.shed[0], at[1] - self.shed[1]) > 9 and np.hypot(at[0] - self.chapel[0], at[1] - self.chapel[1]) > 15:
                    out.append((*at, float(rng.uniform(0.8, 1.2))))
        return out

    def hollows(self):
        """Dips in the land outside the lanes, where mist and black water lie."""
        rng, out = self.rng, []
        for k, (x0, x1) in enumerate(self.bands):
            for edge, way in ((self.left[k], -1), (self.right[k], 1)):
                if rng.random() < 0.6:
                    out.append((float(rng.uniform(x0 + 2, x1 - 2)) * CELL, (edge + way * rng.uniform(2.2, 3.2)) * CELL, float(rng.uniform(7, 11)), float(rng.uniform(120, 180))))
        if hasattr(self, "green_hollow"):
            x, y, rx, ry = self.green_hollow
            out.append((x, y, (rx, ry), 150.0))
        return out

    def far_houses(self):
        """A second row below the edge, half in the mist."""
        rng = self.rng
        for x in np.arange(12, self.wide - 4, 11.0):
            for y, turn in ((-1.5, 80.0), (self.high + 1.5, 100.0)):
                if rng.random() < 0.75:
                    self.houses.append(House((x + rng.uniform(-2, 2)) * CELL, (y + rng.uniform(-1, 1)) * CELL, turn + float(rng.uniform(-25, 25)), str(rng.choice(("prop", "barn", "fallen", "chimney"))), far=True))

    def plan(self):
        if not self.frame():
            return None
        self.lanes()
        self.blocks()
        self.graveyard()
        if self.shed is None or self.well is None or not self.keeps_its_paths():
            return None
        self.verge()
        if not self.keeps_its_paths():
            return None
        self.things()
        self.scatter()
        self.dress()
        if self.lit:
            # THE ONE LIT WINDOW: in a house whose door looks at the camera, the one nearest to the middle of the floor.
            across = [h for h in self.houses if abs(h.turn + 90) < 20 and h.form != "small"]
            if not across:
                return None
            house = min(across, key=lambda h: abs(h.x - self.wide * CELL / 2) + abs(h.y - self.high * CELL / 2))
            # ONE MODEL has the lit window, and it is no larger than the house that stood here.
            house.lit, house.form = True, "chimney"
        graves, fences, trees, hollows = self.graves(), self.fences(), self.trees(), self.hollows()
        # A SPADE stands in the earth of the grave that is just being opened.
        self.props += [("spade", g[0] - 1.9, g[1] + 0.75, 0.0) for g in graves if g[2] == 2]
        self.far_houses()
        return Plan(self.seed, self.floor, self.outline, self.cells, self.start, self.stairs, self.road, self.tracks, self.houses, self.shed, self.chapel, self.well, self.beds, self.yards, self.plots,
                    graves, hollows, self.carts, self.coffins, fences, trees, self.props)


def reached(cells, start):
    """Which walked cells can be walked to from `start`, and in how many steps: -1 where none."""
    steps = np.full(cells.shape, -1, int)
    steps[start] = 0
    edge = [tuple(start)]
    while edge:
        after = []
        for x, y in edge:
            for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                if 0 <= nx < cells.shape[0] and 0 <= ny < cells.shape[1] and cells[nx, ny] == GROUND and steps[nx, ny] < 0:
                    steps[nx, ny] = steps[x, y] + 1
                    after.append((nx, ny))
        edge = after
    return np.ma.masked_less(steps, 0)


def narrow(cells):
    """Walked cells that lie in no square of 2 x 2 walked cells: a path narrower than 8 m."""
    walked = cells == GROUND
    square = walked[:-1, :-1] & walked[1:, :-1] & walked[:-1, 1:] & walked[1:, 1:]
    wide = np.zeros_like(walked)
    for dx in (0, 1):
        for dy in (0, 1):
            wide[dx : dx + square.shape[0], dy : dy + square.shape[1]] |= square
    return walked & ~wide


def open_round(cells, road, yards, x, y):
    """Whether a walked cell has only walked cells within 8 m on every side, off the road's tracks and outside every yard."""
    if x < 2 or y < 2 or not (cells[x - 2 : x + 3, y - 2 : y + 3] == GROUND).all() or any(x0 <= x < x1 and y0 <= y < y1 for x0, x1, y0, y1 in yards):
        return False
    return to_line(np.array((x + 0.5, y + 0.5)) * CELL, road) > 5.0


def pinches(cells):
    """Corners at which two cells nobody walks meet with walked ground on both sides: no body passes, and what should be walked round is joined."""
    walked = cells == GROUND
    a, b, c, d = walked[:-1, :-1], walked[1:, 1:], walked[1:, :-1], walked[:-1, 1:]
    return int(((a & b & ~c & ~d) | (~a & ~b & c & d)).sum())


def islands(cells):
    """What can be walked round: every piece of cells that are not walked and that does not reach the border. A number for each cell, 0 where none."""
    closed = cells != GROUND
    number, out = 0, np.zeros(cells.shape, int)
    seen = np.zeros(cells.shape, bool)
    for x, y in np.argwhere(closed):
        if seen[x, y]:
            continue
        piece, edge, at_border = [], [(x, y)], False
        seen[x, y] = True
        while edge:
            a, b = edge.pop()
            piece.append((a, b))
            at_border |= cells[a, b] == BORDER
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    nx, ny = a + dx, b + dy
                    if 0 <= nx < cells.shape[0] and 0 <= ny < cells.shape[1] and closed[nx, ny] and not seen[nx, ny]:
                        seen[nx, ny] = True
                        edge.append((nx, ny))
        if not at_border:
            number += 1
            for a, b in piece:
                out[a, b] = number
    return out


def faults(plan):
    """Every rule of `docs/Death_Village_Plan.md` this floor breaks, in words. Empty when it keeps them all."""
    out, cells = [], plan.cells
    wide, high = cells.shape
    ground = int(plan.walked.sum())
    if not LEAST_GROUND <= ground <= MOST_GROUND:
        out.append(f"{ground} cells are walked on, not {LEAST_GROUND} to {MOST_GROUND}")
    if wide * wide + high * high > MOST_DIAGONAL**2:
        out.append(f"{wide} by {high} cells is more than {MOST_DIAGONAL} from corner to corner")
    steps = reached(cells, plan.start)
    if steps.count() != ground:
        out.append(f"{ground - steps.count()} walked cells cannot be reached")
    if narrow(cells).any():
        out.append(f"{int(narrow(cells).sum())} walked cells lie on a path narrower than 8 m")
    if pinches(cells):
        out.append(f"{pinches(cells)} corners pinch a way shut")
    to_stairs = steps[plan.stairs] if steps[plan.stairs] is not np.ma.masked else -1
    if to_stairs < LEAST_STEPS or to_stairs * 10 < LEAST_TENTHS_OF_LONGEST * steps.max():
        out.append(f"the stairs are {to_stairs} steps from the gate; the longest walk is {steps.max()}")
    round_ = islands(cells)
    if round_.max() < LEAST_LOOPS:
        out.append(f"only {round_.max()} pieces can be walked round")
    near = [h for h in plan.houses if not h.far]
    if len(near) < LEAST_HOUSES:
        out.append(f"only {len(near)} houses")
    for house in near:
        if not round_[int(house.x // CELL), int(house.y // CELL)]:
            out.append(f"the house at {house.x:.0f}, {house.y:.0f} cannot be walked round")
        behind = [c for c in hidden(roof_points(house)) if 0 <= c[0] < wide and 0 <= c[1] < high and cells[c] == GROUND]
        if behind:
            out.append(f"the roof of the house at {house.x:.0f}, {house.y:.0f} hides walked ground at {behind[0]}")
    for x, y, size in plan.trees:
        before, behind, aside = TREE_ROOM if size >= GROWN else SAPLING_ROOM
        i, j = int(x // CELL), int(y // CELL)
        if (cells[max(i - before, 0) : max(i + behind + 1, 0), max(j - aside, 0) : max(j + aside + 1, 0)] == GROUND).any():
            out.append(f"the tree at {x:.0f}, {y:.0f} stands before walked ground")
    empty = sum(open_round(cells, plan.road, plan.yards, int(x), int(y)) for x, y in np.argwhere(cells == GROUND))
    if empty:
        out.append(f"{empty} walked cells lie in the middle of empty ground wider than 16 m")
    yards = [y for y in plan.yards if YARD_SIDES[0] <= y[1] - y[0] <= YARD_SIDES[1] and YARD_SIDES[0] <= y[3] - y[2] <= YARD_SIDES[1]]
    if len(yards) < LEAST_YARDS:
        out.append(f"only {len(yards)} yards of 20 to 28 m")
    if sum(h.lit for h in plan.houses) > 1:
        out.append("more than one lit window")
    shed = corners(*plan.shed, SHED_SIZE[1], SHED_SIZE[0])
    if any(cells[c] == GROUND for c in hidden(np.c_[shed, np.full(4, SHED_HIGH)]) if 0 <= c[0] < wide and 0 <= c[1] < high):
        out.append("the shed's roof hides walked ground")
    return out


def make(seed, floor=1, lit=False):
    """A floor that keeps every rule, or an error after `MOST_ATTEMPTS`."""
    for attempt in range(MOST_ATTEMPTS):
        plan = Maker(np.random.default_rng([seed, floor, attempt]), seed, floor, lit).plan()
        if plan is not None and not faults(plan):
            plan.attempt = attempt
            return plan
    raise RuntimeError(f"no village for seed {seed}, floor {floor}")


# the land ---------------------------------------------------------------------------------------------------------------


def noise(p, size, seed):
    """Smooth noise between -1 and 1 at places in metres; lumps `size` metres wide."""
    p = np.asarray(p, float) / size
    rng = np.random.default_rng(seed)
    table = rng.uniform(-1, 1, (64, 64))
    i, j = np.floor(p[..., 0]).astype(int), np.floor(p[..., 1]).astype(int)
    s, t = p[..., 0] - i, p[..., 1] - j
    s, t = s * s * (3 - 2 * s), t * t * (3 - 2 * t)
    at = lambda a, b: table[a % 64, b % 64]  # noqa: E731
    return (at(i, j) * (1 - s) + at(i + 1, j) * s) * (1 - t) + (at(i, j + 1) * (1 - s) + at(i + 1, j + 1) * s) * t


def away_from(mask, most):
    """How many grid steps each place lies from the nearest true one, up to `most`."""
    far = np.where(mask, 0.0, float(most))
    for _ in range(int(most * 1.5)):
        before = far
        padded = np.pad(far, 1, constant_values=most)
        straight = np.minimum.reduce((padded[:-2, 1:-1], padded[2:, 1:-1], padded[1:-1, :-2], padded[1:-1, 2:])) + 1.0
        aslant = np.minimum.reduce((padded[:-2, :-2], padded[2:, :-2], padded[:-2, 2:], padded[2:, 2:])) + 1.4142
        far = np.minimum(far, np.minimum(straight, aslant))
        if np.array_equal(far, before):
            break
    return far


@dataclasses.dataclass
class Land:
    """The floor as a grid of places `step` metres apart, `margin` metres past the plan on every side. Heights in centimetres over the walked ground."""

    step: float
    margin: float
    height: np.ndarray
    #: How trodden a place is (the road 1, a lane's track less), how much frost lies, how freshly dug it is, and how wet (the bottom of a hollow).
    way: np.ndarray
    frost: np.ndarray
    fresh: np.ndarray
    wet: np.ndarray
    #: Metres from the land's edge: above 0 inside. And along and across the road, in metres, for its cart tracks.
    rim: np.ndarray
    along: np.ndarray
    across: np.ndarray
    kind: np.ndarray
    #: How much of a place is the road itself, with its cart tracks, and not a lane or a yard.
    road: np.ndarray

    def places(self):
        gx, gy = np.meshgrid(np.arange(self.height.shape[0]), np.arange(self.height.shape[1]), indexing="ij")
        return np.stack((gx, gy), -1) * self.step - self.margin

    def at(self, x, y):
        i = np.clip(((np.asarray(x) + self.margin) / self.step).round().astype(int), 0, self.height.shape[0] - 1)
        j = np.clip(((np.asarray(y) + self.margin) / self.step).round().astype(int), 0, self.height.shape[1] - 1)
        return self.height[i, j]


#: The water in a hollow lies this far below the walked ground, and the mist over it this high.
WATER_CM = -95.0
#: No land this near before walked ground, as the camera looks, is higher: it would hide a creature (`FCataclysmIslandTerrain::MostNearWalkedGroundCm`).
MOST_NEAR_CM, NEAR_M = 78.0, 12.0


def land(plan, step=0.5, margin=44.0):
    """The land of a plan: level where one walks, with dips, a knoll under the chapel, and a brink past which it falls into the mist."""
    cells = plan.cells
    wide, high = cells.shape
    shape = (int((wide * CELL + 2 * margin) / step) + 1, int((high * CELL + 2 * margin) / step) + 1)
    gx, gy = np.meshgrid(np.arange(shape[0]), np.arange(shape[1]), indexing="ij")
    p = np.stack((gx, gy), -1) * step - margin
    ci, cj = np.clip((p[..., 0] // CELL).astype(int), 0, wide - 1), np.clip((p[..., 1] // CELL).astype(int), 0, high - 1)
    off = (p[..., 0] < 0) | (p[..., 0] >= wide * CELL) | (p[..., 1] < 0) | (p[..., 1] >= high * CELL)
    kind = np.where(off, BORDER, cells[ci, cj])
    inside, walked = kind != BORDER, kind == GROUND
    # LEVEL: where one walks, where something stands, and the beds of graves, which are pieces of their own that lie in the land's place.
    level = ~np.isin(kind, (BORDER, GARDEN, HOLLOW))
    most = int(60 / step)
    # THE EDGE IS TORN, never a row of cells' sides: it wanders by up to 1.6 m, outward only, so no walked ground is lost.
    rim = (away_from(~inside, most) - away_from(inside, most)) * step
    rim = rim + 1.0 + 0.9 * noise(p, 9.0, plan.seed + 1) + 0.5 * noise(p, 3.5, plan.seed + 2)
    from_walked = away_from(walked, int(NEAR_M / step) + 2) * step
    from_level = np.minimum(from_walked, away_from(level, 8) * step)
    rough, middle, broad = noise(p, 1.6, 3), noise(p, 6.5, 4), noise(p, 30.0, 5)
    lift = (26.0 * broad + 11.0 * middle + 3.0 * rough) * smooth((from_level - 0.3) / 2.2)
    # A BANK along the walked ground's edge in the border, where the walls and the trees stand; never where the camera looks over it.
    bank = smooth((from_walked - 0.2) / 1.2) * smooth((6.0 - from_walked) / 3.0) * (kind == BORDER) * smooth((p[..., 0] - 6 * CELL) / 8.0)
    lift += (26 + 14 * middle) * bank
    # THE KNOLL under the chapel and its old graves.
    cx, cy, _ = plan.chapel
    lift += 55 * smooth((p[..., 0] - (cx - 14.5)) / 4.0) * smooth((26.0 - np.abs(p[..., 1] - cy)) / 10.0) * smooth((from_level - 0.25) / 2.0)
    lift = np.minimum(lift, np.where(from_walked < NEAR_M, MOST_NEAR_CM - 3.0, np.inf))
    # THE LAND FALLS AWAY into the mist: a brink of half a metre, then a slope.
    lift -= 900 * smooth((0.6 - rim) / 30.0) + (48 + 30 * broad) * smooth((0.5 - rim) / 1.3)
    wet = np.zeros(shape)
    for x, y, r, deep in plan.hollows:
        r = np.broadcast_to(np.asarray(r, float), (2,))
        far = np.hypot((p[..., 0] - x) / r[0], (p[..., 1] - y) / r[1]) + 0.10 * middle + 0.05 * rough
        dip = smooth((1.0 - far) / 0.55) * smooth((from_level - 0.2) / 1.2)
        lift -= deep * dip
        wet = np.maximum(wet, smooth((0.62 - far) / 0.12) * ~level)
    lift[level] = 0.0
    # WHAT IS TRODDEN: the road, 3.6 to 4.6 m wide with torn sides, and the lanes' tracks.
    road = to_line(p, plan.road[::3])
    way = smooth((1.95 + 0.45 * middle + 0.30 * rough + 0.25 * broad - road) / 0.55 + 0.5)
    on_road = way * walked
    for track in plan.tracks:
        way = np.maximum(way, 0.55 * smooth((0.9 + 0.5 * middle + 0.3 * rough - to_line(p, track)) / 0.6 + 0.5))
    for x0, x1, y0, y1 in plan.yards:
        middle_ = np.array(((x0 + x1) / 2, (y0 + y1) / 2)) * CELL
        way = np.maximum(way, 0.5 * smooth(1.2 - np.hypot(*((p - middle_) / (np.array((x1 - x0, y1 - y0)) * CELL / 2)).transpose(2, 0, 1)) + 0.5 * middle))
    # WHERE ONE CAN WALK IS SEEN: all walked ground is trodden bare, a little less than the road, with a torn edge half a metre inside it.
    way = np.maximum(way, 0.5 * smooth((away_from(~walked, 6) * step - 0.3 - 0.35 * middle - 0.2 * rough) / 0.9)) * walked
    # GRAVES: a mound before each stone, toward the city; freshly dug round an open one.
    fresh = np.zeros(shape)
    a = np.radians(CITY_DEGREES)
    toward = np.array((-np.cos(a), -np.sin(a)))
    for x, y, state, _, size, _ in plan.graves:
        if cells[int(x // CELL), int(y // CELL)] in (GRAVES, OPEN):
            continue
        i0, i1 = int((x - 3.4 + margin) / step), int((x + 1.2 + margin) / step)
        j0, j1 = int((y - 1.6 + margin) / step), int((y + 1.6 + margin) / step)
        part = (slice(i0, i1), slice(j0, j1))
        q = p[part] - (x, y)
        u, v = q @ toward, q @ np.array((-toward[1], toward[0]))
        hill = np.exp(-(((u - 1.15) / 1.0) ** 4) - (v / 0.42) ** 4)
        if state != 1:
            lift[part] += 24 * size * hill * (1 + 0.5 * rough[part])
        fresh[part] = np.maximum(fresh[part], np.clip(hill * 1.3, 0, 1) * (1.0 if state else 0.7))
    # WHERE FROST MAY LIE: not where feet and wheels go, not on dug earth, not on water. Its patches are the surface's, by the place in the world.
    frost = smooth(1.0 - 0.9 * way - 1.3 * fresh - 2 * wet)
    # ALONG AND ACROSS THE ROAD, for the cart tracks that are laid on it.
    line = plan.road
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    best, along, across = np.full(shape, np.inf), np.zeros(shape), np.zeros(shape)
    for k in range(0, len(line) - 1, 2):
        q0, q1 = line[k], line[min(k + 2, len(line) - 1)]
        d = q1 - q0
        long = max(np.linalg.norm(d), 1e-6)
        d = d / long
        t = np.clip((p - q0) @ d, 0, long)
        off_ = p - q0 - t[..., None] * d
        r = np.linalg.norm(off_, axis=-1)
        new = r < best
        best[new], along[new], across[new] = r[new], run[k] + t[new], (off_[..., 1] * d[0] - off_[..., 0] * d[1])[new]
    return Land(step, margin, lift, way, frost, fresh, wet, rim, along, across, kind, on_road)


# a drawing --------------------------------------------------------------------------------------------------------------

COLOURS = {BORDER: (38, 44, 52), GROUND: (150, 146, 138), HOUSE: (70, 62, 56), GARDEN: (96, 100, 88), GRAVES: (120, 112, 150), OPEN: (40, 24, 60), HOLLOW: (30, 60, 90), SHED: (120, 90, 50), THING: (190, 140, 60), CHAPEL: (200, 200, 210)}


def drawing(plan, path, dot=10):
    """The plan from above, the chapel at the top as on the screen."""
    from PIL import Image, ImageDraw

    wide, high = plan.cells.shape
    image = Image.new("RGB", (high * dot, wide * dot))
    draw = ImageDraw.Draw(image)

    def at(x, y):
        return (y / CELL * dot, (wide - x / CELL) * dot)

    for x in range(wide):
        for y in range(high):
            draw.rectangle((*at((x + 1) * CELL, y * CELL), *at(x * CELL, (y + 1) * CELL)), COLOURS[int(plan.cells[x, y])])
    draw.line([at(*p) for p in plan.road], (98, 84, 66), max(2, dot * 4 // 10))
    for track in plan.tracks:
        draw.line([at(*p) for p in track], (128, 118, 104), 1)
    for house in plan.houses:
        box = corners(house.x, house.y, house.turn, FORMS[house.form][1], FORMS[house.form][0])
        draw.polygon([at(*p) for p in box], (250, 220, 120) if house.lit else (30, 26, 24), (0, 0, 0))
    draw.polygon([at(*p) for p in corners(*plan.shed, SHED_SIZE[1], SHED_SIZE[0])], None, (255, 180, 80))
    for x0, y0, x1, y1, kind in plan.fences:
        draw.line((*at(x0, y0), *at(x1, y1)), (210, 210, 200) if kind == "wall" else (150, 110, 70), 1)
    for x, y, state, *_ in plan.graves:
        draw.point(at(x, y), (255, 255, 255) if not state else (255, 80, 80))
    for x, y, _ in plan.trees:
        draw.ellipse((*at(x + 1.2, y - 1.2), *at(x - 1.2, y + 1.2)), None, (20, 20, 20))
    for x, y, _ in plan.carts:
        draw.rectangle((*at(x + 3, y - 1), *at(x - 3, y + 1)), (230, 170, 80))
    for cell, colour in ((plan.start, (80, 255, 80)), (plan.stairs, (255, 60, 60))):
        draw.rectangle((*at((cell[0] + 1) * CELL, cell[1] * CELL), *at(cell[0] * CELL, (cell[1] + 1) * CELL)), None, colour, 2)
    image.save(path)


def main():
    seed, floor = int(sys.argv[1]), int(sys.argv[2]) if len(sys.argv) > 2 else 1
    plan = make(seed, floor, lit=True)
    steps = reached(plan.cells, plan.start)
    print(f"seed {seed} floor {floor}: {plan.outline}, {plan.cells.shape[0]} by {plan.cells.shape[1]} cells, attempt {plan.attempt}; {int(plan.walked.sum())} walked, {plan.enemies()} enemies; "
          f"{steps[plan.stairs]} steps to the stairs, the longest walk {steps.max()}; {islands(plan.cells).max()} pieces to walk round; {sum(not h.far for h in plan.houses)} houses, "
          f"{len(plan.yards)} yards, {len(plan.graves)} graves ({sum(g[2] == 1 for g in plan.graves)} open), {len(plan.trees)} trees, {len(plan.carts)} carts, {len(plan.fences)} sides fenced")
    if len(sys.argv) > 3:
        drawing(plan, sys.argv[3])


if __name__ == "__main__":
    main()
