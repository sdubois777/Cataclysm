"""Death's silent village as a dungeon floor made by chance: what each cell is and where every piece stands. Numbers only, no Blender.

    python tools/models/village_plan.py <seed> [floor] [picture.png] [outline]     one floor: the rules it keeps, and a drawing from above
    python tools/models/village_plan.py many <how many seeds>                      the rules' result over so many seeds

THE MODEL OF WHAT THE GAME WILL DO (`FCataclysmVillagePlan`, stage 2 of `docs/Death_Village_Plan.md`): `village_draw.py` draws its floors, and
the tests hold it to the rules. A cell is 4 x 4 m, as on every floor. X IS UP THE SCREEN; the camera looks along +X, 60 degrees down, and never
turns; the city the player comes from lies at -X. Y is across, to the right. Cells are `cells[x, y]`; places are metres from the grid's corner.
A piece's `turn` is in degrees ON THE SCREEN, against the clock: at 0 a house's long side lies across the screen and its door looks at the camera.

A VILLAGE, not things strewn over a field (step B7). ONE CHURCHYARD: the chapel stands in it, a low stone wall runs round it,
broken in places, with a gate where the road meets it; its graves lie in four or five fields in rows, most of them dug up, and old
stones and hedge fill the rest: only the court before the chapel's door is walked. One field of FRESH GRAVES lies outside the wall,
right beside it. HOUSES STAND IN GROUPS of three to six, round a court or along a lane, gables or long sides to the way; two at
the most stand alone. Between the groups two to four PLACES OF 20 TO 28 M are kept open for a fight. The houses of the rim stand in
rows of two to five with trees, wall and hedge between the rows. GROWN DEAD TREES stand in a loose ring behind the rim, in the
churchyard, in a group's yard and along the road. Five OUTLINES differ in the village's shape and in where the churchyard lies: at
the far end, on a mound, at one side, between two hamlets, at a wood.

Everything inside the village's outline is walked on, without an edge; what is not walked on are ISLANDS, 8 m from each other or 4 m
across a lane that is never the only way: a house on the near side of its island, door and window toward the camera or its gable to
the way, and behind it at least 4 m of low things that its roof may hide; the coffin makers' yard; a pond.

A FLOOR IS BUILT OF SCENES (`village_scenes.py`): small places that people arranged, each composed once by hand and set down WHOLE,
turned and mirrored, WHERE PEOPLE WOULD HAVE DONE THAT: at a house, in a yard, at the churchyard, at the makers' yard, along the
road; 55 to 75 a floor. ON THE WALKED GROUND a scene is one thing to go round, 8 m from the next, with a simple box (`Obstacle`) and
2.5 m free along one side at least. Nothing that people left lies outside a scene; a dead tree stands alone, a few. THE ROAD runs
through the whole floor, from the village's gate through the churchyard's to the chapel's door, and sends a side track to every
group; from a place of work a foot path leads to it.

THE RULE OF THE PICTURE: for every walked cell, whether the camera's picture holds SOMETHING BUILT OR GROWN: a house, a wall, a
fence, a hedge, a grown tree, the churchyard, the road, or a good part of a scene (`built_views`); three of four do. It is told for a
floor and its cells are named; no floor is thrown away for it.

ONLY `GROUND` IS WALKED ON. An island stops bodies at the sides of its cells and lets shots pass; open graves and the pond are drops that
leaps go over as well.
"""

from __future__ import annotations

import collections
import dataclasses
import sys

import numpy as np
import village_scenes as vs

CELL = 4.0
BORDER, GROUND, HOUSE, GARDEN, GRAVES, OPEN, HOLLOW, SHED, THING, CHAPEL = range(10)
NAMES = ("border", "ground", "house", "garden", "graves", "open graves", "hollow", "shed", "thing", "chapel")
OUTLINES = ("end", "mound", "side", "hamlets", "wood")
#: The grid: 68 x 68 cells, the village in its middle. A place for every metre in it holds how far the ways are (`Plan.far`).
CELLS, FINE = 68, 4
MIDDLE = CELLS * CELL / 2

#: As the lava islands: a carved floor has 969 cells to walk on, and a creature must be able to see across a floor (300 m).
LEAST_GROUND, MOST_GROUND, MOST_DIAGONAL = 620, 820, 75
#: `FCataclysmFloorPopulation::EnemiesPerWalkableCell`: the same in every tier, so a village holds what a hall of its size holds.
ENEMIES_PER_CELL = 0.24
#: The walk from the gate to the stairs in cells, and its least share of the longest walk on the floor, in tenths: the chapel is not
#: always at the far end (on its mound in the middle it is as near to the gate as to anything), so 100 m and three tenths are asked.
LEAST_STEPS, LEAST_TENTHS_OF_LONGEST = 16, 3
#: THE VILLAGE inside its outline holds about so many cells to begin with; islands are thrown in until so many are left to walk on
AREA, AIM = 1200, (730, 800)
#: Between two islands, and between an island and the edge: so many walked cells at least (8 m). No walked cell lies outside a square of
#: 2 x 2 walked cells.
GAP = 2
#: Places kept open for a fight between the groups of houses: 20 to 28 m across, two to four of them, so far apart middle to middle
YARDS_APART = 9
LEAST_YARDS, MOST_YARDS, LEAST_HOUSES, MOST_HOUSES, LEAST_ISLAND_HOUSES = 2, 4, 18, 42, 7
#: ONE CHURCHYARD (step B7): so many fields of graves lie round the chapel inside its wall, each of so many graves, 45 to 70 together;
#: the wall has so many gaps beside its gate; one field of fresh graves lies outside it. No other fields of graves. THE REST OF THE
#: YARD IS ITS OLD ROWS, graves nobody dug up, each a stone or a cross with its sunken bed before it: two in a cell of its
#: ground, 2 m apart across the screen, row behind row every 4 m; so many of a hundred places are left out, and a yard holds so many.
FIELDS, GROUP, CHURCH_GRAVES, OLD_LEFT_OUT, OLD_GRAVES = (4, 5), (8, 16), (45, 70), 0.15, (60, 300)
#: The fields lie to both sides of the chapel, in strips so many cells wide between the chapel's own ground and the side wall
#: (where the chapel's door looks at the camera, and where it looks across the screen: a field is 17 to 21 m across the screen and
#: 10 to 15 m up it); before the chapel's own ground lies a court so many cells deep, then the wall with the gate.
FIELD_WIDE, COURT_BEFORE = (6, 5), 5
#: HOUSES STAND IN GROUPS: so many groups of so many houses, round a yard of their own or along a lane, their middles so many cells
#: apart; so often a house stands with its gable to the camera, turned so many degrees from it at the most. So often a group has a
#: yard of its own, of 8 by 12 m; no house of a group stands farther than so many metres from the group's middle; a group's middle
#: lies where so many of the 81 cells round it are free.
GROUPS_OF_HOUSES, GROUP_HOUSES, GROUPS_APART, GABLE, GABLE_TURNED, COURT, GROUP_REACH, GROUP_ROOM = (2, 4), (3, 6), 12, 0.35, 18.0, 0.6, 26.0, 58
#: ... and so often a house of a group stands side by side with another of it, their islands against each other: a row along the way
BESIDE = 0.7
#: A side track to a house's door is so many cells long at the most, one into a group of houses or to the makers' yard so many
TRACK_CELLS = (14, 26)
#: A FLOOR HAS so many scenes, not 120: where people would have done that
SCENES_A_FLOOR, MOST_ROPES = (55, 75), 4
#: A LANE: so often an island is set down only one cell (4 m) from another. A lane is never the only way: the ground without the lanes
#: is still one piece. At most this share of the walked cells lies in lanes.
LANES, MOST_IN_LANES = 0.50, 0.25
#: A house is turned so many degrees from facing the camera, to either side; behind it so many metres belong to its island
TURNED, BACK = (4.0, 28.0), 4.0
#: Round the chapel on its mound, so many metres of slope
SLOPE = 4.0
#: SCENES (`village_scenes.py`) are set down whole. Before a house's door wall so many metres belong to its island, for the scene there;
#: before the chapel's door a place so wide and so deep. One coffin maker's yard a floor; on the walked ground so many wells, so
#: many carts at the road and its tracks, and one gallows.
FRONT, FORECOURT, WELLS_MADE, CARTS_MADE = 3.6, (4.2, 7.8), 2, 5
#: BEFORE A HOUSE one of these kinds, each tried first so often of a hundred times: the table, the coffins carried out, the bones
FRONTS, FRONT_FIRST = ("table", "cart", "bones"), (0.45, 0.35, 0.20)
#: SCENES ON THE WALKED GROUND, each one thing to go round: no two nearer than this, middle to middle; no two of one kind nearer than
#: that. NOTHING COMES BACK IN ONE WALK: the same variant stands three times on a floor at the most and never twice within 45 m,
#: wherever it stands, on an island, at a house or in the open. These kinds stand anywhere in the open, as often as their variants
#: allow, and each is tried first so often of a hundred times. A village has two wells and one gallows; of a long table in the open
#: a floor has two at the most (`Scene.most`).
SAME_VARIANT_APART, MOST_SAME = 45.0, 3
#: No bones (5,300 to 17,500 triangles) within so many metres of the chapel (86,732): a view may have 120,000
BONES_OFF_CHAPEL = 26.0
SCENES_APART, SAME_SCENE_APART, IN_THE_OPEN, OPEN_FIRST = 8.0, 16.0, ("graves", "bones", "yard", "cart", "table"), (0.25, 0.12, 0.25, 0.22, 0.16)
#: A SMALL SCENE, its box so long and half so wide at the most, may stand at the rim of a place kept for a fight: wholly in the place's
#: outer `RIM` metres, and so many at one place at the most. The place's inner part stays bare.
SMALL_SCENE, RIM, RIM_SCENES = (5.4, 1.9), 4.0, 2
#: A VIEW HOLDS A GOOD PART OF A SCENE when so much of what the scene is made of lies in the camera's picture, or so many of its things;
#: so many of the walked cells' views do
GOOD_PART, GOOD_THINGS, VIEWS_BUILT = 0.5, 6, 3 / 4
#: A scene's small things are set down by hand: so far off their place (m) and so far off their turn (degrees), twice that at the most
HAND = (0.05, 2.5)
#: WHAT BELONGS TO NO SCENE, and may: lines of fence, wall and thorn, the bell, the two candles, and on the ways the feet of the
#: dead. LONE TREES on the walked ground are few: so many a floor at most. GRAVES LIE IN THE CHURCHYARD and in the
#: fresh field at its wall; so many scenes of one to three single graves a floor may stand at a house or by the road besides.
LONE, MOST_LONE, MOST_SINGLE, SINGLE = ("fence", "wall", "hedge", "bell", "candles", "prints"), 8, 3, 3
#: ... of them so many at the road and in the groups' yards, and so many on the green, where a view would hold nothing else
ROAD_TREES, GREEN_TREES = 4, 4
#: An island stands as near to the village's heart as it can and as close to the others as it can: a cell that lies 12 m from it and is
#: another island or the edge counts as `CLOSE` cells nearer to the heart; chance moves it by up to `LOOSE_BY` cells. Without chance, rows.
CLOSE, LOOSE_BY = 2.0, 2.0
#: A house of so many metres' length at most is taken, by chance: the long ones are the fewest
LONG = (8.0, 10.0, 10.0, 11.0, 12.0, 12.0, 16.0)
#: What the camera hides behind a point that stands so high: its height times this (the tangent of 30 degrees).
BEHIND = 0.5774
#: Every gravestone looks at the city: toward -X, turned by this many degrees. One number for a whole dungeon.
CITY_DEGREES = 8.0
MOST_ATTEMPTS = 60

#: THE CAMERA'S PICTURE on level ground with its arm at 8 m, 2560 x 1080: from 3.1 m before the player to 5.1 m beyond, 7.0 m to each side at
#: its near edge and 11.5 m at its far one.
PICTURE = (3.1, 5.1, 7.0, 11.5)
#: Where a shadow falls for every metre of height, up the screen and across: the moon of this world stands 38 degrees high
SHADOW = np.array((-1.137, 0.589))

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
#: What the churchyard is made of: these islands lie behind its wall at the village's edge and are not walked round
CHURCHYARD = ("chapel", "graves", "old", "wall")
#: The churchyard's wall, 0.95 to 1.1 m high: two makes that stand and one that has fallen in
CHURCH_WALLS = ("wall_3", "wall_4", "wall_5")
#: THE BORDERS OF ITS OLD PLOTS, where no grave is left to see: hedge twice as often as a low wall or a fence
COFFINS = tuple(f"coffin_{kind}_{k}" for kind in ("shut", "ajar", "open", "bones") for k in (1, 2))
BONES = tuple(f"bones_{k}" for k in range(1, 5))
#: What lies on the ways: the feet of the dead. The makes of loose bones a scene chooses from.
PRINTS = ("prints_1", "prints_2", "prints_3")
LOOSE = tuple(f"loose_bones_{k}" for k in range(1, 10))
#: The feet of the dead lie on a way about every so many metres
PRINTS_EVERY = 5.0
#: THINGS ONE GOES ROUND on the walked ground, each with its box in its own measure: from, to along it, and half its width
#: A scene on the walked ground (a cart, a well, the gallows) has the box its variant names; a lone tree has this.
ROUND = (-0.5, 0.5, 0.5)
#: No two of them nearer than this, middle to middle; each keeps so many metres free on every side
ROUND_APART, FREE_BESIDE, OFF_ISLAND = 8.0, 2.5, 0.75
#: ... but a trunk, which is a metre wide, may stand so near to the next thing
THIN_APART, THIN = 6.0, ("tree",)
#: A TREE IN THE VILLAGE is grown, of these sizes, and stands where the net of its shadow falls on walked ground. THE GAME MUST NOT DRAW
#: what of a tree is nearer to its camera than `village_measure.NOT_DRAWN`: the camera hangs 7.8 m high, in the crown of every grown tree
#: the player walks past. The shadow stays.
#: GROWN DEAD TREES, December's (step B7): the makes 5 to 8, trunks of 70 to 77 cm that fork low, 8.4 to 11.8 m high at these sizes; a
#: floor has so many: A BELT of them two to three deep behind the rim, `BELT_APART` from one another, so that the floor's edge is
#: never seen as a line; one or two in the churchyard, one behind a house in five, a few on the green. THE THIN
#: ONES, makes 1 to 4, stand only in the wood and as undergrowth beside a grown one, no larger than `UNDERGROWTH`. No view from an
#: open place holds more than `MOST_IN_VIEW` grown trees: their trunks within the picture and 4 m round it.
GROWN_TREE, GROWN, GROWN_APART, UNDERGROWTH, MOST_IN_VIEW, CHURCH_TREES, BELT_APART = (0.84, 0.92), (110, 200), 9.0, 0.6, 2, (1, 2), 5.5
#: A HOUSE'S YARD is closed by a low dry wall behind so many houses of a hundred, by a fence behind the others
YARD_WALLED = 0.35
#: NO PIECE OF DRY WALL STANDS ALONE: another stands within so many metres of it, in line with it or round the corner of its yard
WALL_NEXT = 6.6
#: Behind the rim: so many metres from the village's own cells the ring of grown trees stands
BEHIND_RIM = (5.0, 17.0)
#: PLACES OF WORK: only from scenes of these kinds a way with bare feet leads to the road
WORK = ("yard", "graves", "fresh", "well")
#: So many places of bones a floor at the most, one of them a straight wall before a house, and each another form (`Scene.most`):
#: before step B6 a floor had eight stacks, every one a straight wall, in 22 scenes of bones
MOST_BONES = 5
#: THE POND's radius in metres
POND = (7.5, 9.5)
#: HOUSES AT THE EDGE stand outside the walked ground, at its far side and its two flanks, door to the village, as in the first picture
#: the owner was shown: so far from the walked ground at the least and at the most
AT_EDGE = (2.0, 3.5)
#: ... and how far the next one stands along the edge, by chance. THEY STAND IN GROUPS of so many, with so many metres of wall, hedge
#: and trees between two groups: no closed row like teeth.
EDGE_APART, EDGE_ROW, EDGE_GAP = (10.5, 10.5, 12.0, 13.0), (2, 5), (26.0, 40.0)
#: So often a house has a scene before its door, in the village and at the edge, and so often one behind it
FRONT_AT_HOUSE, FRONT_AT_EDGE, LOT_AT_HOUSE = 0.9, 0.45, 0.75
#: No second heap of bones of the same make within this many metres: none comes twice in a view. No second house of the same make within
#: this. No second lid or loose bones of the same make within `SAME_APART`.
BONES_APART, SAME_HOUSE_APART, SAME_APART = 30.0, 30.0, 15.0
#: FOR THE PICTURE'S SHARE: what stands, by the first word of its name: its box in its own measure (from, to along it; from, to across),
#: its height in metres, and how much of it is solid
STANDS = {
    "cart": (-4.0, 1.8, -1.2, 1.2, 1.5, 0.85), "well": (-1.4, 1.4, -1.1, 1.1, 3.0, 0.7), "bones": (-1.5, 1.5, -1.4, 0.4, 1.2, 1.0), "coffin": (-1.05, 1.05, -0.4, 0.4, 0.45, 1.0),
    "fence": (-2.2, 2.2, -0.15, 0.15, 1.2, 0.35), "wall": (-2.2, 2.3, -0.6, 0.6, 0.7, 1.0), "hedge": (-2.2, 2.4, -0.8, 0.9, 0.45, 0.9), "washing": (-4.0, 4.0, -0.15, 0.15, 2.1, 0.4),
    "table": (-0.9, 0.9, -1.2, 0.8, 1.0, 0.8), "crate": (-0.5, 0.5, -0.8, 0.2, 0.6, 1.0), "makers": (-1.4, 1.3, -3.2, 2.1, 1.1, 0.6), "bell": (-0.7, 0.1, -0.15, 0.15, 2.1, 0.5),
    "trestles": (-0.8, 0.8, -0.4, 0.4, 0.68, 0.4), "plank": (-1.4, 1.4, -0.6, 0.6, 0.4, 1.0),
}
#: A tree of size 1: how high its crown's middle is, how wide the crown reaches, and how much of the crown and of its shadow is branch
CROWN = (7.0, 4.6, 0.10, 0.15)


