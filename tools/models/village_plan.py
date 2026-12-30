"""Death's silent village as a dungeon floor made by chance: what each cell is and where every piece stands. Numbers only, no Blender.

    python tools/models/village_plan.py <seed> [floor] [picture.png] [outline]     one floor: the rules it keeps, and a drawing from above
    python tools/models/village_plan.py many <how many seeds>                      the rules' result over so many seeds

THE MODEL OF WHAT THE GAME WILL DO (`FCataclysmVillagePlan`, stage 2 of `docs/Death_Village_Plan.md`): `village_draw.py` draws its floors, and
the tests hold it to the rules. A cell is 4 x 4 m, as on every floor. X IS UP THE SCREEN; the camera looks along +X, 60 degrees down, and never
turns; the city the player comes from lies at -X. Y is across, to the right. Cells are `cells[x, y]`; places are metres from the grid's corner.
A piece's `turn` is in degrees ON THE SCREEN, against the clock: at 0 a house's long side lies across the screen and its door looks at the camera.

NOT A TOWN PLAN. The village is cut into blocks the way dried mud cracks: places are thrown into its outline by chance and every block is the
land nearest to one of them, measured over ground that noise has pulled out of true. The ways are where two blocks meet, so they bend, meet in
threes and never run in rows; one runs all round the village. A way that runs away from the camera is 12 m wide, the others 8 m. Where three
meet there may be a yard of 20 to 24 m with a well or a cart in its middle. Five OUTLINES differ in the village's shape and in where the
chapel with its graves lies: at the far end, on a mound in the middle with the way round it, at one side, between two hamlets, at a wood.

HOUSES STAND AT THE WAY, at the edge of their block that is nearest the camera or at its sides, door to the way, garden behind them: a roof
hides the ground behind it from the camera, and that ground must be the garden. The far side of a block, which is the near side of the way
beyond it, has low things only: fences, walls, rows of graves, carts.

ONLY `GROUND` IS WALKED ON. Everything else stops bodies at the side of its cell and lets shots pass; open graves and the pond are drops that
leaps go over as well. What stands at a way stands along its SMOOTHED edge and not along the sides of cells.
"""

from __future__ import annotations

import dataclasses
import sys

import numpy as np

CELL = 4.0
BORDER, GROUND, HOUSE, GARDEN, GRAVES, OPEN, HOLLOW, SHED, THING, CHAPEL = range(10)
NAMES = ("border", "ground", "house", "garden", "graves", "open graves", "hollow", "shed", "thing", "chapel")
OUTLINES = ("end", "mound", "side", "hamlets", "wood")
#: The grid: 68 x 68 cells, the village in its middle. A place for every metre in it holds how far the ways are (`Plan.far`).
CELLS, FINE = 68, 4
MIDDLE = CELLS * CELL / 2

#: As the lava islands: a carved floor has 969 cells to walk on, and a creature must be able to see across a floor (300 m).
LEAST_GROUND, MOST_GROUND, MOST_DIAGONAL = 850, 1050, 75
#: `FCataclysmFloorPopulation::EnemiesPerWalkableCell`: the same in every tier, so a village holds what a hall of its size holds.
ENEMIES_PER_CELL = 0.24
#: The walk from the gate to the stairs in cells, and its least share of the longest walk on the floor, in tenths: the chapel is not
#: always at the far end (on its mound in the middle it is as near to the gate as to anything), so 100 m and three tenths are asked.
LEAST_STEPS, LEAST_TENTHS_OF_LONGEST = 24, 3
#: Yards: 20 to 28 m. Paths: no walked cell lies outside a square of 2 x 2 walked cells, which is 8 m.
YARD_SIDES = (5, 7)
LEAST_YARDS, LEAST_LOOPS, LEAST_HOUSES = 2, 6, 6
#: What the camera hides behind a point that stands so high: its height times this (the tangent of 30 degrees).
BEHIND = 0.5774
#: Every gravestone looks at the city: toward -X, turned by this many degrees. One number for a whole dungeon.
CITY_DEGREES = 8.0
MOST_ATTEMPTS = 60
#: A tree of this size or more is grown. No cell is walked this many cells before it, behind it (as the camera looks) and to each side; a sapling's.
GROWN, TREE_ROOM, SAPLING_ROOM = 0.6, (1, 5, 3), (0, 2, 0)

#: THE CAMERA'S PICTURE on level ground with its arm at 8 m, 2560 x 1080: from 3.1 m before the player to 5.1 m beyond, 7.0 m to each side at
#: its near edge and 11.5 m at its far one. In it, from every walked cell: a large thing within 9 m, and six small ones.
PICTURE = (3.1, 5.1, 7.0, 11.5)
LARGE_WITHIN, LEAST_SMALL, STONES_IN_A_ROW = 9.0, 6, 3

#: A house's width, length, wall height and roof height in metres. Its long side is its own X, its door is in its own -Y side.
FORMS = {
    "chimney": (6.8, 9.5, 2.9, 4.6), "prop": (7.4, 11.0, 3.1, 4.6), "fallen": (7.6, 11.6, 3.3, 4.7),
    "barn": (8.0, 15.6, 3.5, 4.4), "half": (7.0, 10.0, 3.0, 4.6), "small": (6.0, 7.4, 2.7, 4.0),
}
#: The two makes of every form, and the one with the lit window
MAKES, LIT_MAKE = (0, 2), 1
#: A shed's length, how far it reaches behind its own middle and before it (the coffins stand before it), and its height, in metres
SHEDS = {"shed_1": (15.4, 3.4, 7.4, 3.8), "shed_2": (10.8, 3.4, 7.4, 3.8), "shed_3": (7.9, 3.4, 7.4, 3.8)}
#: The chapel in its own measure: its door is at its -X end, under the spire. From, to along it and half its width; ridge and spire height;
#: how much of its length the spire stands over.
CHAPEL_BOX, CHAPEL_HIGH, SPIRE_HIGH, SPIRE_LONG = (-16.8, 8.8, 5.7), 11.8, 24.6, 8.0
#: An open grave's own ground: 4 m up the screen, 2 m across; its stone stands here in it.
STRIP, STONE = (4.0, 2.0), np.array((1.4, 0.36))
#: Pieces of `village_pieces.CATALOGUE` the plan sets down
CARTS, FENCES, WALLS, HEDGES, TREES = ("cart_1", "cart_2"), ("fence_1", "fence_2", "fence_3"), ("wall_1", "wall_2"), ("hedge_1", "hedge_2"), 4
COFFINS = tuple(f"coffin_{kind}_{k}" for kind in ("shut", "ajar", "open", "bones") for k in (1, 2))
LIDS, BONES = tuple(f"lid_{k}" for k in range(1, 5)), tuple(f"bones_{k}" for k in range(1, 5))
ODD = ("spade", "bucket", "crate", "skulls", "skulls", "spade")
#: What may lie on walked ground, because nothing stops at it and nothing is hidden by it
PRINTS = ("prints_1", "prints_2", "prints_3")
LOOSE = tuple(f"loose_bones_{k}" for k in range(1, 10))
FLAT = LIDS + ("skulls", "cloth_1", "cloth_2") + LOOSE + PRINTS
#: What is laid on a way where its picture lacks small things, besides the trails: a cloth is the rarest
LIE = LIDS + ("skulls",) + LOOSE + ("cloth_1", "cloth_2")
#: A cart in its own measure: from, to along it, and half its width
CART_BOX = (-4.0, 1.8, 1.2)
#: No second heap of bones within this many metres: none comes twice in a view. No second house of the same make within this.
BONES_APART, SAME_HOUSE_APART, CLOTHS_APART, SAME_APART = 30.0, 30.0, 30.0, 15.0


@dataclasses.dataclass
class House:
    x: float
    y: float
    turn: float
    form: str
    make: int = 0
    lit: bool = False

    @property
    def name(self):
        return f"house_{self.form}_{self.make}"


@dataclasses.dataclass
class Thing:
    name: str
    x: float
    y: float
    turn: float
    #: "large" (a cart, a well, a shed), "small", or "flat" (lies on walked ground)
    kind: str = "small"


@dataclasses.dataclass
class Plan:
    seed: int
    floor: int
    outline: str
    cells: np.ndarray
    #: which block each cell belongs to: 0 outside the village
    block: np.ndarray
    start: tuple
    stairs: tuple
    #: The road from the gate to the chapel in metres, a point about every metre: it has the cart tracks.
    road: np.ndarray
    houses: list
    things: list
    #: x, y, turn on the screen; and how high the mound under it is in metres
    chapel: tuple
    mound: float
    #: x, y in metres of the piece's origin, open or not, kind of stone 0 to 4, which make, turn on the screen
    graves: list
    #: x, y, size, which of the four trees
    trees: list
    #: yards in cells (x0, x1, y0, y1)
    yards: list
    #: the pond: x, y, radius in metres; or None
    pond: tuple | None
    #: a place for every metre: metres to the smoothed edge of the ways, 0 on them. The land's shape follows it.
    far: np.ndarray
    #: 1 or -1: whether across is turned over. With it `in_wood` says where the wood stands.
    mirror: int = 1
    twist: int = 0
    attempt: int = 0

    @property
    def walked(self):
        return self.cells == GROUND

    def enemies(self):
        return int(round(self.walked.sum() * ENEMIES_PER_CELL))