@dataclasses.dataclass
class House:
    x: float
    y: float
    turn: float
    form: str
    make: int = 0
    lit: bool = False
    #: it stands outside the walked ground, at the village's edge, and is no island
    edge: bool = False
    #: the group of houses it belongs to, by its place in `Plan.groups`; -1: it stands alone or at the edge
    group: int = -1

    @property
    def name(self):
        return f"house_{self.form}_{self.make}"


@dataclasses.dataclass
class Thing:
    name: str
    x: float
    y: float
    turn: float
    #: "large" (a cart, a well, a shed), "small", or "flat" (stops nobody and hides nothing)
    kind: str = "small"
    #: metres above the ground: a coffin that lies on two others
    up: float = 0.0
    #: the scene it belongs to, by its place in `Plan.scenes`; -1: none
    scene: int = -1


@dataclasses.dataclass
class Obstacle:
    """A thing on the walked ground that one goes round: a box in its own measure (from, to along it; half its width), set down and turned."""

    x: float
    y: float
    turn: float
    box: tuple
    what: str


@dataclasses.dataclass
class Plan:
    seed: int
    floor: int
    outline: str
    cells: np.ndarray
    #: which island each cell belongs to: 0 on the walked ground and outside the village; the chapel's is 1
    block: np.ndarray
    start: tuple
    stairs: tuple
    #: The road from the gate past the chapel to the far end, in metres, a point about every metre: it has the cart tracks.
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
    #: places kept open for a fight, in cells (x0, x1, y0, y1)
    yards: list
    #: the pond: x, y, radius in metres; or None
    pond: tuple | None
    #: a place for every metre: metres to the smoothed edge of the walked ground, 0 on it. The land's shape follows it.
    far: np.ndarray
    #: 1 or -1: whether across is turned over. With it `in_wood` says where the wood stands.
    mirror: int = 1
    twist: int = 0
    attempt: int = 0
    #: how much smaller than its full size the outline is drawn
    scale: float = 1.0
    #: what each island is, by its number
    kinds: dict = dataclasses.field(default_factory=dict)
    #: what one goes round on the walked ground
    obstacles: list = dataclasses.field(default_factory=list)
    #: the side tracks from the road to a door, each as the road is
    tracks: list = dataclasses.field(default_factory=list)
    #: THE SCENES that were set down whole: name of the variant (`village_scenes.BY_NAME`), x, y, turn, mirrored or not
    scenes: list = dataclasses.field(default_factory=list)
    #: marks on the ground: what ("trodden", "soot", "ice"), x, y, half its length, half its width, turn
    marks: list = dataclasses.field(default_factory=list)
    #: THE WAYS between the scenes: what went there ("feet") and its line, a point every metre
    ways: list = dataclasses.field(default_factory=list)
    #: THE CHURCHYARD: the cells of its wall's oblong (x0, x1, y0, y1, each a cell of the wall itself), and the cells of its gate
    church: tuple = ()
    gate: tuple = ()
    #: THE GROUPS OF HOUSES: x, y of each group's middle in metres, and its own yard in cells (x0, x1, y0, y1) or None
    groups: list = dataclasses.field(default_factory=list)

    def wide(self, p):
        """A place of the floor at the outline's full size: what `in_wood` is asked with."""
        return MIDDLE + (np.asarray(p) - MIDDLE) / self.scale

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


def grown(mask, by):
    """A grid's true cells and every cell within `by` of one, corners counted."""
    for _ in range(by):
        p = np.pad(mask, 1)
        mask = p[:-2, :-2] | p[:-2, 1:-1] | p[:-2, 2:] | p[1:-1, :-2] | p[1:-1, 1:-1] | p[1:-1, 2:] | p[2:, :-2] | p[2:, 1:-1] | p[2:, 2:]
    return mask


def cells_of(places):
    """The cells that places in metres lie in, as a set."""
    return {(int(x), int(y)) for x, y in np.floor(np.asarray(places).reshape(-1, 2) / CELL)}


def own_of(x, y, turn, p):
    """Places of the plan in a piece's own measure: what `set_down` undoes."""
    a, p = np.radians(turn), np.asarray(p, float)
    dx, dy = p[..., 0] - x, p[..., 1] - y
    return np.stack((np.sin(a) * dx + np.cos(a) * dy, np.cos(a) * dx - np.sin(a) * dy), -1)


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


#: For each outline: where the chapel has its middle (up, across from the grid's middle, in metres of the outline at its full size), where
#: its door looks (up, across), and across from the middle where the gate is looked for. Across is mirrored by chance.
#: A run of fence or wall in its own measure: the places it must have room at
RUN = np.c_[np.linspace(-2.1, 2.1, 7), np.zeros(7)]
CHAPELS = {"end": ((70, 0), (-1, 0), -12), "mound": ((34, 0), (-1, 0), 80), "side": ((6, 68), (0, -1), -58), "hamlets": ((66, 0), (-1, 0), 0), "wood": ((52, -22), (-1, 0), 34)}