def smooth(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def noise(p, size, seed):
    """Smooth noise between -1 and 1 at places in metres; lumps `size` metres wide."""
    p = np.asarray(p, float) / size
    table = np.random.default_rng(seed).uniform(-1, 1, (64, 64))
    i, j = np.floor(p[..., 0]).astype(int), np.floor(p[..., 1]).astype(int)
    s, t = p[..., 0] - i, p[..., 1] - j
    s, t = s * s * (3 - 2 * s), t * t * (3 - 2 * t)
    at = lambda a, b: table[a % 64, b % 64]  # noqa: E731
    return (at(i, j) * (1 - s) + at(i + 1, j) * s) * (1 - t) + (at(i, j + 1) * (1 - s) + at(i + 1, j + 1) * s) * t


def blurred(a, sigma):
    """A grid smoothed over `sigma` of its steps."""
    reach = int(3 * sigma) + 1
    weights = np.exp(-0.5 * (np.arange(-reach, reach + 1) / sigma) ** 2)
    weights /= weights.sum()
    for axis in (0, 1):
        padded = np.pad(a, [(reach, reach) if k == axis else (0, 0) for k in (0, 1)], mode="edge")
        a = sum(w * np.take(padded, np.arange(k, k + a.shape[axis]), axis) for k, w in enumerate(weights))
    return a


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


def set_down(x, y, turn, own):
    """Places of a piece's own measure (its X, its Y, in metres) on the plan, the piece standing at x, y turned by `turn` on the screen."""
    a, own = np.radians(turn), np.asarray(own, float)
    c, s = np.cos(a), np.sin(a)
    return np.stack((x + s * own[..., 0] + c * own[..., 1], y + c * own[..., 0] - s * own[..., 1]), -1)


def outline(x0, x1, y0, y1, each=1.5):
    """Places round an oblong of a piece's own measure, one about every `each` metres."""
    nx, ny = max(2, int((x1 - x0) / each) + 1), max(2, int((y1 - y0) / each) + 1)
    xs, ys = np.linspace(x0, x1, nx), np.linspace(y0, y1, ny)
    return np.vstack((np.c_[xs, np.full(nx, y0)], np.c_[xs, np.full(nx, y1)], np.c_[np.full(ny, x0), ys], np.c_[np.full(ny, x1), ys]))


def inside_of(x0, x1, y0, y1, each=1.0):
    xs, ys = np.meshgrid(np.arange(x0, x1 + 1e-6, each), np.arange(y0, y1 + 1e-6, each), indexing="ij")
    return np.c_[xs.ravel(), ys.ravel()]


def house_box(house, grown=0.0):
    wide, long = FORMS[house.form][:2]
    return (-long / 2 - grown, long / 2 + grown, -wide / 2 - grown, wide / 2 + grown)


def roof_points(house):
    """Places on a house's eaves and ridge: x, y and height in metres."""
    wide, long, walls, roof = FORMS[house.form]
    own = np.array([(u, v, high) for u in np.linspace(-long / 2 - 0.55, long / 2 + 0.55, 9) for v, high in ((-wide / 2 - 0.48, walls - 0.3), (0.0, walls + roof), (wide / 2 + 0.48, walls - 0.3))])
    return np.c_[set_down(house.x, house.y, house.turn, own[:, :2]), own[:, 2]]


def chapel_points(chapel, mound=0.0):
    """Places on the chapel's eaves, ridge and spire: x, y and height in metres."""
    x0, x1, half = CHAPEL_BOX
    own = [(u, v, CHAPEL_HIGH if v == 0 else CHAPEL_HIGH - 6.4) for u in np.linspace(x0 + SPIRE_LONG, x1, 9) for v in (-half, 0.0, half)]
    own += [(u, v, SPIRE_HIGH) for u in (x0, x0 + SPIRE_LONG) for v in (-half * 0.6, half * 0.6)]
    own = np.array(own)
    return np.c_[set_down(chapel[0], chapel[1], chapel[2], own[:, :2]), own[:, 2] + mound]


def shed_points(thing):
    long, behind, _, high = SHEDS[thing.name]
    round_ = outline(-long / 2, long / 2, -behind, behind)
    return np.c_[set_down(thing.x, thing.y, thing.turn, round_), np.full(len(round_), high)]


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


def in_picture(players, places):
    """Which places lie in the camera's picture of each player's place: (players, places)."""
    before, beyond, near, far = PICTURE
    up = places[None, :, 0] - players[:, None, 0]
    across = np.abs(places[None, :, 1] - players[:, None, 1])
    return (up >= -before) & (up <= beyond) & (across <= near + (up + before) / (before + beyond) * (far - near))


# the village's shape ------------------------------------------------------------------------------------------------------------------


def oblong(x, y, cx, cy, rx, ry, power=3.2):
    """Above 0 inside an oblong with round corners, 1 in its middle."""
    return 1 - (np.abs((x - cx) / rx) ** power + np.abs((y - cy) / ry) ** power) ** (1 / power)


def in_wood(mirror, p):
    """Above 0 where the wood stands that takes a bite out of the village of the outline "wood"."""
    return oblong(p[..., 0] - MIDDLE, (p[..., 1] - MIDDLE) * mirror, 6, -100, 78, 48, 2.0)


def shape(name, mirror, p, seed):
    """Above 0 inside the village: an oblong with round corners, pulled about by noise, with what each outline takes out of it."""
    x, y = p[..., 0] - MIDDLE, (p[..., 1] - MIDDLE) * mirror
    wobble = 0.07 * noise(p, 46, seed + 1) + 0.03 * noise(p, 17, seed + 2)
    if name == "end":
        return oblong(x, y, 0, 0, 110, 80) + wobble
    if name == "mound":
        return oblong(x, y, 0, 0, 96, 96, 2.4) + wobble
    if name == "side":
        return oblong(x, y, 0, 0, 82, 110) + wobble
    if name == "hamlets":
        # A WAIST: the village is two, and between them it is narrow.
        return oblong(x, y, 0, 0, 110, 80 - 20 * np.exp(-((x / 26) ** 2))) + wobble
    return np.minimum(oblong(x, y, 0, 0, 100, 94), -1.6 * in_wood(mirror, p)) + wobble


#: For each outline: where the chapel's block has its middle (up, across from the grid's middle, in metres), where its door looks
#: (up, across), and across from the middle where the gate is looked for. Across is mirrored by chance.
#: A run of fence or wall in its own measure: the places it must have room at
RUN = np.c_[np.linspace(-2.1, 2.1, 7), np.zeros(7)]
CHAPELS = {"end": ((70, 0), (-1, 0), -12), "mound": ((2, 0), (-1, 0), 80), "side": ((6, 68), (0, -1), -58), "hamlets": ((0, 0), (-1, 0), 0), "wood": ((52, -22), (-1, 0), 34)}
#: The chapel's block keeps other blocks' middles this far off, and is this much heavier than they are (square metres on its side of a way)
CHAPEL_ROOM, CHAPEL_WEIGHT = 46.0, 900.0


class Maker:
    def __init__(self, rng, seed, floor, lit, name=None):
        self.rng, self.seed, self.floor, self.lit = rng, seed, floor, lit
        self.name = name or outline_of(seed, floor)
        self.mirror = 1 if rng.random() < 0.5 else -1
        self.twist = int(rng.integers(1 << 30))
        grid = (np.stack(np.meshgrid(np.arange(CELLS), np.arange(CELLS), indexing="ij"), -1) + 0.5) * CELL
        self.pulled = grid + 8.0 * np.stack((noise(grid, 44, self.twist + 3), noise(grid, 44, self.twist + 4)), -1)
        self.within = shape(self.name, self.mirror, self.pulled, self.twist)
        self.places = (np.stack(np.meshgrid(np.arange(CELLS * FINE), np.arange(CELLS * FINE), indexing="ij"), -1) + 0.5) * (CELL / FINE)
        self.things, self.houses, self.graves, self.trees = [], [], [], []
        #: blocks that stay fields: no house stands in them
        self.fields = set()

    def at(self, x, y):
        return np.array((MIDDLE + x, MIDDLE + y * self.mirror))

    # blocks and ways -------------------------------------------------------------------------------------------------------------------

    def seeds(self):
        """The middles of the blocks: the chapel's first, then what the outline asks for, then more, each as far from the others as chance finds."""
        (cx, cy), _, _ = CHAPELS[self.name]
        rng = self.rng
        first = [self.at(cx + rng.uniform(-5, 5), cy + rng.uniform(-8, 8))]
        room, weight = [CHAPEL_ROOM], [CHAPEL_WEIGHT]
        if self.name == "hamlets":
            # FIELDS at the waist, one to each side of the graves: the two hamlets are joined by the ways round them only.
            for side in (-1, 1):
                first.append(self.at(rng.uniform(-6, 6), side * rng.uniform(52, 58)))
                room.append(34.0)
                weight.append(500.0)
                self.fields.add(len(first))
        for _ in range(44):
            tries = np.c_[rng.uniform(0, CELLS * CELL, 30), rng.uniform(0, CELLS * CELL, 30)]
            ok = shape(self.name, self.mirror, tries, self.twist) > 0.10
            for q, r in zip(first[: len(room)], room, strict=True):
                ok &= np.linalg.norm(tries - q, axis=1) > r
            if ok.any():
                tries = tries[ok]
                first.append(tries[np.min(np.linalg.norm(tries[:, None] - np.array(first)[None], axis=2), axis=1).argmax()])
        return np.array(first), np.array(weight + [0.0] * (len(first) - len(weight)))

    def cut(self, seeds, weights):
        """Which block each cell lies in (0: outside), and which cells are ways."""
        apart = ((self.pulled[:, :, None, :] - seeds[None, None]) ** 2).sum(-1) - weights
        block = np.where(self.within > 0, apart.argmin(-1) + 1, 0)
        a = block[:-1, :-1]
        mixed = (a != block[1:, :-1]) | (a != block[:-1, 1:]) | (a != block[1:, 1:])
        walked = np.zeros(block.shape, bool)
        for dx in (0, 1):
            for dy in (0, 1):
                walked[dx : dx + CELLS - 1, dy : dy + CELLS - 1] |= mixed
        # A WAY THAT RUNS AWAY FROM THE CAMERA is three cells wide: where two blocks lie side by side for three cells up the screen.
        left, right = block[1:-1, :-1], block[1:-1, 1:]
        beside = (left != right) & (left > 0) & (right > 0) & (block[:-2, :-1] == left) & (block[2:, :-1] == left) & (block[:-2, 1:] == right) & (block[2:, 1:] == right)
        for x, y in np.argwhere(beside):
            to = y + 2 if (int(left[x, y]) + int(right[x, y])) % 2 else y - 1
            if 0 <= to < CELLS:
                walked[x + 1, to] = True
        return block, walked

    def lay_out(self):
        """Blocks and ways with 850 to 1,050 cells walked: more blocks make more ways."""
        seeds, weights = self.seeds()
        fixed = 1 + len(self.fields)
        many, tried, best = min(len(seeds), 16), set(), None
        while many not in tried and fixed + 3 <= many <= len(seeds):
            tried.add(many)
            keep = np.arange(many)
            for _ in range(4):
                block, walked = self.cut(seeds[keep], weights[keep])
                # A block too small for a house and its garden is given to its neighbours.
                sizes = np.bincount(block[~walked].ravel(), minlength=len(keep) + 1)[1:]
                small = (sizes < 14) & (np.arange(len(keep)) >= fixed)
                if not small.any():
                    break
                keep = keep[~small]
            count = int(walked.sum()) + 52
            if best is None or abs(count - 980) < abs(best[0] - 980):
                best = (count, block, walked, seeds[keep])
            if 930 <= count <= 1030:
                break
            many += 1 if count < 930 else -1
        _, self.block, self.walked, self.seeds_used = best
        self.chapel_block = 1

    def yards(self):
        """Where three ways meet, a yard of 20 or 24 m with a thing in its middle. Two to four of them, far from each other and from the chapel."""
        block, rng = self.block, self.rng
        meet = [(x + 1, y + 1) for x in range(2, CELLS - 4) for y in range(2, CELLS - 4) if len({int(v) for v in block[x : x + 2, y : y + 2].ravel()}) >= 3]
        rng.shuffle(meet)
        self.yard_list, self.thing_cells = [], []
        chapel = self.seeds_used[0] / CELL
        for x, y in meet:
            side = int(rng.integers(5, 7))
            x0, y0 = x - side // 2, y - side // 2
            if np.hypot(x - chapel[0], y - chapel[1]) < 12 or any(np.hypot(x - (a + b) / 2, y - (c + d) / 2) < 12 for a, b, c, d in self.yard_list):
                continue
            if x0 < 2 or y0 < 2 or x0 + side > CELLS - 2 or y0 + side > CELLS - 2 or (self.within[x0 : x0 + side, y0 : y0 + side] < 0.02).any():
                continue
            self.walked[x0 : x0 + side, y0 : y0 + side] = True
            self.thing_cells += [(a, b) for a in range(x0 + 2, x0 + side - 2) for b in range(y0 + 2, y0 + side - 2)]
            self.yard_list.append((x0, x0 + side, y0, y0 + side))
            if len(self.yard_list) == 4:
                break

    def mend(self):
        """No corner pinches a way shut, and no speck of land smaller than a garden is left among the ways."""
        walked, things = self.walked, set(self.thing_cells)
        for _ in range(12):
            a, b, c, d = walked[:-1, :-1], walked[1:, 1:], walked[1:, :-1], walked[:-1, 1:]
            pinch = np.argwhere((a & b & ~c & ~d) | (~a & ~b & c & d))
            if not len(pinch):
                break
            for x, y in pinch:
                walked[x : x + 2, y : y + 2] = True
        for x, y in things:
            walked[x, y] = False
        for _ in range(4):
            thin = narrow(np.where(walked, GROUND, GARDEN))
            walked[thin] = False
        round_ = islands(np.where(walked, GROUND, np.where(self.block == 0, BORDER, GARDEN)))
        for k in range(1, round_.max() + 1):
            piece = round_ == k
            if piece.sum() < 6 and not any((x, y) in things for x, y in np.argwhere(piece)):
                walked[piece] = True

    def thin(self):
        """No walked cell is left whose picture could hold nothing that stands at the way's edge.

        The picture reaches 1.1 m into the cell before the player's, over the cell beyond it, and 7 m to each side. Where all of that is
        walked, the land beside the way is brought one cell nearer; in the middle of a wide crossing a cell is given to a cart.
        """
        walked, rng = self.walked, self.rng
        self.crossings = []

        def fits(x, y):
            # Without this cell every walked cell round it still lies in a square of 2 x 2, no corner pinches, and the way is not cut.
            walked[x, y] = False
            part = np.where(walked[x - 3 : x + 4, y - 3 : y + 4], GROUND, GARDEN)
            ring = [walked[x + dx, y + dy] for dx, dy in ((-1, -1), (-1, 0), (-1, 1), (0, 1), (1, 1), (1, 0), (1, -1), (0, -1))]
            ok = not narrow(part)[1:-1, 1:-1].any() and not pinches(part) and sum(a and not b for a, b in zip(ring, ring[1:] + ring[:1], strict=True)) <= 1
            walked[x, y] = True
            return ok

        hopeless = set()
        for _ in range(600):
            lone = [c for c in map(tuple, np.argwhere(unserved(walked))) if c not in hopeless]
            if not lone:
                break
            x, y = lone[int(rng.integers(len(lone)))]
            tries = [(x + 1, y + dy) for dy in (0, 1, -1, 2, -2)] + [(x - 1, y + dy) for dy in (0, 1, -1)] + [(x, y + 2), (x, y - 2)]
            edge = [c for c in tries if not all(walked[c[0] + dx, c[1] + dy] for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))]
            done = next((c for c in edge if fits(*c)), None)
            if done is not None:
                walked[done] = False
                beside = next(self.block[done[0] + dx, done[1] + dy] for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)) if not walked[done[0] + dx, done[1] + dy])
                self.block[done] = beside
            else:
                # IN THE MIDDLE OF A WIDE CROSSING a cell is given to a cart: all round it stays walked, and nothing is made narrow.
                for a, b in [(x + 1, y), (x, y), (x - 1, y)] + tries:
                    if walked[a - 1 : a + 2, b - 1 : b + 2].all():
                        walked[a, b] = False
                        if not narrow(np.where(walked[a - 3 : a + 4, b - 3 : b + 4], GROUND, GARDEN))[1:-1, 1:-1].any():
                            self.thing_cells.append((int(a), int(b)))
                            self.crossings.append((int(a), int(b)))
                            break
                        walked[a, b] = True
                else:
                    hopeless.add((x, y))

    def measure(self):
        """For every metre: how far the ways' smoothed edge is, and the way to it."""
        fine = np.repeat(np.repeat(self.walked, FINE, 0), FINE, 1)
        self.soft = blurred(fine.astype(float), 2.0)
        self.far = blurred(away_from(self.soft > 0.5, 40), 1.0)
        gx, gy = np.gradient(self.far)
        long = np.maximum(np.hypot(gx, gy), 1e-6)
        #: the way from a place to the nearest way, one long
        self.to_way = np.stack((-gx / long, -gy / long), -1)
        #: metres to the walked cells themselves: what stands at a way stands by this, within what the camera's picture holds
        self.near = away_from(fine, 40)
        self.fine_block = np.repeat(np.repeat(self.block, FINE, 0), FINE, 1)
        self.taken = fine.copy()
        #: where something solid stands, which nothing else may stand in; `taken` also holds the room each thing keeps round it
        self.hard = fine.copy()
        self.cells = np.where(self.walked, GROUND, np.where(self.block == 0, BORDER, GARDEN))
        for x, y in self.thing_cells:
            self.cells[x, y] = THING

    # helpers ---------------------------------------------------------------------------------------------------------------------------

    def fine(self, p):
        return tuple(np.clip((np.asarray(p) / (CELL / FINE)).astype(int), 0, CELLS * FINE - 1).T)

    def cell(self, p):
        return tuple(np.clip((np.asarray(p) // CELL).astype(int), 0, CELLS - 1).T)

    def band(self, block, low, high):
        """The places of a block that lie `low` to `high` metres from the walked cells, in order round the block."""
        p = self.places[(self.fine_block == block) & (self.near >= low) & (self.near < high)]
        if not len(p):
            return p
        middle = p.mean(0) if block else np.full(2, MIDDLE)
        return p[np.argsort(np.arctan2(p[:, 1] - middle[1], p[:, 0] - middle[0]), kind="stable")]

    def spaced(self, places, apart):
        """Those of the places, in their order, that keep `apart` metres from each other."""
        out = []
        for p in places:
            if not out or np.min(np.linalg.norm(np.array(out[-60:]) - p, axis=1)) >= apart:
                out.append(p)
        return out

    def free(self, places, block=None):
        """Whether nothing stands at these places yet, they lie on no way, and (given a block) they are all in it."""
        index = self.fine(places)
        return not self.taken[index].any() and (block is None or (self.fine_block[index] == block).all())

    def clear(self, places):
        """Whether nothing stands at these places and none of them is nearer to the walked cells than 0.3 m."""
        index = self.fine(places)
        return not self.taken[index].any() and self.near[index].min() > 0.3

    def take(self, places, hard=False):
        self.taken[self.fine(places)] = True
        if hard:
            self.hard[self.fine(places)] = True

    def facing(self, p):
        """The turn at which a piece's own -Y looks at the way from here."""
        to = self.to_way[self.fine(p)]
        return float(np.degrees(np.arctan2(to[1], -to[0])))

    def along(self, p, to_city=False):
        """The turn at which a piece's own X runs along the way here; `to_city`: of the two, the one that points down the screen."""
        to = self.to_way[self.fine(p)]
        t = np.array((-to[1], to[0]))
        if to_city and t[0] > 0:
            t = -t
        return float(np.degrees(np.arctan2(t[0], t[1])))

    def put(self, name, p, turn, kind="small", room=0.6):
        self.things.append(Thing(name, float(p[0]), float(p[1]), float(turn), kind))
        self.take(p + inside_of(-room, room, -room, room, 0.5), kind == "large" or name in BONES)
        if name in HEDGES:
            self.take(p + inside_of(-1.2, 1.2, -1.2, 1.2, 0.6), True)

    # the chapel and its graves ---------------------------------------------------------------------------------------------------------

    def set_chapel(self):
        """The chapel in its block, its door 2 to 4.5 m from a way (on a mound: 9 to 13 m, up the slope); graves to both sides of the way to its door."""
        _, door, _ = CHAPELS[self.name]
        door = np.array((door[0], door[1] * self.mirror), float)
        turn = float(np.degrees(np.arctan2(-door[0], -door[1])))
        self.mound = float(self.rng.uniform(1.9, 2.5)) if self.name == "mound" else 0.0
        low, high = (9.0, 13.0) if self.mound else (2.0, 4.5)
        x0, x1, half = CHAPEL_BOX
        best = None
        for p in self.places[(self.fine_block == self.chapel_block) & (self.near > 6)][::3]:
            at_door = set_down(p[0], p[1], turn, np.array((x0, 0.0)))
            gap, straight = float(self.near[self.fine(at_door)]), float(self.to_way[self.fine(at_door)] @ door)
            # The way must lie before the door, and not to its side.
            if not low <= gap <= high or straight < 0.8:
                continue
            body = set_down(p[0], p[1], turn, inside_of(x0 - 1.5, x1 + 1.5, -half - 1.5, half + 1.5, 1.5))
            if not self.free(body, self.chapel_block) or self.near[self.fine(body)].min() < 2.5:
                continue
            if any(self.walked[c] for c in hidden(chapel_points((p[0], p[1], turn), self.mound)) if 0 <= c[0] < CELLS and 0 <= c[1] < CELLS):
                continue
            score = straight - 0.02 * abs(gap - (low + high) / 2) - 0.004 * np.linalg.norm(p - self.seeds_used[0])
            if best is None or score > best[0]:
                best = (score, p, at_door)
        if best is None:
            return False
        _, p, at_door = best
        self.chapel = (float(p[0]), float(p[1]), turn)
        self.take(set_down(p[0], p[1], turn, inside_of(x0 - 2, x1 + 2, -half - 2, half + 2, 0.5)), True)
        self.cells[self.cell(set_down(p[0], p[1], turn, inside_of(x0, x1, -half, half, 1.0)))] = CHAPEL
        # THE STAIRS are the walked cell before the door, and nothing stands between the door and it.
        walked = np.argwhere(self.walked)
        self.stairs = tuple(int(v) for v in walked[np.linalg.norm((walked + 0.5) * CELL - at_door, axis=1).argmin()])
        line = at_door + np.linspace(0, 1, 30)[:, None] * ((np.array(self.stairs) + 0.5) * CELL - at_door)
        self.take((line[:, None] + inside_of(-1.5, 1.5, -1.5, 1.5, 0.75)[None]).reshape(-1, 2), True)
        self.put("bell", set_down(p[0], p[1], turn, np.array((x0 - 1.2, half + 1.6))), turn + 90, room=0.8)
        foot, beside = line[-1] + 2.6 * (at_door - line[-1]) / np.linalg.norm(at_door - line[-1]), np.array((door[1], -door[0]))
        for step in (-6.4, -4.8, -3.2, 3.2, 4.8, 6.4):
            q = foot + step * beside
            if 0.4 < self.near[self.fine(q)] < 2.4 and not self.taken[self.fine(q)]:
                self.grave(q - STONE, False)
        return True

    def graveyard(self, block, share):
        """Graves in ranks in the land of a block: files 2.75 m apart, ranks 4.5 m, each rank pushed aside a little; `share` of them are open."""
        rng = self.rng
        which = np.argwhere(self.block == block)
        (x0, y0), (x1, y1) = which.min(0) * CELL, (which.max(0) + 1) * CELL
        lean = rng.uniform(-0.06, 0.06)
        for rank, x in enumerate(np.arange(x0 + 2.5, x1 - 2.0, 4.5)):
            for y in np.arange(y0 + 1.5 + 0.45 * (rank % 4), y1 - 1.5, 2.75):
                # THE PIECE'S ORIGIN is on a lattice of half a metre: an open grave's strip replaces the land there.
                p = np.round(np.array((x + lean * (y - y0), y + rng.uniform(-0.25, 0.25))) * 2) / 2
                strip = p + inside_of(-STRIP[0] / 2 - 0.25, STRIP[0] / 2 + 0.25, -STRIP[1] / 2 - 0.25, STRIP[1] / 2 + 0.25, 0.5)
                if not self.free(strip, block) or self.near[self.fine(strip)].min() < 1.4 or rng.random() < 0.12:
                    continue
                self.grave(p, bool(noise(p, 14, self.twist + 9) + rng.uniform(-0.5, 0.5) > 1 - 2 * share))

    def grave(self, p, opened):
        """A grave whose bed has its middle at `p`: open, with its own strip of dug ground, or shut, with its stone alone."""
        rng = self.rng
        if opened:
            near = {(g[3], g[4]) for g in self.graves if g[2] and np.hypot(g[0] - p[0], g[1] - p[1]) < 12}
            makes = [(kind, k) for kind in range(3) for k in (1, 2) if (kind, k) not in near] or [(int(rng.integers(3)), int(rng.integers(1, 3)))]
            kind, k = makes[int(rng.integers(len(makes)))]
            self.graves.append((float(p[0]), float(p[1]), True, kind, k, 90.0))
            self.take(p + inside_of(-STRIP[0] / 2, STRIP[0] / 2, -STRIP[1] / 2, STRIP[1] / 2, 0.5), True)
            self.cells[self.cell(p)] = OPEN
        else:
            # A stone stands where an open grave's would: at the far end of its bed, turned a few degrees, each its own.
            q = p + STONE
            self.graves.append((float(q[0]), float(q[1]), False, int(rng.choice(5, p=(0.3, 0.2, 0.2, 0.2, 0.1))), int(rng.integers(1, 3)), 90.0 + CITY_DEGREES + float(rng.normal(0, 4.5))))
            self.take(q)
            if self.cells[self.cell(q)] == GARDEN:
                self.cells[self.cell(q)] = GRAVES

    # houses, sheds, what stands at the ways --------------------------------------------------------------------------------------------

    def set_houses(self):
        """Houses along the near side and the sides of every block, door to the way; never two of a make near each other."""
        rng = self.rng
        sheds = list(SHEDS)
        rng.shuffle(sheds)
        for b in range(2, self.block.max() + 1):
            if b in self.fields or not (self.block == b).any():
                continue
            thick, skip, last = rng.uniform(0.75, 1.0), rng.uniform(0, 6), None
            for p in self.band(b, 1.2, 2.6):
                to = self.to_way[self.fine(p)]
                # NOT at the near side of a way: the roof would stand between the camera and the way.
                if to[0] > 0.25 or (last is not None and np.linalg.norm(p - last) < skip):
                    continue
                if sheds and to[0] < -0.75 and rng.random() < 0.05 and self.shed(sheds[-1], p, b):
                    sheds.pop()
                    last, skip = p, rng.uniform(12, 22)
                elif rng.random() > thick:
                    last, skip = p, rng.uniform(5, 11)
                else:
                    house = self.house(p, b)
                    if house is not None:
                        last, skip = p, FORMS[house.form][1] / 2 + rng.uniform(5, 9) / thick

    def house(self, p, block):
        rng = self.rng
        forms = list(FORMS)
        rng.shuffle(forms)
        turn = self.facing(p) + rng.uniform(-9, 9)
        for form in forms:
            middle = set_down(p[0], p[1], turn, np.array((0.0, FORMS[form][0] / 2)))
            used = {(h.form, h.make) for h in self.houses if np.hypot(h.x - middle[0], h.y - middle[1]) < SAME_HOUSE_APART}
            makes = [k for k in MAKES if (form, k) not in used]
            if not makes:
                continue
            house = House(float(middle[0]), float(middle[1]), turn, form, makes[int(rng.integers(len(makes)))])
            body = set_down(house.x, house.y, turn, inside_of(*house_box(house, 0.6), 0.8))
            if not self.free(body, block) or self.near[self.fine(body)].min() < 0.4:
                continue
            if any(self.walked[c] for c in hidden(roof_points(house)) if 0 <= c[0] < CELLS and 0 <= c[1] < CELLS):
                continue
            self.houses.append(house)
            self.take(set_down(house.x, house.y, turn, inside_of(*house_box(house, 1.0), 0.5)))
            self.take(set_down(house.x, house.y, turn, inside_of(*house_box(house, 0.3), 0.5)), True)
            self.cells[self.cell(set_down(house.x, house.y, turn, inside_of(*house_box(house), 1.0)))] = HOUSE
            return house
        return None

    def shed(self, name, p, block):
        long, behind, before, _ = SHEDS[name]
        turn = self.facing(p) + self.rng.uniform(-6, 6)
        middle = set_down(p[0], p[1], turn, np.array((0.0, before + 0.4)))
        thing = Thing(name, float(middle[0]), float(middle[1]), turn, "large")
        body = set_down(thing.x, thing.y, turn, inside_of(-long / 2 - 0.5, long / 2 + 0.5, -before, behind + 0.5, 1.0))
        if not self.free(body, block) or self.near[self.fine(body)].min() < 0.4 or any(self.walked[c] for c in hidden(shed_points(thing)) if 0 <= c[0] < CELLS and 0 <= c[1] < CELLS):
            return False
        self.things.append(thing)
        self.take(set_down(thing.x, thing.y, turn, inside_of(-long / 2 - 1, long / 2 + 1, -before - 0.5, behind + 1, 0.5)), True)
        self.cells[self.cell(set_down(thing.x, thing.y, turn, inside_of(-long / 2, long / 2, -behind, behind, 1.0)))] = SHED
        return True

    def light_one(self):
        """The one lit window: a house with a chimney whose door looks at the camera, as near to the road as there is one."""
        may = [h for h in self.houses if h.form == "chimney" and abs((h.turn + 180) % 360 - 180) < 30]
        if self.lit and may:
            house = min(may, key=lambda h: float(np.min(np.linalg.norm(self.road - (h.x, h.y), axis=1))))
            house.make, house.lit = LIT_MAKE, True

    def yard_things(self):
        """In the middle of every yard: the well, or a cart beside the coffin makers' trestles; small things round it. At a crossing: a cart."""
        rng = self.rng
        for k, (x0, x1, y0, y1) in enumerate(self.yard_list):
            middle = np.array(((x0 + x1) / 2, (y0 + y1) / 2)) * CELL
            wide = (x1 - x0 - 4) * CELL / 2 - 0.9
            if wide < 2:
                self.put("well", middle, rng.uniform(0, 360), "large", 1.3)
            else:
                # IN A WIDE MIDDLE two things, so that the picture holds one from the way before it and one from the way beyond it:
                # a cart across its near half, the well in its far half, the coffin makers' trestles between.
                self.put(CARTS[k % 2], middle + (-2.3, 0.9), rng.uniform(-8, 8), "large", 1.3)
                self.put("well", middle + (2.5, rng.uniform(-1.6, 1.6)), rng.uniform(0, 360), "large", 1.3)
                self.put("makers", middle + (0.3, -1.8), rng.uniform(60, 120), "small", 1.2)
            for _ in range(7 if wide > 2 else 4):
                p = middle + rng.uniform(-wide, wide, 2)
                if self.free(p + inside_of(-0.7, 0.7, -0.7, 0.7, 0.7)):
                    self.put((COFFINS + ODD)[int(rng.integers(len(COFFINS) + len(ODD)))], p, rng.uniform(0, 360))

        for k, (x, y) in enumerate(self.crossings):
            # A CART LEFT AT A CROSSING, its shafts to the city: they reach a little over the sides of its cell.
            self.put(CARTS[k % 2], (np.array((x, y)) + 0.5) * CELL + (-0.9, 0.0), 90 + rng.uniform(-8, 8), "large", 1.5)

    def edges(self):
        """Along the smoothed edge of every block and of the land outside: fences, dry walls, thorn, rows of graves, carts, and what lies about."""
        rng = self.rng
        for b in range(0, self.block.max() + 1):
            if not (self.block == b).any():
                continue

            def what(p, b=b):
                # WHAT RUNS along the edge changes every 20 to 30 m: 0 to 2 a row of graves, 3 to 5 a fence, 6 and 7 a dry wall, 7 and 8 thorn.
                return int((0.5 + 0.5 * np.clip(1.15 * noise(p, 24, self.twist + 11 + b), -1, 1)) * 9.99)

            last = None
            for p in self.spaced(self.band(b, 0.4, 1.2), 4.4):
                kind = what(p)
                # A RUN of fence or wall stands where the walked cells' edge is straight enough for it; at a step in it, what is short stands.
                turn = next((a for a in (self.along(p) + rng.normal(0, 3), round(self.along(p) / 90) * 90.0) if self.clear(set_down(p[0], p[1], a, RUN))), None)
                if not 3 <= kind <= 7 or turn is None:
                    continue
                name = FENCES[int(rng.integers(3))] if kind <= 5 else WALLS[int(rng.integers(2))]
                if name == last:
                    name = FENCES[(FENCES.index(name) + 1) % 3] if kind <= 5 else WALLS[1 - WALLS.index(name)]
                last = name
                # THE CLOTH hangs over a rail of its own, so nothing stands behind it.
                self.put("fence_cloth" if kind <= 5 and rng.random() < 0.09 else name, p, turn, room=0.3)
                self.take(set_down(p[0], p[1], turn, RUN))
            for p in self.spaced(self.band(b, 0.4, 1.2), 2.5):
                if what(p) <= 2 and self.free(p + inside_of(-0.4, 0.4, -0.4, 0.4, 0.4)):
                    self.grave(p - STONE, False)
            for p in self.spaced(self.band(b, 2.6, 3.4), 6.2):
                if what(p) in (7, 8) and self.free(p + inside_of(-2.2, 2.2, -2.2, 2.2, 0.8)):
                    self.put(HEDGES[int(rng.integers(2))], p, self.along(p), room=2.2)
            # CARTS on the verge, their shafts to the city.
            for p in self.spaced(self.band(b, 1.4, 2.6), 60.0):
                if rng.random() < 0.5:
                    self.cart(p)
            # WHAT LIES ABOUT: coffins, lids, heaps of bones, a spade, a bucket.
            heaps = [np.array((t.x, t.y)) for t in self.things if t.name in BONES]
            for p in self.spaced(self.band(b, 0.4, 4.6), 2.3):
                if rng.random() < 0.2 or not self.free(p + inside_of(-0.6, 0.6, -0.6, 0.6, 0.6)):
                    continue
                roll = rng.random()
                if roll < 0.05 and self.near[self.fine(p)] > 2.2 and (not heaps or np.min(np.linalg.norm(np.array(heaps) - p, axis=1)) > BONES_APART):
                    # NEVER THE SAME HEAP TWICE in a view: no second one within 30 m, and its neighbours are other makes.
                    used = {t.name for t in self.things if t.name in BONES and np.hypot(t.x - p[0], t.y - p[1]) < 3 * BONES_APART}
                    names = [n for n in BONES if n not in used] or list(BONES)
                    self.put(names[int(rng.integers(len(names)))], p, self.facing(p) + rng.uniform(-30, 30), room=1.6)
                    heaps.append(p)
                elif roll < 0.55 and self.near[self.fine(p)] > 1.2:
                    self.put(COFFINS[int(rng.integers(len(COFFINS)))], p, rng.uniform(0, 360), room=1.0)
                elif roll < 0.72:
                    self.put(LIDS[int(rng.integers(len(LIDS)))], p, rng.uniform(0, 360), room=0.9)
                else:
                    self.put(ODD[int(rng.integers(len(ODD)))], p, rng.uniform(0, 360), room=0.5)

    def cart(self, p):
        turn = self.along(p, True) + 180
        body = set_down(p[0], p[1], turn, inside_of(CART_BOX[0] - 0.2, CART_BOX[1] + 0.2, -CART_BOX[2] - 0.2, CART_BOX[2] + 0.2, 0.6))
        if not self.clear(body):
            return False
        self.put(CARTS[sum(t.name in CARTS for t in self.things) % 2], p, turn, "large", 0.3)
        self.take(body, True)
        return True

    def by_the_houses(self):
        """A washing line in a garden, a table and a crate at a door."""
        rng = self.rng
        for house in self.houses:
            wide, long = FORMS[house.form][:2]
            if rng.random() < 0.3:
                p = set_down(house.x, house.y, house.turn, np.array((rng.uniform(-1, 1), wide / 2 + rng.uniform(3.0, 5.0))))
                line = set_down(p[0], p[1], house.turn, inside_of(-4.2, 4.2, -0.6, 0.6, 0.6))
                if self.clear(line):
                    self.put("washing", p, house.turn + rng.uniform(-12, 12), room=0.4)
                    self.take(line)
            for name, chance in (("table", 0.25), ("crate", 0.3), ("bucket", 0.3)):
                p = set_down(house.x, house.y, house.turn, np.array((rng.uniform(-long / 2, long / 2), -wide / 2 - rng.uniform(1.0, 1.8))))
                if rng.random() < chance and self.clear(p + inside_of(-0.9, 0.9, -0.9, 0.9, 0.6)):
                    self.put(name, p, house.turn + rng.uniform(-40, 40), room=0.9)

    # the rule of the picture -----------------------------------------------------------------------------------------------------------

    def seen(self):
        return views(self.cells, self.houses, self.things, self.chapel, self.graves)

    def fill(self):
        """Wherever a walked cell's picture lacks a large thing or six small ones, something more is set down in it."""
        rng = self.rng
        for _ in range(6):
            players, large, _ = self.seen()
            lacking = np.flatnonzero(~large)
            if not len(lacking):
                break
            rng.shuffle(lacking)
            for me in players[lacking]:
                # A ROW OF GRAVES or a cart, at the edge of the way that this picture holds, as near as there is room.
                i, j = (int(v) for v in me)
                window = slice(max(i - 5, 0), i + 8), slice(max(j - 11, 0), j + 12)
                spots = self.places[window][(self.near[window] > 0.4) & (self.near[window] < 1.2) & ~self.hard[window]]
                spots = spots[in_picture(me[None], spots + (0.1, 0))[0] & in_picture(me[None], spots - (0.1, 0))[0] & (np.linalg.norm(spots - me, axis=1) < LARGE_WITHIN - 0.3)]
                stones = np.array([(g[0], g[1]) for g in self.graves if abs(g[0] - me[0]) < 12 and abs(g[1] - me[1]) < 14]).reshape(-1, 2)
                if len(spots) and len(stones):
                    # A stone keeps a metre from the next.
                    spots = spots[np.min(np.linalg.norm(spots[:, None] - stones[None], axis=2), axis=1) >= 1.0]
                if not len(spots):
                    continue
                spots = spots[np.argsort(np.linalg.norm(spots - me, axis=1))]
                to = self.to_way[self.fine(spots[0])]
                if rng.random() < 0.12 and self.cart(spots[0] - 1.2 * to):
                    continue
                # AS MANY STONES as the row still lacks, each where the picture holds it, the nearest place first.
                lacks = STONES_IN_A_ROW - (int((in_picture(me[None], stones)[0] & (np.linalg.norm(stones - me, axis=1) <= LARGE_WITHIN)).sum()) if len(stones) else 0)
                for q in spots:
                    if lacks <= 0:
                        break
                    if not len(stones) or np.min(np.linalg.norm(stones - q, axis=1)) >= 1.0:
                        # WHAT STOOD THERE MAKES ROOM: a run of fence within its own length, anything else within reach of the stone.
                        self.things = [t for t in self.things if t.kind != "small" or np.hypot(t.x - q[0], t.y - q[1]) > (2.3 if t.name in FENCES + WALLS + ("fence_cloth",) else 0.8)]
                        self.grave(q - STONE, False)
                        stones, lacks = np.vstack((stones, q[None])), lacks - 1
        for _ in range(4):
            players, _, small = self.seen()
            lacking = np.flatnonzero(small < LEAST_SMALL)
            if not len(lacking):
                break
            new = np.zeros((0, 2))
            trails = [(t.x, t.y) for t in self.things if t.name in PRINTS]
            cloths = [(t.x, t.y) for t in self.things if t.name.startswith("cloth")]
            lying = {}
            for thing in self.things:
                lying.setdefault(thing.name, []).append((thing.x, thing.y))
            for k in lacking:
                # What was just laid down for its neighbours lies in this cell's picture too.
                for _ in range(int(LEAST_SMALL - small[k] - in_picture(players[k][None], new).sum())):
                    # ON THE WAY ITSELF if need be. Nothing stops at these, and nothing is hidden by them.
                    tries = players[k] + np.c_[rng.uniform(-2.6, 4.6, 10), rng.uniform(-6.5, 6.5, 10)]
                    p = next((q for q in tries if not self.taken[self.fine(q)] or (self.walked[self.cell(q)] and not any(np.hypot(t.x - q[0], t.y - q[1]) < 1.6 for t in self.things[-60:]))), None)
                    if p is None:
                        continue
                    # MOSTLY THE FEET of those who walked out of their graves and down to the city: a trail of them, 4 m long.
                    # and never two trails side by side.
                    trail = rng.random() < 0.5 and not any(np.hypot(q[0] - p[0], q[1] - p[1]) < 7.0 for q in trails)
                    if trail:
                        trails.append(p)
                    if trail:
                        name = PRINTS[int(rng.integers(len(PRINTS)))]
                    else:
                        # NOTHING LIES TWICE IN ONE VIEW: of what may lie here, what has none of its own make within `SAME_APART`
                        # (a cloth, the palest thing on a way: `CLOTHS_APART` from any cloth); if all have, the one whose like is farthest.
                        apart = {n: min((np.hypot(q[0] - p[0], q[1] - p[1]) for q in (cloths if n.startswith("cloth") else lying.get(n, ()))), default=1e9) for n in set(LIE)}
                        may = [n for n in LIE if apart[n] >= (CLOTHS_APART if n.startswith("cloth") else SAME_APART)]
                        name = may[int(rng.integers(len(may)))] if may else max((n for n in apart if not n.startswith("cloth")), key=apart.get)
                        lying.setdefault(name, []).append(p)
                        if name.startswith("cloth"):
                            cloths.append(p)
                    self.things.append(Thing(name, float(p[0]), float(p[1]), float(-90 + rng.normal(0, 35) if trail else rng.uniform(0, 360)), "flat"))
                    new = np.vstack((new, p[None]))

    # trees, the pond, the road ---------------------------------------------------------------------------------------------------------

    def set_trees(self):
        """Bare trees in the land outside and in the widest gardens, thick in the wood; none where it would stand before walked ground."""
        rng = self.rng
        for x in np.arange(6.0, CELLS * CELL - 6, 7.0):
            for y in np.arange(6.0, CELLS * CELL - 6, 7.0):
                p = np.array((x, y)) + rng.uniform(-3.2, 3.2, 2)
                far, outside = self.near[self.fine(p)], self.fine_block[self.fine(p)] == 0
                wood = self.name == "wood" and outside and in_wood(self.mirror, p) > -0.35
                if far < 6 or far > (70 if wood else 26) or rng.random() > (0.9 if wood else 0.42 if outside else 0.16) or not self.free(p + inside_of(-1.5, 1.5, -1.5, 1.5, 0.75)):
                    continue
                size = float(rng.uniform(0.5, 1.15))
                if not stands_before_walked(self.cells, p[0], p[1], size):
                    self.trees.append((float(p[0]), float(p[1]), size, int(rng.integers(TREES))))
                    self.take(p + inside_of(-1.0, 1.0, -1.0, 1.0, 0.5), True)

    def set_pond(self):
        """A pond with ice in the widest garden that has room for it."""
        self.pond = None
        room = np.where(self.fine_block > 1, away_from(self.taken, 14), 0)
        if room.max() > 7.0:
            # It keeps 2.5 m from the ways and from everything that stands.
            p, radius = self.places[np.unravel_index(room.argmax(), room.shape)], float(min(room.max() - 2.5, 9.0))
            self.pond = (float(p[0]), float(p[1]), radius)
            apart = np.linalg.norm(self.places - p, axis=-1)
            self.take(self.places[apart < radius + 1.5], True)
            self.cells[self.cell(self.places[apart < radius - 1.0])] = HOLLOW

    def set_road(self):
        """The gate is the walked cell nearest the city, on the side the outline names; the road is the shortest walk from it to the stairs, smoothed."""
        _, _, across = CHAPELS[self.name]
        walked = np.argwhere(self.walked)
        self.start = tuple(int(v) for v in walked[((walked[:, 0] + 0.5) * CELL + 0.8 * np.abs((walked[:, 1] + 0.5) * CELL - (MIDDLE + across * self.mirror))).argmin()])
        steps = reached(self.cells, self.start)
        if steps[self.stairs] is np.ma.masked:
            return False
        at, path = self.stairs, [self.stairs]
        while at != self.start:
            x, y = at
            around = [c for c in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)) if 0 <= c[0] < CELLS and 0 <= c[1] < CELLS and steps[c] is not np.ma.masked]
            # Of the cells one step nearer the gate, the one deepest in the way: the road runs in its middle.
            at = min(around, key=lambda c: (steps[c], -self.soft[self.fine((np.array(c) + 0.5) * CELL)]))
            path.append(at)
        line = (np.array(path[::-1]) + 0.5) * CELL
        for _ in range(6):
            line[1:-1] = 0.25 * line[:-2] + 0.5 * line[1:-1] + 0.25 * line[2:]
        long = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
        each = np.arange(0, long[-1], 1.0)
        self.road = np.c_[np.interp(each, long, line[:, 0]), np.interp(each, long, line[:, 1])]
        return True

    def plan(self):
        self.lay_out()
        self.yards()
        self.mend()
        self.thin()
        self.measure()
        if not self.set_chapel() or not self.set_road():
            return None
        self.yard_things()
        self.graveyard(self.chapel_block, 0.4)
        self.set_houses()
        self.light_one()
        self.by_the_houses()
        self.set_pond()
        self.edges()
        self.fill()
        self.set_trees()
        return Plan(self.seed, self.floor, self.name, self.cells, self.block, self.start, self.stairs, self.road, self.houses, self.things, self.chapel, self.mound,
                    self.graves, self.trees, self.yard_list, self.pond, self.far, self.mirror, self.twist)


# the rules ----------------------------------------------------------------------------------------------------------------------------


def unserved(walked):
    """Walked cells from which the camera's picture reaches nothing but walked ground: the cell before, the three round it and
    the row beyond are walked, two cells to each side."""
    padded = np.pad(walked, 2, constant_values=False)
    out = np.ones_like(walked)
    for dx, sides in ((-1, (-1, 0, 1)), (0, (-2, -1, 0, 1, 2)), (1, (-2, -1, 0, 1, 2))):
        for dy in sides:
            out &= padded[2 + dx : 2 + dx + walked.shape[0], 2 + dy : 2 + dy + walked.shape[1]]
    return out


def stands_before_walked(cells, x, y, size):
    before, behind, aside = TREE_ROOM if size >= GROWN else SAPLING_ROOM
    i, j = int(x // CELL), int(y // CELL)
    return bool((cells[max(i - before, 0) : max(i + behind + 1, 0), max(j - aside, 0) : max(j + aside + 1, 0)] == GROUND).any())


def views(cells, houses, things, chapel, graves):
    """For every walked cell, what the camera's picture holds with the player in its middle.

    Returns the players' places, whether a large thing lies in the picture within 9 m (a house front, a shed, a cart, a well, the chapel, or
    three gravestones as a row), and how many small things do. Stones that made the row are not counted again as small ones.
    """
    players = (np.argwhere(cells == GROUND) + 0.5) * CELL
    large = [set_down(h.x, h.y, h.turn, outline(*house_box(h))) for h in houses]
    large += [set_down(t.x, t.y, t.turn, outline(-SHEDS[t.name][0] / 2, SHEDS[t.name][0] / 2, -SHEDS[t.name][2], SHEDS[t.name][1])) for t in things if t.name in SHEDS]
    large += [set_down(t.x, t.y, t.turn, outline(CART_BOX[0], CART_BOX[1], -CART_BOX[2], CART_BOX[2])) for t in things if t.name in CARTS]
    large += [set_down(t.x, t.y, t.turn, outline(-1.3, 1.3, -1.1, 1.1, 0.6)) for t in things if t.name == "well"]
    large.append(set_down(chapel[0], chapel[1], chapel[2], outline(CHAPEL_BOX[0], CHAPEL_BOX[1], -CHAPEL_BOX[2], CHAPEL_BOX[2])))
    large = np.vstack(large)
    small = np.array([(t.x, t.y) for t in things if t.kind != "large"]).reshape(-1, 2)
    stones = np.array([(g[0], g[1]) for g in graves]).reshape(-1, 2)
    has, count, rows = np.zeros(len(players), bool), np.zeros(len(players), int), np.zeros(len(players), int)
    for a in range(0, len(players), 256):
        me = players[a : a + 256]
        has[a : a + 256] = (in_picture(me, large) & (np.linalg.norm(me[:, None] - large[None], axis=2) <= LARGE_WITHIN)).any(1)
        seen = in_picture(me, stones)
        count[a : a + 256] = in_picture(me, small).sum(1) + seen.sum(1)
        rows[a : a + 256] = (seen & (np.linalg.norm(me[:, None] - stones[None], axis=2) <= LARGE_WITHIN)).sum(1)
    by_row = ~has & (rows >= STONES_IN_A_ROW)
    count[by_row] -= STONES_IN_A_ROW
    return players, has | by_row, count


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


def empty_views(plan):
    """The walked cells whose picture lacks a large thing within 9 m, and those that lack six small ones: two lists of cells."""
    players, large, small = views(plan.cells, plan.houses, plan.things, plan.chapel, plan.graves)
    cells = (players // CELL).astype(int)
    return [tuple(int(v) for v in c) for c in cells[~large]], [tuple(int(v) for v in c) for c in cells[small < LEAST_SMALL]]


def faults(plan):
    """Every rule of `docs/Death_Village_Plan.md` this floor breaks, in words. Empty when it keeps them all."""
    out, cells = [], plan.cells
    many = cells.shape[0]
    inside = lambda c: 0 <= c[0] < many and 0 <= c[1] < many  # noqa: E731
    ground = int(plan.walked.sum())
    if not LEAST_GROUND <= ground <= MOST_GROUND:
        out.append(f"{ground} cells are walked on, not {LEAST_GROUND} to {MOST_GROUND}")
    walked = np.argwhere(plan.walked)
    wide, high = walked.max(0) - walked.min(0) + 1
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
    if len(plan.houses) < LEAST_HOUSES:
        out.append(f"only {len(plan.houses)} houses")
    for house in plan.houses:
        if not round_[int(house.x // CELL), int(house.y // CELL)]:
            out.append(f"the house at {house.x:.0f}, {house.y:.0f} cannot be walked round")
        behind = [c for c in hidden(roof_points(house)) if inside(c) and cells[c] == GROUND]
        if behind:
            out.append(f"the roof of the house at {house.x:.0f}, {house.y:.0f} hides walked ground at {behind[0]}")
        same = [h for h in plan.houses if h is not house and (h.form, h.make) == (house.form, house.make) and np.hypot(h.x - house.x, h.y - house.y) < SAME_HOUSE_APART]
        if same:
            out.append(f"two houses of the make {house.name} stand {np.hypot(same[0].x - house.x, same[0].y - house.y):.0f} m apart")
    if any(cells[c] == GROUND for c in hidden(chapel_points(plan.chapel, plan.mound)) if inside(c)):
        out.append("the chapel hides walked ground")
    for thing in plan.things:
        if thing.name in SHEDS and any(cells[c] == GROUND for c in hidden(shed_points(thing)) if inside(c)):
            out.append(f"the shed at {thing.x:.0f}, {thing.y:.0f} hides walked ground")
        if thing.kind != "flat" and cells[int(thing.x // CELL), int(thing.y // CELL)] == GROUND:
            out.append(f"{thing.name} stands on walked ground at {thing.x:.0f}, {thing.y:.0f}")
    heaps = [t for t in plan.things if t.name in BONES]
    for k, a in enumerate(heaps):
        if any(np.hypot(a.x - b.x, a.y - b.y) < BONES_APART for b in heaps[k + 1 :]):
            out.append(f"two heaps of bones within {BONES_APART:.0f} m at {a.x:.0f}, {a.y:.0f}")
    for x, y, size, _ in plan.trees:
        if stands_before_walked(cells, x, y, size):
            out.append(f"the tree at {x:.0f}, {y:.0f} stands before walked ground")
    no_large, few_small = empty_views(plan)
    if no_large:
        out.append(f"{len(no_large)} walked cells have no large thing in their picture within {LARGE_WITHIN:.0f} m: {no_large[:8]}")
    if few_small:
        out.append(f"{len(few_small)} walked cells have fewer than {LEAST_SMALL} small things in their picture: {few_small[:8]}")
    yards = [y for y in plan.yards if YARD_SIDES[0] <= y[1] - y[0] <= YARD_SIDES[1] and YARD_SIDES[0] <= y[3] - y[2] <= YARD_SIDES[1]]
    if len(yards) < LEAST_YARDS:
        out.append(f"only {len(yards)} yards of 20 to 28 m")
    if sum(h.lit for h in plan.houses) > 1:
        out.append("more than one lit window")
    return out


def make(seed, floor=1, lit=False, outline=None, tell=None):
    """A floor that keeps every rule, or an error after `MOST_ATTEMPTS`. `outline` asks for one of the five; else the dungeon's own.

    `tell`, a list, is given what each attempt that was thrown away broke.
    """
    for attempt in range(MOST_ATTEMPTS):
        plan = Maker(np.random.default_rng([seed, floor, attempt]), seed, floor, lit, outline).plan()
        broken = ["no place for the chapel, or no way to it"] if plan is None else faults(plan)
        if not broken:
            plan.attempt = attempt
            return plan
        if tell is not None:
            tell.append(broken)
    raise RuntimeError(f"no village for seed {seed}, floor {floor}")


# a drawing ----------------------------------------------------------------------------------------------------------------------------

COLOURS = {BORDER: (38, 44, 52), GROUND: (150, 146, 138), HOUSE: (96, 100, 88), GARDEN: (96, 100, 88), GRAVES: (104, 104, 110), OPEN: (84, 80, 100), HOLLOW: (60, 90, 120), SHED: (96, 100, 88), THING: (120, 116, 108), CHAPEL: (96, 100, 88)}


def drawing(plan, path, dot=12):
    """The plan from above, the far side at the top as on the screen."""
    from PIL import Image, ImageDraw

    many = plan.cells.shape[0]
    image = Image.new("RGB", (many * dot, many * dot))
    draw = ImageDraw.Draw(image)

    def at(p):
        return (p[1] / CELL * dot, (many - p[0] / CELL) * dot)

    def box(x, y, turn, x0, x1, y0, y1):
        return [at(p) for p in set_down(x, y, turn, np.array(((x0, y0), (x1, y0), (x1, y1), (x0, y1))))]

    for x in range(many):
        for y in range(many):
            draw.rectangle((*at(((x + 1) * CELL, y * CELL)), *at((x * CELL, (y + 1) * CELL))), COLOURS[int(plan.cells[x, y])])
    draw.line([at(p) for p in plan.road], (98, 84, 66), 3)
    for house in plan.houses:
        draw.polygon(box(house.x, house.y, house.turn, *house_box(house)), (250, 220, 120) if house.lit else (30, 26, 24), (0, 0, 0))
        half = FORMS[house.form][0] / 2
        draw.line([at(p) for p in set_down(house.x, house.y, house.turn, np.array(((-1.0, -half), (1.0, -half))))], (255, 120, 60), 3)
    x0, x1, half = CHAPEL_BOX
    draw.polygon(box(*plan.chapel, x0, x1, -half, half), (200, 200, 210), (0, 0, 0))
    for thing in plan.things:
        if thing.name in SHEDS:
            long, behind, _, _ = SHEDS[thing.name]
            draw.polygon(box(thing.x, thing.y, thing.turn, -long / 2, long / 2, -behind, behind), (120, 90, 50), (0, 0, 0))
        elif thing.name in FENCES + WALLS + HEDGES + ("fence_cloth", "washing"):
            colour = (200, 200, 190) if thing.name in WALLS else (40, 60, 30) if thing.name in HEDGES else (150, 110, 70)
            draw.line([at(p) for p in set_down(thing.x, thing.y, thing.turn, np.array(((-2.1, 0.0), (2.1, 0.0))))], colour, 1)
        else:
            x, y = at((thing.x, thing.y))
            r = 4 if thing.kind == "large" else 1
            draw.rectangle((x - r, y - r, x + r, y + r), {"large": (230, 170, 80), "flat": (190, 150, 110)}.get(thing.kind, (120, 70, 40)))
    for x, y, opened, *_ in plan.graves:
        draw.point(at((x, y)), (255, 80, 80) if opened else (255, 255, 255))
    for x, y, size, _ in plan.trees:
        px, py = at((x, y))
        draw.ellipse((px - 3 * size, py - 3 * size, px + 3 * size, py + 3 * size), None, (20, 20, 20))
    if plan.pond:
        (px, py), r = at(plan.pond[:2]), plan.pond[2] / CELL * dot
        draw.ellipse((px - r, py - r, px + r, py + r), (150, 180, 200))
    for cell, colour in ((plan.start, (80, 255, 80)), (plan.stairs, (255, 60, 60))):
        draw.rectangle((*at(((cell[0] + 1) * CELL, cell[1] * CELL)), *at((cell[0] * CELL, (cell[1] + 1) * CELL))), None, colour, 2)
    image.save(path)


def told(plan):
    steps = reached(plan.cells, plan.start)
    walked = np.argwhere(plan.walked)
    wide, high = walked.max(0) - walked.min(0) + 1
    return (f"seed {plan.seed} floor {plan.floor}: {plan.outline}, {wide} by {high} cells, attempt {plan.attempt}; {int(plan.walked.sum())} walked, {plan.enemies()} enemies; "
            f"{steps[plan.stairs]} steps to the stairs, the longest walk {steps.max()}; {islands(plan.cells).max()} pieces to walk round; {len(plan.houses)} houses, "
            f"{len(plan.yards)} yards, {len(plan.graves)} graves ({sum(g[2] for g in plan.graves)} open), {len(plan.trees)} trees, {len(plan.things)} things "
            f"({sum(t.kind == 'large' for t in plan.things)} large, {sum(t.kind == 'flat' for t in plan.things)} on the ways)")


def main():
    if sys.argv[1] == "many":
        import collections
        import time

        attempts, kinds, walked, why, began = [], collections.Counter(), [], collections.Counter(), time.time()
        for seed in range(1, int(sys.argv[2]) + 1):
            tell = []
            plan = make(seed, 1 + seed % 5, tell=tell)
            attempts.append(plan.attempt)
            kinds[plan.outline] += 1
            walked.append(int(plan.walked.sum()))
            for broken in tell:
                why[" ".join(w for w in broken[0].split() if not any(c.isdigit() for c in w))[:70]] += 1
        print(f"{len(attempts)} floors, every rule kept by each; attempts thrown away: most {max(attempts)}, on average {np.mean(attempts):.2f}; outlines {dict(kinds)}; "
              f"walked cells {min(walked)} to {max(walked)}; {time.time() - began:.0f} s")
        for words, count in why.most_common():
            print(f"  thrown away {count} times, first for: {words}")
        return
    seed, floor = int(sys.argv[1]), int(sys.argv[2]) if len(sys.argv) > 2 else 1
    tell = []
    plan = make(seed, floor, lit=True, outline=sys.argv[4] if len(sys.argv) > 4 else None, tell=tell)
    for broken in tell:
        print("  thrown away:", "; ".join(broken)[:300])
    print(told(plan))
    if len(sys.argv) > 3:
        drawing(plan, sys.argv[3])


if __name__ == "__main__":
    main()