class Maker:
    def __init__(self, rng, seed, floor, lit, name=None):
        self.rng, self.seed, self.floor, self.lit = rng, seed, floor, lit
        self.name = name or outline_of(seed, floor)
        self.mirror = 1 if rng.random() < 0.5 else -1
        self.twist = int(rng.integers(1 << 30))
        grid = (np.stack(np.meshgrid(np.arange(CELLS), np.arange(CELLS), indexing="ij"), -1) + 0.5) * CELL
        self.pulled = grid + 8.0 * np.stack((noise(grid, 44, self.twist + 3), noise(grid, 44, self.twist + 4)), -1)
        self.places = (np.stack(np.meshgrid(np.arange(CELLS * FINE), np.arange(CELLS * FINE), indexing="ij"), -1) + 0.5) * (CELL / FINE)
        self.things, self.houses, self.graves, self.trees, self.obstacles, self.tracks = [], [], [], [], [], []
        self.scenes, self.marks, self.ways, self.mouths = [], [], [], []
        #: what each island is, by its number: "chapel", "house", "graves", "shed", "pond", the pond
        self.kinds = {}
        self.pond, self.yard_list = None, []

    def at(self, x, y):
        return np.array((MIDDLE + x * self.scale, MIDDLE + y * self.scale * self.mirror))

    # the open ground and the islands in it --------------------------------------------------------------------------------------------

    def fit(self, area):
        """The outline, drawn so small that it holds `area` cells."""
        low, high = 0.4, 1.2
        for _ in range(18):
            self.scale = (low + high) / 2
            self.within = shape(self.name, self.mirror, MIDDLE + (self.pulled - MIDDLE) / self.scale, self.twist)
            low, high = (self.scale, high) if (self.within > 0).sum() < area else (low, self.scale)
        self.inside = self.within > 0

    def fits(self, cells):
        """Whether an island of these cells would keep `GAP` walked cells from every other, from the edge and from the open places."""
        index = np.array(sorted(cells))
        return bool((index >= 2).all() and (index < CELLS - 2).all() and not (self.need | self.kept | self.hold)[tuple(index.T)].any())

    def add(self, cells, kind):
        number = len(self.kinds) + 1
        self.kinds[number] = kind
        self.island[tuple(np.array(sorted(cells)).T)] = number
        self.need = grown(~self.inside | (self.island > 0), GAP)
        self.need_lane = grown(~self.inside, GAP) | grown(self.island > 0, 1)
        return number

    def lay_out(self):
        """The churchyard, the groups of houses and the places kept open for a fight; so often, the outline larger or smaller, until
        620 to 820 cells are left to walk on. Whether that came about, and the walked ground is one."""
        area, state = AREA, self.rng.bit_generator.state
        for _ in range(10):
            self.rng.bit_generator.state = state
            self.fit(area)
            ok = self.islands()
            ground = int((self.inside & (self.island == 0)).sum())
            if ok and AIM[0] <= ground <= AIM[1]:
                break
            # What has no room for its groups of houses and its open places is drawn larger; what has too much or too little ground
            # to walk on, as much larger or smaller as that is.
            area += int(((AIM[0] + AIM[1]) / 2 - ground) / 0.62) if ok else 70
        if not ok or not LEAST_GROUND + 20 <= ground <= MOST_GROUND - 10:
            return False
        self.mend()
        self.walked = self.inside & (self.island == 0)
        # A CHURCHYARD THAT CUTS THE VILLAGE IN TWO makes a floor to throw away, before anything is set on it.
        cells = np.where(self.walked, GROUND, GARDEN)
        return bool(self.walked.any() and reached(cells, tuple(int(v) for v in np.argwhere(self.walked)[0])).count() == int(self.walked.sum()))

    def islands(self):
        rng = self.rng
        self.island = np.zeros((CELLS, CELLS), int)
        self.kept = np.zeros((CELLS, CELLS), bool)
        #: where no island may stand, though it is no place for a fight: the churchyard's ground, the way to its gate, a group's yard
        self.hold = np.zeros((CELLS, CELLS), bool)
        self.kinds, self.houses, self.things, self.yard_list, self.pond, self.later, self.islands_laid = {}, [], [], [], None, [], False
        self.church, self.gate, self.groups, self.ring = (), (), [], {}
        self.need = self.need_lane = grown(~self.inside, GAP)
        if not self.set_chapel() or not self.churchyard():
            return False
        heart = (np.argwhere(self.inside).mean(0) + 0.5) * CELL
        # THE POND is the landmark of the outline "side": 15 to 19 m of ice in the village's middle, and on no other floor.
        if self.name == "side":
            self.throw(self.pond_at, heart, 8)
        # THE COFFIN MAKERS' YARD, one, where the way to the churchyard's gate begins, and the makers' house beside it.
        before_gate = (np.array(self.gate).mean(0) + 0.5) * CELL + 16.0 * self.door_way if self.gate else heart
        if self.throw(self.scene_island("yard"), before_gate, 6):
            self.throw(self.house, (np.argwhere(self.island == len(self.kinds)).mean(0) + 0.5) * CELL, 4, lane=1.0)
        # THE GROUPS OF HOUSES: each round its own middle, where the village has room for it, far from the next and off the churchyard.
        free = self.inside & ~self.need & ~self.hold
        room = sum(np.roll(np.roll(free, dx, 0), dy, 1) for dx in range(-4, 5) for dy in range(-4, 5))
        spots = np.argwhere(free & (room >= GROUP_ROOM))
        middles, wanted = [], int(rng.choice((2, 3, 3, 4, 4)))
        for _ in range(12):
            # ... of twelve ways to choose them by chance, the one that finds the most.
            rng.shuffle(spots)
            found = []
            for c in spots:
                if len(found) < wanted + 2 and all(np.abs(c - m).max() >= GROUPS_APART for m in found):
                    found.append(c)
            if len(found) > len(middles):
                middles = found
        if len(middles) < GROUPS_OF_HOUSES[0]:
            return False
        for c in middles:
            if len(self.groups) < wanted:
                self.group_at(c)
        # PLACES FOR A FIGHT between the groups, where they left room: 20 to 28 m across, far from each other and from the churchyard's
        # court, 4 m from every island and from the edge: nothing to go round stands in them.
        open_, near = int(rng.integers(LEAST_YARDS, MOST_YARDS + 1)), grown(~self.inside | (self.island > 0), 1)
        court = self.kept.copy()
        for _ in range(1500):
            side = int(rng.choice((5, 5, 6, 6, 7)))
            x, y = (int(v) for v in rng.integers(3, CELLS - 3 - side, 2))
            box = (slice(x, x + side), slice(y, y + side))
            if (near | self.hold | self.kept)[box].any() or grown(court, 6)[box].any() or any(max(abs(x + side / 2 - (a + b) / 2), abs(y + side / 2 - (c + d) / 2)) < YARDS_APART for a, b, c, d in self.yard_list):
                continue
            self.kept[box] = True
            self.yard_list.append((x, x + side, y, y + side))
            if len(self.yard_list) == open_:
                break
        if len(self.yard_list) < LEAST_YARDS:
            return False
        # A GROUP is three houses and more; what came to fewer makes the floor one to throw away.
        if len(self.groups) < GROUPS_OF_HOUSES[0] or any(len(g[3]) < GROUP_HOUSES[0] for g in self.groups):
            return False
        for number, group in enumerate(self.groups):
            for house in group[3]:
                house.group = number
        return True

    def churchyard(self):
        """ONE CHURCHYARD, laid out as a real one, at the village's edge: the chapel at its back; to each side of the chapel a strip
        that is full of graves from the chapel's wall to the churchyard's, fields of dug-up graves and between them the old rows
        nobody dug up; between the strips, before the chapel's door, a court of 20 by 24 m, which is one of the floor's places for a
        fight; and round all of it a low wall, with its gate before the door and one gap more into the court. Where the village
        would go on for less than 44 m beside the wall, it ends at the wall. One field of fresh graves lies outside the wall, right
        beside it. The churchyard is the one thing on a floor that is not walked round: it is entered."""
        rng = self.rng
        way = np.array((int(round(self.door_way[0])), int(round(self.door_way[1]))))
        beside = np.array((way[1], -way[0]))
        chapel = np.argwhere(self.island > 0)
        u, v = chapel @ way, chapel @ beside
        wide = FIELD_WIDE[abs(way[1])]
        back, front, low, high = int(u.min()) - 1, int(u.max()) + COURT_BEFORE + 1, int(v.min()) - wide - 1, int(v.max()) + wide + 1
        corners = np.array([a * way + c * beside for a in (back, front) for c in (low, high)])
        (x0, y0), (x1, y1) = corners.min(0), corners.max(0)
        if min(x0, y0) < 4 or max(x1, y1) > CELLS - 5:
            return False
        outer = np.zeros((CELLS, CELLS), bool)
        outer[x0 : x1 + 1, y0 : y1 + 1] = True
        # THE CHURCHYARD IS THE VILLAGE'S: where the outline would cut through it, the outline gives way.
        outline = self.inside.copy()
        self.inside = self.inside | grown(outer, GAP)
        self.need, self.need_lane = grown(~self.inside | (self.island > 0), GAP), grown(~self.inside, GAP) | grown(self.island > 0, 1)
        # THE FIELDS: four or five, in the two strips, one behind the other; so many that the churchyard has 45 to 70 graves with
        # its old stones.
        fields, strips, wanted = 0, [], int(rng.integers(FIELDS[0], FIELDS[1] + 1))
        for side in rng.permutation(2):
            strip = np.zeros((CELLS, CELLS), bool)
            strips.append(strip)
            first = int(v.max()) + 1 if side else low + 1
            for a in range(back + 1, front):
                for c in range(first, first + wide):
                    strip[tuple(a * way + c * beside)] = True
            self.hold = ~strip
            middle = (first + wide / 2) * beside
            for part in rng.permutation(3):
                dug = sum(len(scene.graves) for scene, *_ in self.later)
                if fields < wanted and dug <= CHURCH_GRAVES[1] - 8 - GROUP[1]:
                    heart = ((back + 1 + (0.15 + 0.35 * part) * (front - back - 1)) * way + middle) * CELL
                    fields += self.throw(self.scene_island("graves"), heart, 8, lane=1.0)
        self.hold = np.zeros((CELLS, CELLS), bool)
        if fields < FIELDS[0]:
            return False
        # THE COURT before the door, as wide as the chapel's own ground: a place for a fight, and what can be walked to from it.
        court = np.array([a * way + c * beside for a in (int(u.max()) + 1, front - 1) for c in (int(v.min()), int(v.max()))])
        box = (int(court[:, 0].min()), int(court[:, 0].max()) + 1, int(court[:, 1].min()), int(court[:, 1].max()) + 1)
        self.kept[box[0] : box[1], box[2] : box[3]] = True
        self.yard_list.append(box)
        reach = self.kept.copy()
        for _ in range(12):
            reach = grown(reach, 1) & outer & (self.island == 0) & ~strips[0] & ~strips[1]
        # WHAT IS LEFT OF A STRIP beside its fields, and what no way leads to, are the old rows: stones and crosses nobody dug up, and
        # what has grown over them.
        for k, strip in enumerate(strips):
            rest = (strip | (outer & ~reach if k else np.zeros_like(strip))) & (self.island == 0)
            rest[x0, :] = rest[x1, :] = rest[:, y0] = rest[:, y1] = False
            if rest.any():
                self.add({(int(x), int(y)) for x, y in np.argwhere(rest)}, "old")
        # BESIDE THE WALL the village ends at the wall, where it would go on for less than 44 m: no strip of ground is left there
        # that leads nowhere. Behind it, it ends at the wall.
        self.inside = outline | outer
        beyond = self.inside & ~outer
        self.inside &= ~(beyond & ~grown(~grown(~beyond, 5), 5) & grown(outer, 12))
        self.need, self.need_lane = grown(~self.inside | (self.island > 0), GAP), grown(~self.inside, GAP) | grown(self.island > 0, 1)
        ring = [(x, y0) for x in range(x0, x1)] + [(x1, y) for y in range(y0, y1)] + [(x, y1) for x in range(x1, x0, -1)] + [(x0, y) for y in range(y1, y0, -1)]
        many = len(ring)
        # THE GATE, 8 m wide, before the chapel's door; and one gap of 4 m at one end of the court's wall.
        at_door = int(np.floor(self.door @ beside / CELL - 0.5))
        gate = [ring.index(tuple(front * way + c * beside)) for c in (at_door, at_door + 1)]
        ends = [c for c in (int(v.min()), int(v.max())) if c < at_door - 1 or c > at_door + 2]
        open_ = set(gate) | ({ring.index(tuple(front * way + ends[int(rng.integers(len(ends)))] * beside))} if ends else set())
        # THE WALL: each stretch between two openings is an island of its own.
        runs, run = [], []
        start = min(open_)
        for step in range(many + 1):
            k = (start + step) % many
            if k in open_ or step == many:
                if run:
                    runs.append(run)
                run = []
            else:
                run.append(ring[k])
        for run in runs:
            self.add(set(run), "wall")
        for c in ring:
            # how the wall runs through this cell: across the screen at its near and far side, up the screen at its flanks
            self.ring[c] = (45.0 if c in ((x0, y0), (x1, y1)) else -45.0) if c in ((x0, y0), (x1, y0), (x1, y1), (x0, y1)) else 0.0 if c[0] in (x0, x1) else 90.0
        self.church, self.gate = (int(x0), int(x1), int(y0), int(y1)), tuple(ring[k] for k in gate)
        # No island but the churchyard's own stands inside the wall, and none on the 16 m before its gate.
        self.hold[x0 : x1 + 1, y0 : y1 + 1] = True
        for a in range(front + 1, front + 5):
            for c in (at_door, at_door + 1):
                self.hold[tuple(a * way + c * beside)] = True
        # THE FRESH GRAVES, outside the wall and right beside it: their middle no farther than 9 m from a place 12 m before the wall.
        walls = [c for run in runs for c in run]
        for k in rng.permutation(len(walls))[:16]:
            c = np.array(walls[k])
            away = np.array((-1 if c[0] == x0 else 1 if c[0] == x1 else 0, -1 if c[1] == y0 else 1 if c[1] == y1 else 0))
            heart = (c + 0.5 + 3 * away) * CELL
            if min(np.abs(c - g).max() for g in self.gate) < 6 or abs(away).sum() != 1:
                continue

            def fresh(p, heart=heart):
                made = self.scene_island("fresh")(p)
                if made is None:
                    return None
                cells, kind, stay, apart = made
                middle = (np.array(sorted(cells)).mean(0) + 0.5) * CELL
                return cells, kind, stay, lambda mx, my: apart(mx, my) & (np.hypot(middle[0] + mx - heart[0], middle[1] + my - heart[1]) <= 9.0)

            if self.throw(fresh, heart, 3, lane=1.0):
                return True
        return False

    def group_at(self, cell):
        """A GROUP OF HOUSES round the middle of this cell: three to six, as close to it and to each other as they can stand and none
        farther than 30 m from it, a lane of 4 m between two of them more often than not; three of five groups have a yard of their own
        in their middle, which stays open. Whether it came to three houses; if not, nothing of it stays."""
        rng = self.rng
        middle, court = (np.array(cell) + 0.5) * CELL, None
        before = (self.island.copy(), dict(self.kinds), len(self.houses), self.need, self.need_lane, self.hold.copy())
        if rng.random() < COURT:
            a, b = (2, 3) if rng.random() < 0.5 else (3, 2)
            x, y = int(cell[0]) - 1, int(cell[1]) - 1
            if not (self.need | self.kept | self.hold)[x : x + a, y : y + b].any():
                court = (x, x + a, y, y + b)
                self.hold[x : x + a, y : y + b] = True

        def house(p):
            cells, kind, stay, allow = self.house(p, gable=rng.random() < GABLE)
            return cells, kind, stay, lambda mx, my: allow(mx, my) & (np.hypot(p[0] + mx - middle[0], p[1] + my - middle[1]) <= GROUP_REACH)

        houses, first = [], len(self.kinds)
        for _ in range(int(rng.integers(GROUP_HOUSES[0], GROUP_HOUSES[1] + 1))):
            # SIDE BY SIDE with a house of its group, their yards against each other, more often than across a lane of 4 m from it.
            own = self.island > first
            if (houses and rng.random() < BESIDE and self.throw(house, middle, 5, beside=own)) or self.throw(house, middle, 5, lane=0.75 if not houses else 1.0):
                houses.append(self.houses[-1])
        if len(houses) < GROUP_HOUSES[0]:
            self.island, self.kinds, self.need, self.need_lane, self.hold = before[0], before[1], before[3], before[4], before[5]
            del self.houses[before[2] :]
            return False
        self.groups.append((float(middle[0]), float(middle[1]), court, houses))
        return True

    def throw(self, make, heart, tries=3, lane=None, beside=None):
        """An island set down where it has room, AS NEAR TO THE HEART AS IT CAN STAND: the village has grown round its chapel, one island
        after another, each as close to those before it as 8 m allow. Chance moves each a little, so that no rows come of it.

        `make` gives the island at a place in the middle of the grid: its cells, its kind, what to do when it stays (moved by so many
        metres), and maybe which moves it allows. `beside`: the cells of the islands this one may stand AGAINST, side by side across
        the screen, as the houses of one group do; before and behind them it keeps 8 m as from every other.
        """
        rng = self.rng
        reach = 24
        # A LANE: this island may stand one cell from another; from the edge it keeps two.
        lane = beside is None and rng.random() < (LANES if lane is None else lane)
        bad = np.pad((self.need_lane if lane else self.need) | self.kept | self.hold, reach, constant_values=True)
        if beside is not None:
            ranks = beside.copy()
            for k in range(1, GAP + 1):
                ranks[k:] |= beside[:-k]
                ranks[:-k] |= beside[k:]
            bad = np.pad(grown(~self.inside | ((self.island > 0) & ~beside), GAP) | ranks | self.kept | self.hold, reach, constant_values=True)
        shut = np.pad(~self.inside | (self.island > 0), reach, constant_values=True)
        for _ in range(tries):
            made = make(MIDDLE + rng.uniform(0, CELL, 2))
            if made is None:
                continue
            cells, kind, stay, *allow = made
            own = np.array(sorted(cells))
            low = own.min(0)
            fit = np.ones((CELLS, CELLS), bool)
            for dx, dy in own - low:
                fit &= ~bad[reach + dx : reach + dx + CELLS, reach + dy : reach + dy + CELLS]
            moved = (np.stack(np.meshgrid(np.arange(CELLS), np.arange(CELLS), indexing="ij"), -1) - low) * CELL
            if allow:
                fit &= allow[0](moved[..., 0], moved[..., 1])
            if not fit.any():
                continue
            # HOW CLOSE it would stand: how many of the cells that lie 12 m round it are another island or the edge.
            part = np.zeros(tuple(own.max(0) - low + 1 + 2 * (GAP + 1)), bool)
            part[tuple((own - low + GAP + 1).T)] = True
            touch = np.zeros((CELLS, CELLS))
            for dx, dy in np.argwhere(grown(part, GAP + 1) & ~grown(part, GAP)) - (GAP + 1):
                touch += shut[reach + dx : reach + dx + CELLS, reach + dy : reach + dy + CELLS]
            far = np.linalg.norm((own.mean(0) + 0.5) * CELL + moved - heart, axis=-1) / CELL - CLOSE * touch + rng.uniform(0, LOOSE_BY, fit.shape)
            at = np.array(np.unravel_index(np.where(fit, far, np.inf).argmin(), fit.shape))
            new = {(int(x), int(y)) for x, y in own - low + at}
            if lane:
                # A LANE IS NEVER THE ONLY WAY: where this island would leave one, it keeps 8 m as the others do.
                ground = self.inside & (self.island == 0)
                ground[tuple(np.array(sorted(new)).T)] = False
                if not one_piece(ground):
                    lane, bad = False, np.pad(self.need | self.kept | self.hold, reach, constant_values=True)
                    fit = np.ones((CELLS, CELLS), bool)
                    for dx, dy in own - low:
                        fit &= ~bad[reach + dx : reach + dx + CELLS, reach + dy : reach + dy + CELLS]
                    if allow:
                        fit &= allow[0](moved[..., 0], moved[..., 1])
                    if not fit.any():
                        continue
                    at = np.array(np.unravel_index(np.where(fit, far, np.inf).argmin(), fit.shape))
                    new = {(int(x), int(y)) for x, y in own - low + at}
            stay(self.add(new, kind), (at - low) * CELL)
            return True
        return False

    def set_chapel(self):
        """The chapel where the outline has it, its door as the outline says; on a mound it has the slope round it."""
        (cx, cy), door, _ = CHAPELS[self.name]
        rng = self.rng
        door = np.array((door[0], door[1] * self.mirror), float)
        turn = float(np.degrees(np.arctan2(-door[0], -door[1])))
        self.mound = float(rng.uniform(1.9, 2.5)) if self.name == "mound" else 0.0
        x0, x1, half = CHAPEL_BOX
        slope = SLOPE if self.mound else 1.5
        for _ in range(40):
            p = np.round(self.at(cx, cy) + rng.uniform(-6, 6, 2))
            cells = cells_of(set_down(p[0], p[1], turn, inside_of(x0 - slope, x1 + slope, -half - slope, half + slope, 0.9)))
            cells |= {c for c in hidden(chapel_points((p[0], p[1], turn), self.mound)) if 0 <= c[0] < CELLS and 0 <= c[1] < CELLS}
            # BEFORE THE DOOR a place belongs to the chapel: the coffins that waited stand there in two rows.
            at_door, beside = set_down(p[0], p[1], turn, np.array((x0, 0.0))), np.array((door[1], -door[0]))
            court = inside_of(-FORECOURT[0], FORECOURT[0], 0.0, FORECOURT[1], 0.9)
            cells |= {c for c in cells_of(at_door + court[:, :1] * beside + court[:, 1:] * door) if 0 <= c[0] < CELLS and 0 <= c[1] < CELLS}
            cells = closed(cells)
            if self.fits(cells):
                self.chapel = (float(p[0]), float(p[1]), turn)
                self.add(cells, "chapel")
                self.door = set_down(p[0], p[1], turn, np.array((x0, 0.0)))
                self.door_way = door
                return True
        return False

    def house(self, p, form=None, gable=False):
        """A house, its door toward the camera and turned a little, with at least 4 m behind it that its roof hides: of several places within
        its cell, the one whose island is smallest. `gable`: it stands with its gable to the camera, its door to one side."""
        rng = self.rng
        turn = float(rng.uniform(TURNED[0], TURNED[1]) * rng.choice((-1, 1)))
        if gable:
            turn = float(rng.choice((-90.0, 90.0)) + rng.uniform(-GABLE_TURNED, GABLE_TURNED))
        forms = list(FORMS)
        rng.shuffle(forms)
        for chosen in [form] if form else forms:
            form = chosen
            if FORMS[form][1] <= LONG[int(rng.integers(len(LONG)))]:
                break
        best = None
        for shift in rng.uniform(-2, 2, (12, 2)):
            house = House(float(p[0] + shift[0]), float(p[1] + shift[1]), turn, form)
            cells = house_cells(house)
            if best is None or len(cells) < len(best[1]):
                best = (house, cells)
        house, cells = best

        def free(make, mx, my):
            # NO TWO HOUSES ALIKE in one view: none of the same form and make within 30 m.
            like = [h for h in self.houses if (h.form, h.make) == (form, make)]
            return np.all([np.hypot(house.x + mx - h.x, house.y + my - h.y) >= SAME_HOUSE_APART + 0.5 for h in like], 0) if like else np.ones(np.shape(mx), bool)

        def stay(number, moved):
            makes = [k for k in MAKES if free(k, *moved)]
            house.x, house.y, house.make = float(house.x + moved[0]), float(house.y + moved[1]), makes[int(rng.integers(len(makes)))]
            self.houses.append(house)

        return cells, "house", stay, lambda mx, my: np.any([free(k, mx, my) for k in MAKES], 0)

    def used(self):
        """Every scene this floor has so far, also the islands that wait to be laid: name, x, y."""
        waits = [] if self.islands_laid else [(scene.name, float(p[0]), float(p[1])) for scene, p, *_ in self.later]
        return [(name, x, y) for name, x, y, *_ in self.scenes] + waits

    def variant(self, kind, at, p=None, small=False):
        """THE VARIANT of a kind of scene, for one sort of place, of which this floor has the fewest: the same one stands `MOST_SAME`
        times a floor at the most and never twice within `SAME_VARIANT_APART` metres. A floor has `MOST_BONES` scenes of bones at the
        most, none of them near the chapel. None when no variant is left for this place. `p`: where it would stand; None for an
        island, which is moved to its place afterwards. `small`: only a variant that may stand at the rim of a place for a fight."""
        used = self.used()
        count = collections.Counter(name for name, *_ in used)
        bones = [vs.BY_NAME[name].at for name, *_ in used if vs.BY_NAME[name].kind == "bones"]
        if kind == "bones" and (len(bones) >= MOST_BONES or (at == "front" and "front" in bones) or (p is not None and np.hypot(p[0] - self.chapel[0], p[1] - self.chapel[1]) < BONES_OFF_CHAPEL)):
            return None
        if kind == "graves" and at != "island" and sum(vs.BY_NAME[name].kind == "graves" and vs.BY_NAME[name].at != "island" for name, *_ in used) >= MOST_SINGLE:
            return None
        free = [s for s in vs.BY_KIND[kind] if s.at == at and count[s.name] < min(MOST_SAME, s.most) and (not small or is_small(s)) and (kind != "graves" or at == "island" or len(s.graves) <= SINGLE)
                and (p is None or all(name != s.name or np.hypot(x - p[0], y - p[1]) >= SAME_VARIANT_APART for name, x, y in used))]
        if not free:
            return None
        free = [s for s in free if count[s.name] == min(count[s.name] for s in free)]
        return free[int(self.rng.integers(len(free)))]

    def scene_island(self, kind):
        """An island that is ONE SCENE, whole: the graves dug up in rows, the coffin maker's yard. Its cells are those of the scene's own
        ground, turned and mirrored as it will be set down. It may be moved only to where the same variant does not stand within
        `SAME_VARIANT_APART` metres."""
        def make(p):
            rng, scene = self.rng, self.variant(kind, "island")
            if scene is None:
                return None
            mirror, turn = bool(rng.integers(2)), float(scene.turns[int(rng.integers(len(scene.turns)))])
            # ON THE LATTICE of half a metre: an open grave's own strip of ground replaces the land there.
            p = np.round(2 * p) / 2
            a0, a1, b0, b1 = vs.box_of(scene, mirror)
            cells = cells_of(set_down(p[0], p[1], turn, np.vstack((inside_of(a0, a1, b0, b1, 0.8), outline(a0, a1, b0, b1, 0.8)))))
            if kind == "yard":
                cells |= hidden(shed_points(Thing(scene.things[0][0], float(p[0]), float(p[1]), turn, "large")))
            same = [(x, y) for name, x, y in self.used() if name == scene.name]

            def apart(mx, my):
                return np.all([np.hypot(p[0] + mx - x, p[1] + my - y) >= SAME_VARIANT_APART for x, y in same], 0) if same else np.ones(np.shape(mx), bool)

            return closed(cells), {"yard": "shed"}.get(kind, kind), lambda number, moved: self.later.append((scene, p + moved, turn, mirror, number)), apart
        return make

    def pond_at(self, p):
        radius = float(self.rng.uniform(*POND))
        ring = inside_of(-radius - 1.2, radius + 1.2, -radius - 1.2, radius + 1.2, 0.8)
        cells = closed(cells_of(p + ring[np.linalg.norm(ring, axis=1) < radius + 1.2]))

        def stay(number, moved):
            self.pond = (float(p[0] + moved[0]), float(p[1] + moved[1]), radius)

        return (cells, "pond", stay) if self.pond is None else None

    def mend(self):
        """What packing has left narrow is given to the island beside it; no corner pinches the walked ground shut."""
        for _ in range(8):
            cells = np.where(self.inside & (self.island == 0), GROUND, GARDEN)
            # A LANE STAYS: a narrow cell with walked ground at both its ends. What ends blind is given to the island beside it.
            ground = np.pad(cells == GROUND, 1)
            runs = (ground[:-2, 1:-1] & ground[2:, 1:-1]) | (ground[1:-1, :-2] & ground[1:-1, 2:])
            thin = np.argwhere(narrow(cells) & ~runs)
            a, b, c, d = (cells[:-1, :-1] == GROUND), (cells[1:, 1:] == GROUND), (cells[1:, :-1] == GROUND), (cells[:-1, 1:] == GROUND)
            pinch = [tuple(v) for v in np.argwhere(a & b & ~c & ~d)] + [(x + 1, y) for x, y in np.argwhere(~a & ~b & c & d)]
            if not len(thin) and not pinch:
                break
            for x, y in [tuple(v) for v in thin] + pinch:
                around = self.island[max(x - 1, 0) : x + 2, max(y - 1, 0) : y + 2]
                self.island[x, y] = around.max() if around.max() else -1
        # What joined no island is the land outside.
        self.inside &= self.island >= 0
        self.island[self.island < 0] = 0

    def measure(self):
        """For every metre: how far the walked ground is, how much room there is on it, and which island it belongs to."""
        fine = np.repeat(np.repeat(self.walked, FINE, 0), FINE, 1)
        self.soft = blurred(fine.astype(float), 2.0)
        self.far = blurred(away_from(self.soft > 0.5, 40), 1.0)
        gx, gy = np.gradient(self.far)
        long = np.maximum(np.hypot(gx, gy), 1e-6)
        #: the way from a place to the nearest walked ground, one long
        self.to_way = np.stack((-gx / long, -gy / long), -1)
        #: metres to the walked cells, 0 on them; and on them, metres to what is not walked
        self.near, self.room = away_from(fine, 40), away_from(~fine, 40)
        self.fine_block = np.repeat(np.repeat(self.island, FINE, 0), FINE, 1)
        self.taken = fine.copy()
        #: where something solid stands, which nothing else may stand in; `taken` also holds the room each thing keeps round it
        self.hard = fine.copy()
        self.cells = np.where(self.walked, GROUND, np.where(self.inside, GARDEN, BORDER))

    # helpers ---------------------------------------------------------------------------------------------------------------------------

    def fine(self, p):
        return tuple(np.clip((np.asarray(p) / (CELL / FINE)).astype(int), 0, CELLS * FINE - 1).T)

    def cell(self, p):
        return tuple(np.clip((np.asarray(p) // CELL).astype(int), 0, CELLS - 1).T)

    def band(self, block, low, high):
        """The places of the land outside (0) or of an island that lie `low` to `high` metres from the walked cells, in order round it."""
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
        """Whether nothing stands at these places yet, none is walked on, and (given an island) they are all in it."""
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

    def along(self, p, to_city=False):
        """The turn at which a piece's own X runs along the edge of the walked ground here; `to_city`: of the two, the one that points down the screen."""
        to = self.to_way[self.fine(p)]
        t = np.array((-to[1], to[0]))
        if to_city and t[0] > 0:
            t = -t
        return float(np.degrees(np.arctan2(t[0], t[1])))

    def facing(self, p):
        """The turn at which a piece's own -Y looks at the walked ground from here."""
        to = self.to_way[self.fine(p)]
        return float(np.degrees(np.arctan2(to[1], -to[0])))

    def put(self, name, p, turn, kind="small", room=0.6, up=0.0):
        self.things.append(Thing(name, float(p[0]), float(p[1]), float(turn), kind, float(up)))
        self.take(p + inside_of(-room, room, -room, room, 0.5), kind == "large" or name in BONES)

    def may(self, name, p, turn, block, kind="small", room=0.6):
        """A thing set down in its island if nothing stands there; whether it was."""
        if not self.free(p + inside_of(-room, room, -room, room, 0.5), block):
            return False
        self.put(name, p, turn, kind, room)
        return True

    def heap(self, p):
        """A heap of bones no make of which stands within three views: none comes twice in a picture. None stands where a view holds
        the chapel: the two together are more triangles than a view may have."""
        if np.hypot(p[0] - self.chapel[0], p[1] - self.chapel[1]) < BONES_OFF_CHAPEL:
            return None
        used = {t.name for t in self.things if t.name in BONES and np.hypot(t.x - p[0], t.y - p[1]) < BONES_APART}
        names = [n for n in BONES if n not in used]
        return names[int(self.rng.integers(len(names)))] if names else None

    def lay(self, scene, x, y, turn, mirror, block=None, ground=False):
        """A SCENE SET DOWN WHOLE at x, y, turned and mirrored: its things, its graves, its marks on the ground, and where people came and
        went. Nothing of it lies outside its own ground. Given an island, what would stand outside that island is left out (a short house
        has a short front). Its ground is then taken, so that nothing else is set down in it. Returns its number in `scenes`."""
        rng, number = self.rng, len(self.scenes)
        self.scenes.append((scene.name, float(x), float(y), float(turn), bool(mirror)))

        def at(a, b):
            return set_down(x, y, turn, np.array((a, b), float))

        for name, a, b, own, kind, up in vs.things_of(scene, mirror):
            p = at(a, b)
            if name == "bones?":
                name = self.heap(p)
            elif name == "loose?":
                near = {t.name for t in self.things if t.name in LOOSE and np.hypot(t.x - p[0], t.y - p[1]) < SAME_APART}
                free = [n for n in LOOSE if n not in near]
                name = free[int(rng.integers(len(free)))] if free else None
            if name is None or (block is not None and kind != "flat" and (self.fine_block[self.fine(p)] != block or self.near[self.fine(p)] < 0.3)):
                continue
            # A COIL OF ROPE lies in few places of a floor: it is known again at once.
            if name.startswith("rope") and sum(other.name.startswith("rope") for other in self.things) >= MOST_ROPES:
                continue
            # The scene is the same each time; no hand sets a thing down twice alike. What is large keeps its place to the centimetre.
            if kind != "large":
                p, own = p + np.clip(rng.normal(0, HAND[0], 2), -2 * HAND[0], 2 * HAND[0]), own + float(np.clip(rng.normal(0, HAND[1]), -2 * HAND[1], 2 * HAND[1]))
            self.things.append(Thing(name, float(p[0]), float(p[1]), float(turn + own), kind, up, number))
        for a, b, dug in vs.graves_of(scene, mirror):
            self.grave(at(a, b), dug)
        for what, a, b, long, wide, own in vs.marks_of(scene, mirror):
            self.marks.append((what, *(float(v) for v in at(a, b)), long, wide, float(turn + own)))
        self.mouths.append(at(-scene.mouth[0] if mirror else scene.mouth[0], scene.mouth[1]))
        if not ground:
            self.take(set_down(x, y, turn, inside_of(*vs.box_of(scene, mirror), 0.5)))
        return number

    def island_scenes(self):
        """The scenes that are islands of their own, where their islands came to stand."""
        for scene, p, turn, mirror, _ in self.later:
            self.lay(scene, p[0], p[1], turn, mirror)
        self.islands_laid = True

    def chapel_things(self):
        """The stairs before the door, the bell, and old graves to both sides of the path up to it."""
        p, turn = np.array(self.chapel[:2]), self.chapel[2]
        x0, x1, half = CHAPEL_BOX
        self.take(set_down(p[0], p[1], turn, inside_of(x0 - 1, x1 + 1, -half - 1, half + 1, 0.5)), True)
        self.cells[self.cell(set_down(p[0], p[1], turn, inside_of(x0, x1, -half, half, 1.0)))] = CHAPEL
        walked = np.argwhere(self.walked)
        self.stairs = tuple(int(v) for v in walked[np.linalg.norm((walked + 0.5) * CELL - self.door, axis=1).argmin()])
        line = self.door + np.linspace(0, 1, 30)[:, None] * ((np.array(self.stairs) + 0.5) * CELL - self.door)
        self.take((line[:, None] + inside_of(-1.0, 1.0, -1.0, 1.0, 0.5)[None]).reshape(-1, 2))
        # The path up to the door is the chapel's: nothing stands on it.
        self.cells[self.cell(line[~self.walked[self.cell(line)]])] = CHAPEL
        self.put("bell", set_down(p[0], p[1], turn, np.array((x0 - 1.2, half + 1.6))), turn + 90, room=0.8)
        # THE COFFINS THAT WAITED, in two rows before the door: the scene's own "away" is the way out of the door.
        self.lay(self.variant("steps", "door", self.door), self.door[0], self.door[1], float(np.degrees(np.arctan2(-self.door_way[1], self.door_way[0]))), bool(self.rng.integers(2)), 1)
        beside = np.array((self.door_way[1], -self.door_way[0]))
        for back in (1.5, 4.5):
            for step in (-8.4, -6.0, 6.0, 8.4):
                q = self.door + back * self.door_way + step * beside + self.rng.uniform(-0.3, 0.3, 2)
                if self.free(q + inside_of(-0.5, 0.5, -0.5, 0.5, 0.5), 1):
                    self.grave(q - STONE, False)

    def church_wall(self):
        """THE CHURCHYARD'S WALL: a piece of 4 m in every cell of it, a metre high; one in seven has fallen in, and so has each that ends
        at the gate or at a gap."""
        rng, last = self.rng, 0
        for cell, turn in self.ring.items():
            number = int(self.island[cell])
            if self.kinds.get(number) != "wall":
                continue
            x, y = cell
            ends = sum(self.island[a, b] == number and (a, b) in self.ring for a, b in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1))) < 2
            last = 2 if ends or rng.random() < 0.14 else 1 - last if last < 2 else int(rng.integers(2))
            q = (np.array(cell) + 0.5) * CELL + rng.normal(0, 0.12, 2)
            self.put(CHURCH_WALLS[last], q, turn + float(rng.normal(0, 2.0)), room=0.3)
            self.take(set_down(q[0], q[1], turn, RUN), True)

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
            self.take(q + inside_of(-0.4, 0.4, -0.4, 0.4, 0.4), True)
            if self.cells[self.cell(q)] == GARDEN:
                self.cells[self.cell(q)] = GRAVES

    def lots(self):
        """Each house on its island. BEFORE IT a scene: the table of the evening meal, the coffins that were carried out of it, or the
        bones stacked at its wall. BEHIND IT, where its roof hides nothing, another, and the fence of its garden, which follows the house."""
        rng = self.rng
        for house in self.houses:
            number = 0 if house.edge else int(self.island[self.cell((house.x, house.y))])
            wide, long = FORMS[house.form][:2]
            self.take(set_down(house.x, house.y, house.turn, inside_of(*house_box(house, 0.5), 0.5)), True)
            if not house.edge:
                self.cells[self.cell(set_down(house.x, house.y, house.turn, inside_of(*house_box(house), 1.0)))] = HOUSE

            def own(a, b, house=house):
                return set_down(house.x, house.y, house.turn, np.array((a, b), float))

            # BEFORE THE DOOR one scene, of the kind that chance names first and that has a variant left which does not stand near; a house
            # for which none is left has nothing before its door.
            before, back = own(0.0, -wide / 2), own(0.0, wide / 2)
            for kind in rng.choice(FRONTS, len(FRONTS), replace=False, p=FRONT_FIRST) if rng.random() < (FRONT_AT_EDGE if house.edge else FRONT_AT_HOUSE) else ():
                scene = self.variant(str(kind), "front", before)
                if scene is not None and (kind != "bones" or self.heap(before) is not None):
                    self.lay(scene, *before, house.turn, bool(rng.integers(2)), number)
                    break
            scene = None if house.edge or rng.random() > LOT_AT_HOUSE else self.variant("lot", "back", back)
            if scene is not None:
                self.lay(scene, *back, house.turn, bool(rng.integers(2)), number)
            # THE YARD behind the house: a fence, or a low dry wall, STARTS AT THE HOUSE'S CORNER, runs down one flank, along the back
            # and up the other flank to the other corner. It has one gap for a gate, and a wall has one place where it has fallen
            # and its stones lie below it. No piece of it stands alone: each has its next in line or round the corner.
            round_ = [(-(long / 2 + 1.0), wide / 2 + BACK - 2.0, 90.0)] + [(u, wide / 2 + BACK + 0.3, 0.0) for u in np.arange(-long / 2 + 1.6, long / 2, 4.5)]
            round_.append((long / 2 + 1.0, wide / 2 + BACK - 2.0, 90.0))
            walled, gate = rng.random() < YARD_WALLED, int(rng.integers(len(round_)))
            turns = [house.turn + quarter + rng.normal(0, 2) for *_, quarter in round_]
            there = [k != gate and self.free(set_down(*own(u, v), turns[k], RUN), number) for k, (u, v, _) in enumerate(round_)]
            stands = [k for k, s in enumerate(there) if s and ((k > 0 and there[k - 1]) or (k + 1 < len(there) and there[k + 1]))]
            fallen, last = stands[int(rng.integers(len(stands)))] if stands and walled else -1, None
            for k in stands:
                q = own(*round_[k][:2])
                last = FENCES[(FENCES.index(last) + 1 + int(rng.integers(2))) % 3] if last else FENCES[int(rng.integers(3))]
                name = (WALLS[1] if k == fallen else WALLS[0]) if walled else "fence_cloth" if rng.random() < 0.08 else last
                self.put(name, q, turns[k], room=0.3)
                self.take(set_down(q[0], q[1], turns[k], RUN))

    def sheds(self):
        for thing in [t for t in self.things if t.name in SHEDS]:
            long, behind, before, _ = SHEDS[thing.name]
            self.take(set_down(thing.x, thing.y, thing.turn, inside_of(-long / 2 - 0.5, long / 2 + 0.5, -before - 0.3, behind + 0.5, 0.5)), True)
            self.cells[self.cell(set_down(thing.x, thing.y, thing.turn, inside_of(-long / 2, long / 2, -behind, behind, 1.0)))] = SHED

    def pond_things(self):
        if self.pond:
            p, radius = np.array(self.pond[:2]), self.pond[2]
            apart = np.linalg.norm(self.places - p, axis=-1)
            self.take(self.places[apart < radius + 0.6], True)
            self.cells[self.cell(self.places[apart < radius - 1.0])] = HOLLOW

    def furnish(self):
        """THE CHURCHYARD'S OLD GRAVES, and what stands in an island's bare cells. IN THE CHURCHYARD every cell that holds nothing yet
        gets two old graves: a stone or a cross, and before it the bed that has sunk. They stand in rows across the screen, each a
        little off its row, and here and there one is missing. No hedge and no fence stands between its fields. OUTSIDE IT a bare cell holds what grew there, thorn, or two
        pieces of dry wall in one line: no piece of wall stands alone."""
        rng = self.rng
        draft = self.draft()
        bare = bare_cells(draft, True)
        x0, x1, y0, y1 = self.church
        at_court = grown(draft.walked, 1)
        for x, y in [c for c in bare if x0 < c[0] < x1 and y0 < c[1] < y1]:
            number, stands = int(self.island[x, y]), 0
            for side in (-1.0, 1.0):
                q = (np.array((x, y)) + 0.5) * CELL + (rng.normal(0, 0.2), side + rng.normal(0, 0.25))
                if (rng.random() >= OLD_LEFT_OUT or (at_court[x, y] and not stands)) and self.free(q + inside_of(-0.5, 0.5, -0.5, 0.5, 0.5), number):
                    self.grave(q - STONE, False)
                    stands += 1
            # At the court something stands in every cell: where no grave has room, the thorn that grew over one.
            if at_court[x, y] and not stands:
                self.put(HEDGES[int(rng.integers(2))], (np.array((x, y)) + 0.5) * CELL, float(rng.normal(0, 7)), room=1.0)
        for x, y in [bare[k] for k in rng.permutation(len(bare))]:
            if x0 <= x <= x1 and y0 <= y <= y1:
                continue
            number, kind = int(self.island[x, y]), self.kinds[int(self.island[x, y])]
            for _ in range(12):
                q = (np.array((x, y)) + rng.uniform(0.2, 0.8, 2)) * CELL
                turn = self.along(q) + rng.normal(0, 12)
                if kind == "pond" or rng.random() < 0.3:
                    # TWO PIECES OF DRY WALL IN ONE LINE, end to end, the second fallen: what is left of a wall that ran here.
                    next_ = set_down(q[0], q[1], turn, np.array((4.4, 0.0)))
                    if self.free(set_down(q[0], q[1], turn, RUN), number) and self.free(set_down(next_[0], next_[1], turn, RUN), number):
                        for name, at in ((WALLS[0], q), (WALLS[1], next_)):
                            self.put(name, at, turn, room=0.3)
                            self.take(set_down(at[0], at[1], turn, RUN), True)
                        break
                elif self.may(HEDGES[int(rng.integers(2))], q, turn, number, room=2.0):
                    break
            else:
                self.put(HEDGES[int(rng.integers(2))], (np.array((x, y)) + 0.5) * CELL, float(self.along((np.array((x, y)) + 0.5) * CELL)), room=1.0)

    def crowded(self, p):
        """Whether a grown tree here would stand in a view from an open place that holds `MOST_IN_VIEW` grown trees already."""
        players = (np.argwhere(self.kept) + 0.5) * CELL
        if not len(players):
            return False
        seen = near_picture(players, np.array([tree[:2] for tree in self.trees if tree[3] >= TREES] + [tuple(p)]))
        return bool((seen[:, -1] & (seen.sum(1) > MOST_IN_VIEW)).any())

    def grown(self, p):
        """A grown dead tree at `p`, of the make this floor has the fewest of."""
        often = collections.Counter(tree[3] for tree in self.trees)
        makes = [k for k in range(TREES, 2 * TREES) if often[k] == min(often[j] for j in range(TREES, 2 * TREES))]
        self.trees.append((float(p[0]), float(p[1]), float(self.rng.uniform(*GROWN_TREE)), makes[int(self.rng.integers(len(makes)))]))
        self.take(p + inside_of(-0.8, 0.8, -0.8, 0.8, 0.4), True)

    def trees_in(self):
        """GROWN TREES IN THE VILLAGE: two to four in the churchyard, among the old rows; one behind a house in three, never between
        the camera and a scene: dead and grey, their long shadows fall toward the camera over the roofs and the graves, onto the
        ground where people walk."""
        rng = self.rng
        x0, x1, y0, y1 = self.church
        old = self.places[np.isin(self.fine_block, [n for n, kind in self.kinds.items() if kind in ("old", "chapel")]) & (self.near >= 1.5) & ~self.taken]
        rng.shuffle(old)
        stand = []
        for p in old[:400]:
            if len(stand) < int(rng.integers(CHURCH_TREES[0], CHURCH_TREES[1] + 1)) and all(np.hypot(*(p - q)) >= GROWN_APART + 3 for q in stand) and not self.crowded(p) \
                    and x0 * CELL + 3 < p[0] < (x1 + 1) * CELL - 3 and y0 * CELL + 3 < p[1] < (y1 + 1) * CELL - 3:
                stand.append(p)
                self.grown(p)
        for house in self.houses:
            if house.edge or rng.random() < 0.8:
                continue
            wide, long = FORMS[house.form][:2]
            for _ in range(6):
                p = set_down(house.x, house.y, house.turn, np.array((rng.uniform(-long / 2, long / 2), wide / 2 + rng.uniform(1.6, BACK - 0.6))))
                if self.free(p + inside_of(-0.6, 0.6, -0.6, 0.6, 0.4), int(self.island[self.cell((house.x, house.y))])) and not self.crowded(p):
                    self.grown(p)
                    break

    def edge_houses(self):
        """HOUSES AT THE EDGE, outside the walked ground, at the village's far side and its flanks: door to the village, the land behind
        them. They are no islands; they close the village as the houses at its wall do in the owner's first picture. None stands at the
        near side, where its roof would hide the walked ground."""
        rng = self.rng
        low, high = AT_EDGE
        last, apart, burnt, closes, row = None, 0.0, False, WALLS[0], int(rng.integers(EDGE_ROW[0], EDGE_ROW[1] + 1))
        for p in self.band(0, low + 0.5, low + 1.5):
            to = self.to_way[self.fine(p)]
            if to[0] > 0.25 or len(self.houses) >= MOST_HOUSES:
                continue
            if last is not None and np.linalg.norm(p - last) < apart:
                # A GAP between two houses is closed by a fence, a hedge or a dry wall.
                if apart >= 20 and 7 < np.linalg.norm(p - last) < apart - 7 and rng.random() < 0.7 and self.free(p + inside_of(-2.2, 2.2, -2.2, 2.2, 1.0), 0):
                    self.put(closes, set_down(p[0], p[1], self.facing(p), np.array((0.0, 1.5))), self.facing(p) + rng.normal(0, 7), room=2.0)
                continue
            if last is not None and not burnt and rng.random() < 0.12:
                # ONE HAS BURNT DOWN: its footing, charred posts, and what fell in.
                at, turn = set_down(p[0], p[1], self.facing(p), np.array((0.0, 5.0))), self.facing(p) + rng.uniform(-15, 15)
                if self.free(set_down(at[0], at[1], turn, inside_of(-5.5, 5.5, -4.0, 4.0, 1.0)), 0):
                    # ... with the soot round it and the buckets of those who came too late: a scene, whole.
                    self.lay(self.variant("burnt", "edge", at), at[0], at[1], turn, bool(rng.integers(2)), ground=True)
                    self.take(set_down(at[0], at[1], turn, inside_of(-5.5, 5.5, -4.0, 4.0, 0.5)), True)
                    last, apart, burnt = p, 14.0, True
                    continue
            forms = list(FORMS)
            rng.shuffle(forms)
            # NOT A ROW OF EQUAL BOXES: each turned its own way, two close together now and then, a wide gap now and then.
            turn = self.facing(p) + rng.uniform(-24, 24)
            for form in forms:
                middle = set_down(p[0], p[1], turn, np.array((0.0, FORMS[form][0] / 2 + rng.uniform(0.0, high - low))))
                used = {(h.form, h.make) for h in self.houses if np.hypot(h.x - middle[0], h.y - middle[1]) < SAME_HOUSE_APART}
                makes = [k for k in MAKES if (form, k) not in used]
                house = House(float(middle[0]), float(middle[1]), float(turn), form, makes[int(rng.integers(len(makes)))] if makes else 0, False, True)
                body = set_down(house.x, house.y, turn, inside_of(*house_box(house, 0.6), 0.8))
                if not makes or not self.free(body, 0) or self.near[self.fine(body)].min() < low or any(self.walked[c] for c in hidden(roof_points(house)) if 0 <= c[0] < CELLS and 0 <= c[1] < CELLS):
                    continue
                self.houses.append(house)
                row -= 1
                last, apart = p, float(rng.choice(EDGE_APART) if row else rng.uniform(*EDGE_GAP))
                row = row or int(rng.integers(EDGE_ROW[0], EDGE_ROW[1] + 1))
                closes = (WALLS + WALLS + HEDGES + FENCES[:1])[int(rng.integers(7))]
                break

    def light_one(self):
        """The one lit window: a house with a chimney, as near to the road as there is one."""
        may = [h for h in self.houses if h.form == "chimney"]
        if self.lit and may:
            house = min(may, key=lambda h: float(np.min(np.linalg.norm(self.road - (h.x, h.y), axis=1))))
            house.make, house.lit = LIT_MAKE, True

    # the edge of the village -----------------------------------------------------------------------------------------------------------

    def edge(self):
        """Round the open ground, along its smoothed edge: the dry wall with its gaps, thorn, a fence. No graves: those lie in the
        churchyard."""
        rng = self.rng

        def what(p):
            # WHAT RUNS along the edge changes every 20 to 30 m: 0 to 3 a fence, 4 to 7 the dry wall, 8 and 9 thorn.
            return int((0.5 + 0.5 * np.clip(1.15 * noise(p, 24, self.twist + 11), -1, 1)) * 9.99)

        last = None
        for p in self.spaced(self.band(0, 0.4, 1.2), 4.4):
            kind = what(p)
            turn = next((a for a in (self.along(p) + rng.normal(0, 3), round(self.along(p) / 90) * 90.0) if self.clear(set_down(p[0], p[1], a, RUN))), None)
            if kind > 7 or turn is None or rng.random() < 0.12:
                continue
            name = FENCES[int(rng.integers(3))] if kind <= 3 else WALLS[int(rng.integers(2))]
            if name == last:
                name = FENCES[(FENCES.index(name) + 1) % 3] if kind <= 3 else WALLS[1 - WALLS.index(name)]
            last = name
            self.put(name, p, turn, room=0.3)
            self.take(set_down(p[0], p[1], turn, RUN), True)
        for p in self.spaced(self.band(0, 2.6, 3.4), 6.2):
            if what(p) >= 8 and self.free(p + inside_of(-2.2, 2.2, -2.2, 2.2, 0.8)):
                self.put(HEDGES[int(rng.integers(2))], p, self.along(p), room=2.2)
        # NO PIECE OF DRY WALL STANDS ALONE, here or on an island: one that has no other within a piece's length and a half is a
        # piece of fence instead.
        walls = [thing for thing in self.things if thing.name in WALLS + CHURCH_WALLS]
        at = np.array([(thing.x, thing.y) for thing in walls])
        apart = np.linalg.norm(at[:, None] - at[None], axis=2) + 1e9 * np.eye(len(at))
        for thing, near in zip(walls, apart.min(1), strict=True):
            if near > WALL_NEXT and thing.name in WALLS and thing.scene < 0:
                thing.name = FENCES[int(rng.integers(3))]
                self.take(p + inside_of(-1.2, 1.2, -1.2, 1.2, 0.6), True)

    def green(self):
        """ON THE GREEN, where a view would hold nothing built or grown and no place for a fight is kept open: an old tree, far from
        the next, off the ways; `GREEN_TREES` at the most."""
        players, good = built_views(self.draft())
        yards = np.zeros((CELLS, CELLS), bool)
        for x0, x1, y0, y1 in self.yard_list:
            yards[x0:x1, y0:y1] = True
        bare = players[~good & ~grown(yards, 1)[tuple((players // CELL).astype(int).T)]]
        ways = np.vstack([line for _, line in self.ways] + [self.road, *self.tracks])
        set_ = 0
        while len(bare) and set_ < GREEN_TREES:
            # ... where the most such views lie round it.
            p = bare[(np.abs(bare[:, None] - bare[None]).max(-1) <= 2 * CELL).sum(1).argmax()]
            for q in p + self.rng.uniform(-1.5, 1.5, (6, 2)):
                if np.linalg.norm(ways - q, axis=1).min() >= 2.0 and all(np.hypot(o.x - q[0], o.y - q[1]) >= SCENES_APART for o in self.obstacles) and self.lone_tree(np.round(q)):
                    set_ += 1
                    break
            bare = bare[np.abs(bare - p).max(1) > 3 * CELL]

    def trees_outside(self):
        """BEHIND THE RIM a belt of grown dead trees, two to three deep, as many as stand `BELT_APART` from one another between the rim
        and the brink: the floor's edge is never seen as a line, and the mist takes over behind them. Beside one in three a thin one
        or two as undergrowth; and in the wood, where the outline has one, the thin ones thick."""
        rng = self.rng
        out = away_from(np.repeat(np.repeat(self.inside, FINE, 0), FINE, 1), 40)
        ring = self.places[(out >= BEHIND_RIM[0]) & (out <= BEHIND_RIM[1]) & ~self.taken]
        rng.shuffle(ring)
        stand = [np.array(tree[:2]) for tree in self.trees if tree[3] >= TREES]
        for p in ring[:9000]:
            if len(stand) >= GROWN[1]:
                break
            if (not stand or np.hypot(*(np.array(stand) - p).T).min() >= BELT_APART) and self.free(p + inside_of(-1.5, 1.5, -1.5, 1.5, 0.75)) and not self.crowded(p):
                stand.append(p)
                self.grown(p)
                for _ in range(int(rng.choice((0, 0, 0, 0, 1, 2)))):
                    q = p + rng.uniform(2.0, 4.5) * np.array((np.cos(a := rng.uniform(0, 6.28)), np.sin(a)))
                    if out[self.fine(q)] >= BEHIND_RIM[0] and self.free(q + inside_of(-0.8, 0.8, -0.8, 0.8, 0.4)):
                        self.trees.append((float(q[0]), float(q[1]), float(rng.uniform(0.35, UNDERGROWTH)), int(rng.integers(TREES))))
                        self.take(q + inside_of(-0.6, 0.6, -0.6, 0.6, 0.3), True)
        if self.name != "wood":
            return
        for x in np.arange(6.0, CELLS * CELL - 6, 7.0):
            for y in np.arange(6.0, CELLS * CELL - 6, 7.0):
                p = np.array((x, y)) + rng.uniform(-3.2, 3.2, 2)
                far, size = self.near[self.fine(p)], float(rng.uniform(0.5, 1.15))
                if self.fine_block[self.fine(p)] or far < 2.5 or far > 70 or in_wood(self.mirror, MIDDLE + (p - MIDDLE) / self.scale) <= -0.35 or rng.random() > 0.9 or not self.free(p + inside_of(-1.5, 1.5, -1.5, 1.5, 0.75)):
                    continue
                self.trees.append((float(p[0]), float(p[1]), size, int(rng.integers(TREES))))
                self.take(p + inside_of(-1.0, 1.0, -1.0, 1.0, 0.5), True)

    # the road, and what one goes round -------------------------------------------------------------------------------------------------

    def walk(self, start, end):
        """The shortest walk over the cells from one to another, through the middle of the open ground: a list of cells."""
        steps = reached(self.cells, start)
        if steps[end] is np.ma.masked:
            return None
        at, path = end, [end]
        while at != start:
            x, y = at
            around = [c for c in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)) if 0 <= c[0] < CELLS and 0 <= c[1] < CELLS and steps[c] is not np.ma.masked]
            at = min(around, key=lambda c: (steps[c], -self.soft[self.fine((np.array(c) + 0.5) * CELL)]))
            path.append(at)
        return path[::-1]

    def line(self, cells, first=None, last=None):
        """A walk as a soft line with a point every metre."""
        line = (np.array(cells) + 0.5) * CELL
        if first is not None:
            line[0] = first
        if last is not None:
            line[-1] = last
        for _ in range(6):
            line[1:-1] = 0.25 * line[:-2] + 0.5 * line[1:-1] + 0.25 * line[2:]
        long = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
        each = np.arange(0, long[-1], 1.0)
        line = np.c_[np.interp(each, long, line[:, 0]), np.interp(each, long, line[:, 1])]
        if len(line) > 6:
            # NO LINE RUNS DEAD STRAIGHT: it wanders by up to a metre to its sides, as feet and wheels do, and not at its two ends.
            way = np.gradient(line, axis=0)
            aside = np.c_[-way[:, 1], way[:, 0]] / np.maximum(np.linalg.norm(way, axis=1), 1e-9)[:, None]
            wander = 0.75 * np.sin(each / self.rng.uniform(3.5, 5.5) + self.rng.uniform(0, 6)) + 0.4 * np.sin(each / self.rng.uniform(1.4, 2.2) + self.rng.uniform(0, 6))
            line = line + aside * (wander * np.minimum(1, np.minimum(each, each[-1] - each) / 4))[:, None]
        return line

    def set_road(self):
        """THE ROAD runs through the whole floor: from the gate, the walked cell nearest the city on the side the outline names, past the
        chapel's door, and on to the cell that is farthest from the gate. A SIDE TRACK leaves it for the door of every third house."""
        _, _, across = CHAPELS[self.name]
        walked = np.argwhere(self.walked)
        self.start = tuple(int(v) for v in walked[((walked[:, 0] + 0.5) * CELL + 0.8 * np.abs((walked[:, 1] + 0.5) * CELL - (MIDDLE + across * self.scale * self.mirror))).argmin()])
        # THROUGH THE CHURCHYARD'S GATE, not through the gap in its wall.
        gate = tuple(int(v) for v in self.gate[0])
        first, last = self.walk(self.start, gate), self.walk(gate, self.stairs)
        if first is None or last is None:
            return False
        first = first + last[1:]
        steps = reached(self.cells, self.start)
        end = tuple(int(v) for v in np.unravel_index(steps.argmax(), steps.shape))
        self.road = self.line(first + self.walk(self.stairs, end)[1:])
        on_road = {self.cell(p) for p in self.road}
        # A SIDE TRACK leads into every group of houses and to the makers' yard, and to the door of one house in five.
        doors = [np.array(g[:2]) for g in self.groups] + [np.array((thing.x, thing.y)) for thing in self.things if thing.name in SHEDS]
        doors += [set_down(house.x, house.y, house.turn, np.array((0.0, -FORMS[house.form][0] / 2 - 0.4))) for house in self.houses[::5]]
        # ... to the nearest cell of the road or of a track that is laid already, and no farther than where it first meets one. A
        # house's own track crosses no other and runs beside none: their ruts would meet in corners.
        net, lines, groups = set(on_road), [self.road], len(self.groups) + sum(thing.name in SHEDS for thing in self.things)
        for number, door in enumerate(doors):
            before = walked[np.linalg.norm((walked + 0.5) * CELL - door, axis=1).argmin()]
            if number < groups:
                door = (before + 0.5) * CELL
            to = min(net, key=lambda c: abs(c[0] - before[0]) + abs(c[1] - before[1]))
            cells = self.walk(tuple(int(v) for v in before), to)
            if not cells:
                continue
            cells = cells[: next(k for k, c in enumerate(cells) if c in net) + 1]
            if 2 <= len(cells) <= (TRACK_CELLS[1] if number < groups else TRACK_CELLS[0]) and (number < groups or not any(max(abs(c[0] - o[0]), abs(c[1] - o[1])) <= 1 for c in cells[:-2] for o in net - on_road)):
                every = np.vstack(lines)
                self.tracks.append(self.line(cells, first=door, last=every[np.linalg.norm(every - (np.array(cells[-1]) + 0.5) * CELL, axis=1).argmin()]))
                net |= set(cells)
                lines.append(self.tracks[-1])
        return True

    def stands(self, box, p, turn, at_road=False, small=False):
        """Whether a box set down on the walked ground leaves `FREE_BESIDE` metres free along one of its sides at least, touches no
        island, and stands off the road, off the tracks and out of the places kept for a fight. `at_road`: it is a cart that stuck on the
        road, and stands half on it. `small`: it may stand at the rim of a place kept for a fight."""
        new = Obstacle(float(p[0]), float(p[1]), float(turn), box, "")
        round_ = round_box(new)
        index = self.fine(round_)
        if self.room[index].min() < OFF_ISLAND + 1.0 or (self.taken_ground[index].any() and not at_road) or self.thin[self.cell(round_)].any():
            return False
        if self.kept[self.cell(round_)].any() and not (small and at_rim(new, self.yard_list, self.obstacles)):
            return False
        # ... and takes from no other the side on which that one is passed.
        beside = [o for o in self.obstacles if np.hypot(o.x - p[0], o.y - p[1]) < 12]
        return free_side(self.fine_walked, new, self.obstacles) and all(free_side(self.fine_walked, o, self.obstacles + [new]) for o in beside)

    def scene_on_ground(self, kind, p, turn, at_road=False, small=False):
        """A scene on the walked ground, whole, as ONE thing to go round: a cart, a well, the gallows. Whether it was set down.
        `small`: only one that may stand at the rim of a place for a fight."""
        if any(np.hypot(o.x - p[0], o.y - p[1]) < (SAME_SCENE_APART if o.what == kind else SCENES_APART) for o in self.obstacles):
            return False
        scene = self.variant(kind, "road" if at_road else "ground", p, small)
        if scene is None:
            return False
        mirror = bool(self.rng.integers(2))
        box = (-scene.solid[1], -scene.solid[0], scene.solid[2]) if mirror else scene.solid
        new = Obstacle(float(p[0]), float(p[1]), float(turn), box, kind)
        # BETWEEN TWO SCENES one walks: their boxes keep `FREE_BESIDE` metres from each other.
        if not self.stands(box, p, turn, at_road, is_small(scene)) or any(between(new, o) < FREE_BESIDE for o in self.obstacles if np.hypot(o.x - p[0], o.y - p[1]) < 14):
            return False
        self.obstacles.append(new)
        self.taken_ground[self.fine(set_down(p[0], p[1], turn, inside_of(*vs.box_of(scene, mirror), 0.5)))] = True
        self.lay(scene, p[0], p[1], turn, mirror, ground=True)
        return True

    def lone_tree(self, p):
        """A LONE TREE at `p`, which belongs to no scene: a grown dead one, where the net of its shadow falls on walked ground. Whether
        it was set down."""
        turn = float(self.rng.uniform(0, 360))
        if not self.walked[self.cell(p + 0.9 * CROWN[0] * SHADOW)] or self.crowded(p) or not self.stands(ROUND, p, turn):
            return False
        # ... and never in the middle of a place kept open for a fight.
        if any(x0 * CELL + RIM - 1 < p[0] < x1 * CELL - RIM + 1 and y0 * CELL + RIM - 1 < p[1] < y1 * CELL - RIM + 1 for x0, x1, y0, y1 in self.yard_list):
            return False
        self.obstacles.append(Obstacle(float(p[0]), float(p[1]), turn, ROUND, "tree"))
        self.taken_ground[self.fine(set_down(p[0], p[1], turn, inside_of(ROUND[0], ROUND[1], -ROUND[2], ROUND[2], 0.5)))] = True
        self.grown(p)
        return True

    def rounds(self):
        """ON THE WALKED GROUND, as things one goes round: carts that stuck at the road, the wells, the gallows, each a scene and whole;
        then where people would have done that, a scene; then a few lone trees, far from each other."""
        rng = self.rng
        self.taken_ground = np.zeros_like(self.taken)
        for line, wide in [(self.road, 3.0)] + [(t, 2.0) for t in self.tracks]:
            self.taken_ground[self.fine((line[:, None] + inside_of(-wide, wide, -wide, wide, 1.0)[None]).reshape(-1, 2))] = True
        for cell in (self.start, self.stairs):
            self.taken_ground[self.fine((np.array(cell) + 0.5) * CELL + inside_of(-4, 4, -4, 4, 1.0))] = True
        self.fine_walked = np.repeat(np.repeat(self.walked, FINE, 0), FINE, 1)
        self.thin = narrow(self.cells)  # nothing to go round stands in a lane of 4 m
        # A CART stands along the road or a track, one wheel in its ruts, its shafts the way it was going.
        carts = 0
        for line in [self.road] + self.tracks:
            for k in rng.permutation(np.arange(4, len(line) - 4)) if len(line) > 12 else ():
                if carts == CARTS_MADE:
                    break
                way = line[k + 1] - line[k - 1]
                way = way / max(np.linalg.norm(way), 1e-9)
                side = rng.choice((-1, 1)) * np.array((-way[1], way[0]))
                turn = float(np.degrees(np.arctan2(way[0], way[1])) + (180 if rng.random() < 0.5 else 0) + rng.normal(0, 9))
                carts += self.scene_on_ground("cart", line[k] + rng.uniform(2.3, 3.1) * side, turn, True)
        # WHERE PEOPLE WOULD HAVE DONE THAT (step B7): a scene stands near a place that gives it its reason, so many there at the most,
        # and never in the churchyard, whose ways stay free.
        x0, x1, y0, y1 = self.church
        spots = self.places[self.room >= OFF_ISLAND + 2.0][::3]
        at = (spots // CELL).astype(int)
        spots = spots[~((at[:, 0] >= x0) & (at[:, 0] <= x1) & (at[:, 1] >= y0) & (at[:, 1] <= y1))]

        def near(anchor, low, high, kinds, most):
            far = np.hypot(spots[:, 0] - anchor[0], spots[:, 1] - anchor[1])
            there = spots[(far >= low) & (far <= high)]
            rng.shuffle(there)
            done = 0
            for p in np.round(there[:50]):
                if done == most or len(self.scenes) >= SCENES_A_FLOOR[1]:
                    break
                turn = float(rng.normal(0, 16) + (180 if rng.random() < 0.5 else 0))
                done += any(self.scene_on_ground(kinds[k], p, turn) for k in rng.permutation(len(kinds)))
            return done

        # A WELL in the middle of a group of houses, in two groups; the gallows where the ground is widest.
        for x, y, _, _ in self.groups[:WELLS_MADE]:
            near((x, y), 0.0, 10.0, ("well",), 1)
        places = self.places[self.room >= OFF_ISLAND + 3.5]
        rng.shuffle(places)
        for p in np.round(places[:300]):
            if self.scene_on_ground("gallows", p, float(rng.uniform(-30, 30))):
                break
        # AT THE RIM OF A PLACE FOR A FIGHT, on one or two of its four sides, a small scene: along the side, wholly in the place's outer 4 m.
        def open_scene(p, turn, small=False):
            return any(self.scene_on_ground(str(kind), p, turn, small=small) for kind in rng.choice(IN_THE_OPEN, len(IN_THE_OPEN), replace=False, p=OPEN_FIRST))

        for x0_, x1_, y0_, y1_ in self.yard_list:
            low, high = np.array((x0_, y0_)) * CELL, np.array((x1_, y1_)) * CELL
            sides = [((low[0] + RIM / 2, None), 0.0), ((high[0] - RIM / 2, None), 0.0), ((None, low[1] + RIM / 2), 90.0), ((None, high[1] - RIM / 2), 90.0)]
            for k in rng.permutation(4)[: int(rng.integers(1, RIM_SCENES + 1))]:
                (x, y), quarter = sides[k]
                for _ in range(4):
                    p = np.array((rng.uniform(low[0] + 4.5, high[0] - 4.5) if x is None else x, rng.uniform(low[1] + 4.5, high[1] - 4.5) if y is None else y))
                    if open_scene(np.round(p), quarter + float(rng.normal(0, 4)) + (180 if rng.random() < 0.5 else 0), True):
                        break
        # THE MAKERS' YARD is one place with much in it: trestles, planks and waiting coffins round its shed.
        for thing in [thing for thing in self.things if thing.name in SHEDS]:
            near((thing.x, thing.y), 4.0, 16.0, ("yard", "cart"), 4)
        # BEFORE THE CHURCHYARD'S GATE the coffins that waited; at the fresh graves the bones that came out of the old ones.
        if self.gate:
            near((np.array(self.gate).mean(0) + 0.5) * CELL + 8.0 * self.door_way, 0.0, 12.0, ("cart",), 2)
        for number, kind in self.kinds.items():
            if kind == "fresh":
                near((np.argwhere(self.island == number).mean(0) + 0.5) * CELL, 6.0, 18.0, ("bones",), 2)
        # IN EVERY GROUP OF HOUSES what the houses held, carried out into the yard; and two or three single graves at a house.
        for x, y, _, _ in self.groups:
            near((x, y), 0.0, 16.0, ("table", "cart"), 3)
        single = 0
        for house in [self.houses[k] for k in rng.permutation(len(self.houses))]:
            if single < 3 and not house.edge:
                single += near((house.x, house.y), 7.0, 14.0, ("graves",), 1)
        # A FLOOR HAS 55 SCENES at the least: what is still missing stands at the groups and at the makers' yard.
        least = int(rng.integers(SCENES_A_FLOOR[0] + 2, SCENES_A_FLOOR[0] + 12))
        for _ in range(40):
            if len(self.scenes) >= least:
                break
            house = self.houses[int(rng.integers(len(self.houses)))]
            near((house.x, house.y), 6.0, 16.0, ("table", "cart", "yard") if not house.edge else ("cart", "graves", "bones"), 1)
        # LONE TREES: one in a group's yard and a few along the road.
        lone = 0
        for x, y, _, _ in self.groups:
            there = spots[np.hypot(spots[:, 0] - x, spots[:, 1] - y) < 9.0]
            rng.shuffle(there)
            lone += any(self.lone_tree(p) for p in np.round(there[:30]) if all(np.hypot(o.x - p[0], o.y - p[1]) >= SCENES_APART for o in self.obstacles))
        far = np.min(np.linalg.norm(spots[:, None] - self.road[None, ::4], axis=-1), axis=1)
        there = spots[(far > 4.0) & (far < 9.0)]
        rng.shuffle(there)
        for p in np.round(there[:400]):
            if lone < ROAD_TREES and all(np.hypot(o.x - p[0], o.y - p[1]) >= 3 * SCENES_APART for o in self.obstacles if o.what == "tree") and all(np.hypot(o.x - p[0], o.y - p[1]) >= SCENES_APART for o in self.obstacles):
                lone += self.lone_tree(p)

    def set_ways(self):
        """BETWEEN THE SCENES the ground tells how people went: from where each scene opens a way to the road or the track that is nearest,
        with the feet of those who walked it."""
        rng = self.rng
        every = np.vstack([self.road] + self.tracks)

        def way(a, b, bend):
            long = float(np.linalg.norm(b - a))
            s = np.linspace(0, 1, int(long) + 2)[:, None]
            across = np.array((-(b - a)[1], (b - a)[0])) / max(long, 1e-9)
            return a + s * (b - a) + across * (bend * np.sin(np.pi * s) + 0.4 * np.sin(rng.uniform(5, 9) * s + rng.uniform(0, 6)) * np.sin(np.pi * s))

        for (name, *_), mouth in zip(self.scenes, self.mouths, strict=True):
            to = every[np.linalg.norm(every - mouth, axis=1).argmin()]
            if vs.BY_NAME[name].kind in WORK and 3.0 < np.linalg.norm(to - mouth) < 45.0:
                self.ways.append(("feet", way(mouth, to, rng.uniform(0.8, 2.2) * rng.choice((-1, 1)))))
        # WHAT LIES ON A WAY: bare feet. On walked ground only, and in nothing one goes round.
        def on_way(p):
            return self.walked[self.cell(p)] and not any(in_box(o, p, 0.6) for o in self.obstacles)

        def feet(p, ahead):
            self.things.append(Thing(PRINTS[int(rng.integers(len(PRINTS)))], float(p[0]), float(p[1]), float(np.degrees(np.arctan2(ahead[0], ahead[1])) + rng.normal(0, 6)), "flat"))

        for _, line in [("feet", self.road)] + [("feet", track) for track in self.tracks] + self.ways:
            for k in np.arange(int(rng.integers(2, 5)), len(line) - 2, PRINTS_EVERY).astype(int):
                ahead = line[k + 1] - line[k - 1]
                p = line[k] + rng.uniform(-1.2, 1.2) * np.array((-ahead[1], ahead[0])) / max(np.linalg.norm(ahead), 1e-9)
                if on_way(p) and rng.random() < 0.8:
                    feet(p, ahead)

    def candles(self):
        """Grave candles burn on the ground at the gate and at the stairs: the two lights by which a floor is read from above."""
        for cell, aside in ((self.start, 1.3), (self.stairs, -1.3)):
            p = (np.array(cell) + 0.5) * CELL + (0.6, aside)
            self.things.append(Thing("candles", float(p[0]), float(p[1]), float(self.rng.uniform(0, 360)), "flat"))

    # the rule of the picture -----------------------------------------------------------------------------------------------------------

    def draft(self):
        return Plan(self.seed, self.floor, self.name, self.cells, self.island, self.start, self.stairs, self.road, self.houses, self.things, self.chapel, self.mound,
                    self.graves, self.trees, self.yard_list, self.pond, self.far, self.mirror, self.twist, 0, self.scale, self.kinds, self.obstacles, self.tracks,
                    self.scenes, self.marks, self.ways, self.church, self.gate, [(x, y, court) for x, y, court, _ in self.groups])

    def plan(self):
        if not self.lay_out():
            return None
        self.measure()
        self.island_scenes()
        self.chapel_things()
        self.church_wall()
        self.sheds()
        self.pond_things()
        if not self.set_road():
            return None
        self.edge_houses()
        self.lots()
        self.trees_in()
        self.furnish()
        self.light_one()
        self.rounds()
        self.candles()
        self.set_ways()
        self.edge()
        self.green()
        self.trees_outside()
        return self.draft()


# the rules ----------------------------------------------------------------------------------------------------------------------------


def closed(cells):
    """An island's cells with every notch filled that would leave a walked cell outside a square of 2 x 2, or pinch a corner shut."""
    cells = set(cells)
    for _ in range(8):
        low = np.min(list(cells), 0) - 3
        part = np.full(tuple(np.max(list(cells), 0) - low + 4), GROUND)
        for x, y in cells:
            part[x - low[0], y - low[1]] = GARDEN
        walked = part == GROUND
        a, b, c, d = walked[:-1, :-1], walked[1:, 1:], walked[1:, :-1], walked[:-1, 1:]
        more = [tuple(v) for v in np.argwhere(narrow(part))] + [tuple(v) for v in np.argwhere(a & b & ~c & ~d)] + [(x + 1, y) for x, y in np.argwhere(~a & ~b & c & d)]
        if not more:
            break
        cells |= {(int(x + low[0]), int(y + low[1])) for x, y in more}
    return cells


def house_cells(house):
    """The cells of a house's island: where it stands, what its roof hides from the camera, and `BACK` metres behind its far wall."""
    box = house_box(house, 0.3)
    cells = cells_of(set_down(house.x, house.y, house.turn, np.vstack((inside_of(*box, 0.7), outline(*box, 0.7)))))
    cells |= hidden(roof_points(house))
    return closed(cells | cells_of(behind(house)) | cells_of(before(house)))


def behind(house):
    """The places behind a house's far wall that belong to its island: `BACK` metres deep, along all its length but the corners."""
    wide, long = FORMS[house.form][:2]
    return set_down(house.x, house.y, house.turn, inside_of(-long / 2 + 0.6, long / 2 - 0.6, wide / 2 + 0.5, wide / 2 + BACK, 0.7))


def before(house):
    """The places before a house's door wall that belong to its island: `FRONT` metres deep, where the scene before the house stands."""
    wide, long = FORMS[house.form][:2]
    return set_down(house.x, house.y, house.turn, inside_of(-long / 2 + 0.4, long / 2 - 0.4, -wide / 2 - FRONT, -wide / 2 - 0.5, 0.7))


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


def one_piece(walked):
    """Whether the walked ground is one piece when its lanes of one cell are left out."""
    wide = walked & ~narrow(np.where(walked, GROUND, GARDEN))
    if not wide.any():
        return False
    reach = np.zeros_like(wide)
    reach[tuple(np.argwhere(wide)[0])] = True
    while True:
        more = reach.copy()
        more[1:] |= reach[:-1]
        more[:-1] |= reach[1:]
        more[:, 1:] |= reach[:, :-1]
        more[:, :-1] |= reach[:, 1:]
        more &= wide
        if (more == reach).all():
            return bool((reach == wide).all())
        reach = more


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


# the rule of the picture --------------------------------------------------------------------------------------------------------------

#: The grid the picture's share is read from: a place every half metre
HALF = 0.5


def standing(plan):
    """Everything of a floor that stands, as places in metres with a height and how solid it is; and what is a hole or a thin crown, as
    places that count as they lie. Two lists."""
    high, level = [], []
    for house in plan.houses:
        wide, long, walls, roof = FORMS[house.form]
        high.append((set_down(house.x, house.y, house.turn, inside_of(*house_box(house, 0.4), HALF)), walls + 0.7 * roof, 1.0))
    x0, x1, half = CHAPEL_BOX
    high.append((set_down(*plan.chapel, inside_of(x0 + SPIRE_LONG, x1, -half, half, HALF)), CHAPEL_HIGH - 3.0 + plan.mound, 1.0))
    high.append((set_down(*plan.chapel, inside_of(x0, x0 + SPIRE_LONG, -half, half, HALF)), SPIRE_HIGH - 6.0 + plan.mound, 1.0))
    for thing in plan.things:
        if thing.name in SHEDS:
            long, behind, before, tall = SHEDS[thing.name]
            high.append((set_down(thing.x, thing.y, thing.turn, inside_of(-long / 2, long / 2, -before, behind, HALF)), tall, 0.45))
        elif thing.kind != "flat" and thing.name.split("_")[0] in STANDS:
            a0, a1, b0, b1, tall, solid = STANDS[thing.name.split("_")[0]]
            high.append((set_down(thing.x, thing.y, thing.turn, inside_of(a0, a1, b0, b1, 0.3)), tall + thing.up, solid))
    for x, y, opened, *_ in plan.graves:
        stone = np.array((x, y)) + (STONE if opened else 0)
        high.append((stone + inside_of(-0.15, 0.15, -0.4, 0.4, 0.25), 1.0, 1.0))
        if opened:
            level.append(((x, y) + inside_of(-1.6, 0.7, -0.55, 0.55, 0.25), 1.0))
    ring = inside_of(-CROWN[1], CROWN[1], -CROWN[1], CROWN[1], HALF)
    ring = ring[np.linalg.norm(ring, axis=1) < CROWN[1]]
    for x, y, size, _ in plan.trees:
        p = np.array((x, y))
        high.append((p + inside_of(-0.3, 0.3, -0.3, 0.3, 0.3), 2.5 * size, 1.0))
        level.append((p + (BEHIND * CROWN[0] * size, 0) + size * ring, CROWN[2]))
        level.append((p + CROWN[0] * size * SHADOW + size * ring, CROWN[3]))
    return high, level


def family(name):
    """What a stranger would call a piece: `grave_stone_3_1` is a grave stone, `house_barn_2` a house."""
    return "house" if name.startswith("house") else "coffin" if name.startswith("coffin") else "fence" if name.startswith("fence") else name.rstrip("0123456789_")


def spots_of(name, x, y, turn, mirror):
    """The places of what a scene that was set down is made of, its things and its graves, in metres."""
    scene = vs.BY_NAME[name]
    own = [(a, b) for _, a, b, *_ in vs.things_of(scene, mirror)] + [(a, b) for a, b, _ in vs.graves_of(scene, mirror)]
    return set_down(x, y, turn, np.array(own, float))


def scene_spots(plan):
    """For every scene that was set down: the places of what it is made of."""
    return [spots_of(*scene) for scene in plan.scenes]


def holds(players, spots):
    """For each player's place: whether the camera's picture holds A GOOD PART of the scene made of these: half of it, or six things."""
    inside = in_picture(players, spots).sum(1)
    return (inside >= GOOD_PART * len(spots)) | (inside >= GOOD_THINGS)


def scene_views(plan):
    """THE RULE OF THE PICTURE. For every walked cell, the player in its middle: whether the camera's picture holds A GOOD PART OF A
    SCENE, half of what one is made of or six of its things. Returns the players' places and that."""
    players = (np.argwhere(plan.walked) + 0.5) * CELL
    good = np.zeros(len(players), bool)
    for spots in scene_spots(plan):
        good |= holds(players, spots)
    return players, good


def near_picture(players, places, more=4.0):
    """Which places lie in the camera's picture of each player's place or within `more` metres round it: (players, places)."""
    before, beyond, near, far = PICTURE
    up = places[None, :, 0] - players[:, None, 0]
    across = np.abs(places[None, :, 1] - players[:, None, 1])
    return (up >= -before - more) & (up <= beyond + more) & (across <= far + more)


def built(plan):
    """The places of what is BUILT OR GROWN on a floor: the corners and the middle of every house and of the chapel, everything
    that stands (a piece of wall, fence or hedge, a shed, a cart, a well, what stands in a scene), every gravestone, every grown
    tree, the road and its tracks metre by metre, and the cells of the churchyard and of the fresh graves at its wall."""
    out = [np.array([(h.x, h.y) for h in plan.houses]), plan.road] + list(plan.tracks)
    for h in plan.houses:
        wide, long = FORMS[h.form][:2]
        out.append(set_down(h.x, h.y, h.turn, np.array([(a * long / 2, b * wide / 2) for a in (-1, 1) for b in (-1, 1)])))
    out.append(np.array([(thing.x, thing.y) for thing in plan.things if thing.kind != "flat"] + [g[:2] for g in plan.graves] + [plan.chapel[:2]]))
    out.append(np.array([tree[:2] for tree in plan.trees if tree[3] >= TREES] + [plan.chapel[:2]]))
    out.append((np.argwhere(np.isin(plan.block, [n for n, kind in plan.kinds.items() if kind in (*CHURCHYARD, "fresh")])) + 0.5) * CELL)
    return np.vstack(out)


def built_views(plan):
    """THE RULE OF THE PICTURE (step B7). For every walked cell, the player in its middle: whether the camera's picture holds
    SOMETHING BUILT OR GROWN: a house, a wall, a fence, a hedge, a grown tree, the churchyard, the road, a yard, a cart or a
    scene. Returns the players' places and that."""
    players, good = scene_views(plan)
    return players, good | in_picture(players, built(plan)).any(1)


def picture_faults(plan):
    """What is asked of the views and this floor does not give: three of four hold something built or grown. It is told and it names
    its cells; it does not throw a floor away."""
    players, good = built_views(plan)
    if good.mean() >= VIEWS_BUILT:
        return []
    empty = [tuple(int(v) for v in c) for c in (players[~good] // CELL).astype(int)]
    return [f"{100 * good.mean():.0f}% of the walked cells' views hold something built or grown; three of four are asked. Without: {empty[:8]}"]


def bare_cells(plan, deep=False):
    """Cells of an island in which nothing stands: the player would be stopped there by nothing they can see. IN THE CHURCHYARD only
    the cells at walked ground count: nobody comes to the others, and its far corners are grass. `deep` names those too."""
    many = plan.cells.shape[0]
    stood = np.zeros((many, many), bool)
    high, level = standing(plan)
    for places, *_ in high + level[: sum(g[2] for g in plan.graves)]:
        index = np.floor(places / CELL).astype(int)
        index = index[(index >= 0).all(1) & (index < many).all(1)]
        stood[index[:, 0], index[:, 1]] = True
    for thing in plan.things:
        if thing.kind != "flat":
            stood[int(thing.x // CELL), int(thing.y // CELL)] = True
    if plan.pond:
        ring = inside_of(-plan.pond[2], plan.pond[2], -plan.pond[2], plan.pond[2], 1.0)
        index = np.floor((np.array(plan.pond[:2]) + ring[np.linalg.norm(ring, axis=1) < plan.pond[2]]) / CELL).astype(int)
        stood[index[:, 0], index[:, 1]] = True
    stood |= np.isin(plan.cells, (HOUSE, CHAPEL, SHED, HOLLOW))
    for name, x, y, turn, mirror in plan.scenes:
        # A SCENE'S OWN GROUND is furnished as it was composed.
        index = np.floor(set_down(x, y, turn, inside_of(*vs.box_of(vs.BY_NAME[name], mirror), 1.0)) / CELL).astype(int)
        index = index[(index >= 0).all(1) & (index < many).all(1)]
        stood[index[:, 0], index[:, 1]] = True
    if plan.church and not deep:
        x0, x1, y0, y1 = plan.church
        far = ~grown(plan.walked, 1)
        far[:x0], far[x1 + 1 :], far[:, :y0], far[:, y1 + 1 :] = False, False, False, False
        stood |= far
    return [tuple(int(v) for v in c) for c in np.argwhere((plan.block > 0) & ~stood)]


def in_box(obstacle, places, more=0.0):
    """Which places lie in an obstacle's box, grown by `more` metres."""
    own = own_of(obstacle.x, obstacle.y, obstacle.turn, places)
    return (own[..., 0] >= obstacle.box[0] - more) & (own[..., 0] <= obstacle.box[1] + more) & (np.abs(own[..., 1]) <= obstacle.box[2] + more)


def free_side(fine_walked, obstacle, others):
    """Whether one can pass an obstacle: along one of its two sides `FREE_BESIDE` metres are walked ground with nothing else in them."""
    x0, x1, half = obstacle.box
    near = [o for o in others if o is not obstacle and np.hypot(o.x - obstacle.x, o.y - obstacle.y) < 12]
    for side in (-1, 1):
        strip = set_down(obstacle.x, obstacle.y, obstacle.turn, np.array([(a, side * (half + d)) for a in np.arange(x0, x1 + 0.01, 0.5) for d in np.arange(0.5, FREE_BESIDE + 0.01, 0.5)]))
        index = tuple(np.floor(strip).astype(int).T)
        if fine_walked[index].all() and not any(in_box(o, strip).any() for o in near):
            return True
    return False


def round_box(obstacle):
    """Places round an obstacle's box, one every half metre."""
    return set_down(obstacle.x, obstacle.y, obstacle.turn, outline(obstacle.box[0], obstacle.box[1], -obstacle.box[2], obstacle.box[2], 0.5))


def is_small(scene):
    """Whether a scene of the walked ground is small enough to stand at the rim of a place for a fight."""
    return scene.solid[1] - scene.solid[0] <= SMALL_SCENE[0] and scene.solid[2] <= SMALL_SCENE[1]


def in_place(obstacle, yard, inner=0.0):
    """Whether a thing one goes round reaches into a place kept for a fight (its cells from, to up the screen and across), or into the
    part of it that lies `inner` metres and more inside."""
    low, high = np.array((yard[0], yard[2])) * CELL + inner, np.array((yard[1], yard[3])) * CELL - inner
    return bool(((round_box(obstacle) > low) & (round_box(obstacle) < high)).all(1).any())


def at_rim(new, yards, obstacles):
    """Whether a small scene may stand here: it reaches into the inner part of no place kept for a fight, and a place it stands at the
    rim of has not `RIM_SCENES` things at its rim already."""
    return not any(in_place(new, y, RIM) or (in_place(new, y) and sum(in_place(o, y) for o in obstacles) >= RIM_SCENES) for y in yards)


def between(a, b):
    """The metres between two obstacles' boxes."""
    return float(np.min(np.linalg.norm(round_box(a)[:, None] - round_box(b)[None], axis=2)))


def faults(plan):
    """Every rule of `docs/Death_Village_Plan.md` this floor breaks, in words. Empty when it keeps them all."""
    out, cells = [], plan.cells
    many = cells.shape[0]
    inside = lambda c: 0 <= c[0] < many and 0 <= c[1] < many  # noqa: E731
    on_ground = lambda p: cells[int(p[0] // CELL), int(p[1] // CELL)] == GROUND  # noqa: E731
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
    # A LANE of one cell is never the only way: without the lanes the ground is still one piece, and every lane leads on at both ends.
    thin = narrow(cells)
    if thin.any():
        ground_ = np.pad(cells == GROUND, 1)
        blind = thin & ~((ground_[:-2, 1:-1] & ground_[2:, 1:-1]) | (ground_[1:-1, :-2] & ground_[1:-1, 2:]))
        if blind.any():
            out.append(f"{int(blind.sum())} walked cells lie in a lane of 4 m that ends blind")
        wide = np.where(thin, GARDEN, cells)
        first = plan.start if not thin[plan.start] else tuple(int(v) for v in np.argwhere(wide == GROUND)[0])
        if reached(wide, first).count() != ground - int(thin.sum()):
            out.append("a lane of 4 m is the only way to a part of the floor")
        if thin.sum() > MOST_IN_LANES * ground:
            out.append(f"{int(thin.sum())} of {ground} walked cells lie in lanes of 4 m")
    if pinches(cells):
        out.append(f"{pinches(cells)} corners pinch the walked ground shut")
    to_stairs = steps[plan.stairs] if steps[plan.stairs] is not np.ma.masked else -1
    if to_stairs < LEAST_STEPS or to_stairs * 10 < LEAST_TENTHS_OF_LONGEST * steps.max():
        out.append(f"the stairs are {to_stairs} steps from the gate; the longest walk is {steps.max()}")
    # ISLANDS: each can be walked round, and stands 8 m or more from the next.
    round_ = islands(cells)
    for number in range(1, int(plan.block.max()) + 1):
        mine = plan.block == number
        if mine.any() and not round_[mine].all() and plan.kinds.get(number) not in CHURCHYARD:
            out.append(f"the island of the {plan.kinds.get(number)} at cell {tuple(int(v) for v in np.argwhere(mine)[0])} cannot be walked round")
    if not LEAST_HOUSES <= len(plan.houses) <= MOST_HOUSES or sum(not h.edge for h in plan.houses) < LEAST_ISLAND_HOUSES:
        out.append(f"{len(plan.houses)} houses, {sum(not h.edge for h in plan.houses)} of them islands; not {LEAST_HOUSES} to {MOST_HOUSES} with {LEAST_ISLAND_HOUSES} islands at least")
    fine = np.repeat(np.repeat(plan.walked, FINE, 0), FINE, 1)
    for house in plan.houses:
        if not house.edge and abs(house.turn) > TURNED[1] + 0.01 and abs(abs(house.turn) - 90.0) > GABLE_TURNED + 0.01:
            out.append(f"the house at {house.x:.0f}, {house.y:.0f} looks at the camera with neither its door nor its gable")
        if house.edge and plan.block[int(house.x // CELL), int(house.y // CELL)]:
            out.append(f"the house at {house.x:.0f}, {house.y:.0f} is said to stand at the edge and stands on an island")
        body = set_down(house.x, house.y, house.turn, outline(*house_box(house), 0.7))
        if any(on_ground(p) for p in body):
            out.append(f"the house at {house.x:.0f}, {house.y:.0f} stands on walked ground")
        hides = [c for c in hidden(roof_points(house)) if inside(c) and cells[c] == GROUND]
        if hides:
            out.append(f"the roof of the house at {house.x:.0f}, {house.y:.0f} hides walked ground at {hides[0]}")
        if not house.edge and any(on_ground(p) for p in behind(house)):
            out.append(f"behind the house at {house.x:.0f}, {house.y:.0f} less than {BACK:.0f} m belong to its island")
        same = [h for h in plan.houses if h is not house and (h.form, h.make) == (house.form, house.make) and np.hypot(h.x - house.x, h.y - house.y) < SAME_HOUSE_APART]
        if same:
            out.append(f"two houses of the make {house.name} stand {np.hypot(same[0].x - house.x, same[0].y - house.y):.0f} m apart")
    if any(cells[c] == GROUND for c in hidden(chapel_points(plan.chapel, plan.mound)) if inside(c)):
        out.append("the chapel hides walked ground")
    # ON THE WALKED GROUND stands only what one goes round, in its box.
    boxes = plan.obstacles
    for thing in plan.things:
        if thing.name in SHEDS and any(cells[c] == GROUND for c in hidden(shed_points(thing)) if inside(c)):
            out.append(f"the shed at {thing.x:.0f}, {thing.y:.0f} hides walked ground")
        if thing.kind != "flat" and on_ground((thing.x, thing.y)) and not any(in_box(o, np.array((thing.x, thing.y)), 0.5) for o in boxes):
            out.append(f"{thing.name} stands on walked ground at {thing.x:.0f}, {thing.y:.0f} and is nothing one goes round")
    for x, y, opened, *_ in plan.graves:
        if opened and any(on_ground(p) for p in (x, y) + outline(-STRIP[0] / 2, STRIP[0] / 2 - 0.01, -STRIP[1] / 2, STRIP[1] / 2 - 0.01, 1.0)):
            out.append(f"the open grave at {x:.1f}, {y:.1f} lies on walked ground")
        if not opened and on_ground((x, y)) and not any(in_box(o, np.array((x, y)), 0.5) for o in boxes):
            out.append(f"a gravestone stands on walked ground at {x:.0f}, {y:.0f}")
    # TREES on the walked ground are things one goes round; of those, the shadow falls on walked ground.
    for x, y, _, _ in plan.trees:
        if on_ground((x, y)) and not any(o.what == "tree" and in_box(o, np.array((x, y)), 0.5) for o in boxes):
            out.append(f"the tree at {x:.0f}, {y:.0f} stands on walked ground and is nothing one goes round")
    for o in boxes:
        if o.what == "tree" and not on_ground(np.array((o.x, o.y)) + 0.9 * CROWN[0] * SHADOW):
            out.append(f"the shadow of the tree at {o.x:.0f}, {o.y:.0f} does not fall on walked ground")
    room = away_from(~fine, 12)
    thin = narrow(plan.cells)
    for k, o in enumerate(boxes):
        if thin[int(o.x // CELL), int(o.y // CELL)]:
            out.append(f"the {o.what} at {o.x:.0f}, {o.y:.0f} stands in a lane of 4 m")
        if room[tuple(np.floor(round_box(o)).astype(int).T)].min() < OFF_ISLAND + 1.0:
            out.append(f"the {o.what} at {o.x:.0f}, {o.y:.0f} stands against an island")
        if not free_side(fine, o, boxes):
            out.append(f"the {o.what} at {o.x:.0f}, {o.y:.0f} has {FREE_BESIDE} m free on neither side")
        if any(np.hypot(other.x - o.x, other.y - o.y) < (THIN_APART if o.what in THIN or other.what in THIN else ROUND_APART) for other in boxes[k + 1 :]):
            out.append(f"the {o.what} at {o.x:.0f}, {o.y:.0f} stands too near the next: 8 m are kept, 6 m by a trunk")
    # GROWN TREES: so many a floor, one or two of them in the churchyard; the thin ones only in the wood and as undergrowth; no
    # view from an open place holds more than two grown ones.
    grown_ = np.array([tree[:2] for tree in plan.trees if tree[3] >= TREES]).reshape(-1, 2)
    if not GROWN[0] <= len(grown_) <= GROWN[1]:
        out.append(f"{len(grown_)} grown trees, not {GROWN[0]} to {GROWN[1]}")
    if plan.church:
        x0, x1, y0, y1 = plan.church
        there = sum(x0 <= x // CELL <= x1 and y0 <= y // CELL <= y1 for x, y in grown_)
        if not CHURCH_TREES[0] <= there <= CHURCH_TREES[1]:
            out.append(f"{there} grown trees in the churchyard, not {CHURCH_TREES[0]} to {CHURCH_TREES[1]}")
    thin_ = sum(tree[3] < TREES and tree[2] > UNDERGROWTH for tree in plan.trees)
    if thin_ and plan.outline != "wood":
        out.append(f"{thin_} thin trees larger than undergrowth stand on a floor that has no wood")
    players = np.array([((x + 0.5) * CELL, (y + 0.5) * CELL) for x0, x1, y0, y1 in plan.yards for x in range(x0, x1) for y in range(y0, y1)]).reshape(-1, 2)
    if len(players) and len(grown_) and near_picture(players, grown_).sum(1).max() > MOST_IN_VIEW:
        out.append(f"a view from an open place holds {int(near_picture(players, grown_).sum(1).max())} grown trees, not {MOST_IN_VIEW} at the most")
    # LONE THINGS ARE FEW, and nothing that people left lies outside a scene.
    lone = sum(o.what in THIN for o in boxes)
    if lone > MOST_LONE:
        out.append(f"{lone} lone trees on the walked ground, not {MOST_LONE} at most")
    if sum(o.what == "gallows" for o in boxes) > 1:
        out.append("more than one gallows")
    for thing in plan.things:
        if thing.scene < 0 and family(thing.name) not in LONE:
            out.append(f"{thing.name} at {thing.x:.0f}, {thing.y:.0f} belongs to no scene")
        elif thing.scene >= 0:
            name, x, y, turn, mirror = plan.scenes[thing.scene]
            a0, a1, b0, b1 = vs.box_of(vs.BY_NAME[name], mirror)
            a, b = own_of(x, y, turn, np.array((thing.x, thing.y)))
            if not (a0 - 0.5 <= a <= a1 + 0.5 and b0 - 0.5 <= b <= b1 + 0.5):
                out.append(f"{thing.name} at {thing.x:.0f}, {thing.y:.0f} lies outside its scene {name}")
    # NOTHING COMES BACK IN ONE WALK: a variant stands three times at the most and never twice within 45 m; bones are few.
    for name, count in sorted(collections.Counter(name for name, *_ in plan.scenes).items()):
        if count > min(MOST_SAME, vs.BY_NAME[name].most):
            out.append(f"the scene {name} stands {count} times, not {min(MOST_SAME, vs.BY_NAME[name].most)} at the most")
    for k, (name, x, y, *_) in enumerate(plan.scenes):
        near = [np.hypot(x - a, y - b) for other, a, b, *_ in plan.scenes[k + 1 :] if other == name and np.hypot(x - a, y - b) < SAME_VARIANT_APART]
        if near:
            out.append(f"the scene {name} at {x:.0f}, {y:.0f} stands again {min(near):.0f} m from it; {SAME_VARIANT_APART:.0f} m are kept")
    bones = sum(vs.BY_NAME[name].kind == "bones" for name, *_ in plan.scenes)
    if bones > MOST_BONES:
        out.append(f"{bones} scenes of bones, not {MOST_BONES} at the most")
    heaps = [t for t in plan.things if t.name in BONES]
    for k, a in enumerate(heaps):
        if any(a.name == b.name and np.hypot(a.x - b.x, a.y - b.y) < BONES_APART for b in heaps[k + 1 :]):
            out.append(f"two heaps of bones of one make within {BONES_APART:.0f} m at {a.x:.0f}, {a.y:.0f}")
    # ONE CHURCHYARD: its fields of graves, eight to sixteen in each, lie inside its wall round the chapel, 45 to 70 graves with the old
    # stones at the chapel; one field of fresh graves lies outside the wall; no other field of graves anywhere.
    if not plan.church or not plan.gate or not all(plan.walked[c] for c in plan.gate):
        out.append("the churchyard has no wall with an open gate")
    else:
        x0, x1, y0, y1 = plan.church
        within = lambda x, y: x0 < x < x1 and y0 < y < y1  # noqa: E731
        for number, kind in plan.kinds.items():
            mine = np.argwhere(plan.block == number)
            count = sum(plan.block[int(g[0] // CELL), int(g[1] // CELL)] == number for g in plan.graves)
            if kind == "graves" and not GROUP[0] <= count <= GROUP[1]:
                out.append(f"a field of {count} graves")
            if kind in ("graves", "chapel") and not all(within(x, y) for x, y in mine):
                out.append(f"the island of the {kind} at cell {tuple(int(v) for v in mine[0])} lies outside the churchyard's wall")
            if kind in ("fresh", "house", "shed", "pond") and any(within(x, y) for x, y in mine):
                out.append(f"the island of the {kind} at cell {tuple(int(v) for v in mine[0])} lies inside the churchyard's wall")
        fields, fresh = (sum(kind == what for kind in plan.kinds.values()) for what in ("graves", "fresh"))
        if not FIELDS[0] <= fields <= FIELDS[1] or fresh != 1:
            out.append(f"{fields} fields of graves in the churchyard and {fresh} of fresh graves outside it, not {FIELDS[0]} to {FIELDS[1]} and one")
        where = [plan.kinds.get(int(plan.block[int(g[0] // CELL), int(g[1] // CELL)])) for g in plan.graves if within(int(g[0] // CELL), int(g[1] // CELL))]
        count, old = where.count("graves"), where.count("old")
        if not CHURCH_GRAVES[0] <= count <= CHURCH_GRAVES[1]:
            out.append(f"{count} graves in the churchyard's fields, not {CHURCH_GRAVES[0]} to {CHURCH_GRAVES[1]}")
        if not OLD_GRAVES[0] <= old <= OLD_GRAVES[1]:
            out.append(f"{old} old graves in the churchyard's rows, not {OLD_GRAVES[0]} to {OLD_GRAVES[1]}")
    single = [vs.BY_NAME[name] for name, *_ in plan.scenes if vs.BY_NAME[name].kind == "graves" and vs.BY_NAME[name].at != "island"]
    if len(single) > MOST_SINGLE or any(len(scene.graves) > SINGLE for scene in single):
        out.append(f"{len(single)} scenes of graves outside the churchyard, of {sorted(len(scene.graves) for scene in single)} graves; {MOST_SINGLE} of {SINGLE} at the most")
    # HOUSES IN GROUPS: two to four groups of three to six; two houses stand alone at the most.
    groups = collections.Counter(house.group for house in plan.houses if house.group >= 0)
    if not GROUPS_OF_HOUSES[0] <= len(plan.groups) <= GROUPS_OF_HOUSES[1] or any(not GROUP_HOUSES[0] <= groups[k] <= GROUP_HOUSES[1] for k in range(len(plan.groups))):
        out.append(f"{len(plan.groups)} groups of {sorted(groups.values())} houses, not {GROUPS_OF_HOUSES[0]} to {GROUPS_OF_HOUSES[1]} groups of {GROUP_HOUSES[0]} to {GROUP_HOUSES[1]}")
    alone = sum(house.group < 0 and not house.edge for house in plan.houses)
    if alone > 2:
        out.append(f"{alone} houses stand alone in the village, not two at the most")
    for x, y, court in plan.groups:
        if court and not plan.walked[court[0] : court[1], court[2] : court[3]].all():
            out.append(f"the yard of the group of houses at {x:.0f}, {y:.0f} is not open")
    # A FLOOR HAS 55 TO 75 SCENES, and four coils of rope at the most.
    if not SCENES_A_FLOOR[0] <= len(plan.scenes) <= SCENES_A_FLOOR[1]:
        out.append(f"{len(plan.scenes)} scenes, not {SCENES_A_FLOOR[0]} to {SCENES_A_FLOOR[1]}")
    ropes = sum(thing.name.startswith("rope") for thing in plan.things)
    if ropes > MOST_ROPES:
        out.append(f"{ropes} coils of rope, not {MOST_ROPES} at the most")
    if (plan.outline == "side") != (plan.pond is not None):
        out.append("the pond lies on the outline `side` and on no other")
    bare = bare_cells(plan)
    if bare:
        out.append(f"{len(bare)} cells of islands in which nothing stands: {bare[:6]}")
    # TWO TO FOUR PLACES ARE KEPT OPEN for a fight: nothing stands in the middle of one, and two small scenes at its rim at the most.
    for y in plan.yards:
        if not plan.walked[y[0] : y[1], y[2] : y[3]].all() or any(in_place(o, y, RIM) for o in boxes) or sum(in_place(o, y) for o in boxes) > RIM_SCENES:
            out.append(f"the open place at cells {y} is not open: something stands in its middle, or more than {RIM_SCENES} scenes at its rim")
    if not LEAST_YARDS <= len(plan.yards) <= MOST_YARDS:
        out.append(f"{len(plan.yards)} open places of 20 to 28 m, not {LEAST_YARDS} to {MOST_YARDS}")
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
    for track in plan.tracks:
        draw.line([at(p) for p in track], (98, 84, 66), 1)
    for x0, x1, y0, y1 in plan.yards:
        draw.rectangle((*at((x1 * CELL, y0 * CELL)), *at((x0 * CELL, y1 * CELL))), None, (190, 186, 170))
    for _, _, court in plan.groups:
        if court:
            draw.rectangle((*at((court[1] * CELL, court[2] * CELL)), *at((court[0] * CELL, court[3] * CELL))), None, (120, 150, 190))
    for o in plan.obstacles:
        draw.polygon(box(o.x, o.y, o.turn, o.box[0], o.box[1], -o.box[2], o.box[2]), None, (255, 140, 0))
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
        elif thing.name in FENCES + WALLS + CHURCH_WALLS + HEDGES + ("fence_cloth", "washing"):
            colour = (200, 200, 190) if thing.name in WALLS + CHURCH_WALLS else (40, 60, 30) if thing.name in HEDGES else (150, 110, 70)
            draw.line([at(p) for p in set_down(thing.x, thing.y, thing.turn, np.array(((-2.1, 0.0), (2.1, 0.0))))], colour, 3 if thing.name in CHURCH_WALLS else 1)
        else:
            x, y = at((thing.x, thing.y))
            r = 4 if thing.kind == "large" else 1
            draw.rectangle((x - r, y - r, x + r, y + r), {"large": (230, 170, 80), "flat": (190, 150, 110)}.get(thing.kind, (120, 70, 40)))
    for x, y, opened, *_ in plan.graves:
        draw.point(at((x, y)), (255, 80, 80) if opened else (255, 255, 255))
    for x, y, size, which in plan.trees:
        px, py = at((x, y))
        r = 7 * size if which >= TREES else 2.5 * size
        draw.ellipse((px - r, py - r, px + r, py + r), (52, 58, 50) if which >= TREES else None, (20, 20, 20))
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
    scenes = collections.Counter(vs.BY_NAME[name].kind for name, *_ in plan.scenes)
    return (f"seed {plan.seed} floor {plan.floor}: {plan.outline}, {wide} by {high} cells, attempt {plan.attempt}; {int(plan.walked.sum())} walked, {plan.enemies()} enemies; "
            f"{steps[plan.stairs]} steps to the stairs, the longest walk {steps.max()}; {len(plan.kinds)} islands ({', '.join(f'{n} {k}' for k, n in sorted(collections.Counter(plan.kinds.values()).items()))}); "
            f"{len(plan.houses)} houses, {len(plan.yards)} open places, {len(plan.graves)} graves ({sum(g[2] for g in plan.graves)} open), {len(plan.trees)} trees, {len(plan.things)} things "
            f"({sum(t.kind == 'flat' for t in plan.things)} lie flat); {len(plan.scenes)} scenes ({', '.join(f'{n} {k}' for k, n in sorted(scenes.items()))}); "
            f"{len(plan.obstacles)} to go round ({', '.join(f'{n} {k}' for k, n in sorted(collections.Counter(o.what for o in plan.obstacles).items()))}), "
            f"{len(plan.tracks)} side tracks, {len(plan.ways)} ways; {100 * built_views(plan)[1].mean():.0f}% of the views hold something built or grown, "
            f"{100 * scene_views(plan)[1].mean():.0f}% a good part of a scene")


def variants(plan):
    """How often each kind of scene and each of its variants stands on the floor: one line a kind."""
    often = collections.Counter(name for name, *_ in plan.scenes)
    return "\n".join(f"  {kind} {sum(often[s.name] for s in vs.BY_KIND[kind])}: " + ", ".join(f"{s.name} {often[s.name]}" for s in vs.BY_KIND[kind] if often[s.name]) for kind in vs.KINDS)


def main():
    if sys.argv[1] == "many":
        import time

        attempts, kinds, walked, why, views, began = [], collections.Counter(), [], collections.Counter(), [], time.time()
        for seed in range(1, int(sys.argv[2]) + 1):
            tell = []
            plan = make(seed, 1 + seed % 5, tell=tell)
            attempts.append(plan.attempt)
            kinds[plan.outline] += 1
            walked.append(int(plan.walked.sum()))
            views.append((float(built_views(plan)[1].mean()), float(scene_views(plan)[1].mean())))
            for broken in tell:
                why[" ".join(w for w in broken[0].split() if not any(c.isdigit() for c in w))[:70]] += 1
        print(f"{len(attempts)} floors, every rule kept by each; attempts thrown away: most {max(attempts)}, on average {np.mean(attempts):.2f}; outlines {dict(kinds)}; "
              f"walked cells {min(walked)} to {max(walked)}; {time.time() - began:.0f} s")
        views = np.array(views)
        print(f"  views that hold something built or grown: {100 * views[:, 0].min():.0f}% to {100 * views[:, 0].max():.0f}%, in the middle {100 * np.median(views[:, 0]):.0f}%; "
              f"{int((views[:, 0] < VIEWS_BUILT).sum())} floors have fewer than three of four. A good part of a scene: {100 * views[:, 1].min():.0f}% to {100 * views[:, 1].max():.0f}%, "
              f"in the middle {100 * np.median(views[:, 1]):.0f}%")
        for words, count in why.most_common():
            print(f"  thrown away {count} times, first for: {words}")
        return
    seed, floor = int(sys.argv[1]), int(sys.argv[2]) if len(sys.argv) > 2 else 1
    tell = []
    plan = make(seed, floor, lit=True, outline=sys.argv[4] if len(sys.argv) > 4 else None, tell=tell)
    for broken in tell:
        print("  thrown away:", "; ".join(broken)[:300])
    print(told(plan))
    print(variants(plan))
    if len(sys.argv) > 3:
        drawing(plan, sys.argv[3])


if __name__ == "__main__":
    main()
