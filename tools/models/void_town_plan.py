"""The plan of one floor: a town that the Void is pulling under. Where the ground is, where it breaks, what stands on it.

    python tools/models/void_town_plan.py <folder outside the repository> <number> ...      # draws each plan from above

ONE NUMBER GIVES ONE PLACE, and the same number gives the same place again. Nothing here needs Blender: only numpy, and Pillow to draw.
Lengths are centimetres; x runs to the right of the screen and y up the screen, because the game's camera never turns.

THE RULES, in the order they are used:
1. A way runs from the entrance through a street, a square and a second street into the chapel. It turns, and it is never straight for long.
2. The town's ground is what lies near the way: the street, the square, the plots of the houses, the chapel's floor.
3. Breaks run across it and open to a depth. Where the way crosses a break a neck of ground is left, so there is always a way on foot.
4. The outline is torn in three sizes, so no edge is a straight line.
5. A house stands at the way with its front to it. What stands between the way and the CAMERA is a low ruin, so it hides nothing.
6. Nothing at an edge is between 0.9 and 2.5 metres high: one sees over it, or one does not.
7. The Void's arms come up out of the depth beside the necks and hold what is left together. No arm lies on the way.
"""

from __future__ import annotations

import pathlib
import sys
from dataclasses import dataclass, field

import numpy as np
from broken_ground import facets, jag, rough, smooth
from field import spline

STEP = 12.0
WIDE = 7800.0
#: What a body needs beside the middle of the way: the way itself is never narrower than twice this.
FREE = 170.0
LOW, HIGH = 88.0, 260.0


def turned(angle):
    return np.array(((np.cos(angle), -np.sin(angle)), (np.sin(angle), np.cos(angle))))


@dataclass
class House:
    """A house: its middle, half its length along its front and half its depth, and which way its front looks."""

    middle: np.ndarray
    half: np.ndarray
    angle: float  # the front looks along minus y of the house's own directions
    low: bool  # a ruin up to the knee, because it stands between the way and the camera
    seed: int
    whole: float = 0.7  # how much of the roof is left
    kind: str = "house"

    def own(self, p):
        return (np.asarray(p, float) - self.middle) @ turned(self.angle)

    def world(self, q):
        return np.asarray(q, float) @ turned(self.angle).T + self.middle

    def far(self, p):
        """How far a point lies outside the walls; negative inside."""
        q = np.abs(self.own(p)) - self.half
        return np.hypot(*np.maximum(q, 0).T) + np.minimum(q.max(-1), 0)

    @property
    def reach(self):
        return float(np.hypot(*self.half))


@dataclass
class Arm:
    """One arm of the Void: a line in space and how thick it is along it."""

    path: np.ndarray
    thick: np.ndarray
    kind: str
    seed: int


@dataclass
class Thing:
    kind: str
    place: np.ndarray
    angle: float
    seed: int
    size: float = 1.0
    lean: tuple = (0.0, 0.0)


@dataclass
class Plan:
    seed: int
    way: np.ndarray  # points every 20 cm
    ground: np.ndarray  # signed distance to the ground's outline on the grid, positive on the ground
    houses: list[House]
    square: tuple[np.ndarray, float]
    hole: tuple[np.ndarray, np.ndarray]
    gaps: list[dict]
    arms: list[Arm] = field(default_factory=list)
    things: list[Thing] = field(default_factory=list)
    drifting: list[Thing] = field(default_factory=list)

    def inside(self, p, grid=None):
        """The distance to the outline at any points, between the grid's samples in a straight line."""
        grid = self.ground if grid is None else grid
        q = np.clip(np.asarray(p, float)[..., :2] / STEP, 0, np.array(grid.shape) - 1.001)
        i = q.astype(int)
        f = q - i
        a, b = grid[i[..., 0], i[..., 1]], grid[i[..., 0] + 1, i[..., 1]]
        c, d = grid[i[..., 0], i[..., 1] + 1], grid[i[..., 0] + 1, i[..., 1] + 1]
        return (a * (1 - f[..., 0]) + b * f[..., 0]) * (1 - f[..., 1]) + (c * (1 - f[..., 0]) + d * f[..., 0]) * f[..., 1]

    def from_way(self, p):
        return to_line(np.asarray(p, float)[..., :2], self.way)[0]


def to_line(p, line):
    """How far each point is from a line of points, and which of them is the nearest."""
    flat = p.reshape(-1, 2)
    far, which = np.empty(len(flat)), np.empty(len(flat), int)
    for k in range(0, len(flat), 20000):
        gap = ((flat[k : k + 20000, None] - line[None]) ** 2).sum(-1)
        which[k : k + 20000] = gap.argmin(1)
        far[k : k + 20000] = np.sqrt(gap.min(1))
    return far.reshape(p.shape[:-1]), which.reshape(p.shape[:-1])


def distances(mask):
    """The distance of every sample to the outline, positive where `mask` is true: seeds jump over the grid in ever smaller steps."""
    out = np.zeros(mask.shape, np.float32)
    where = np.stack(np.meshgrid(*(np.arange(n) for n in mask.shape), indexing="ij"), -1).astype(np.int32)
    for side in (True, False):
        near = np.where((mask != side)[..., None], where, -9999)
        jump = 2 ** int(np.ceil(np.log2(max(mask.shape))) - 1)
        while jump:
            for a in (-jump, 0, jump):
                for b in (-jump, 0, jump):
                    other = np.full_like(near, -9999)
                    source = tuple(slice(max(0, s), n + min(0, s)) for s, n in zip((a, b), mask.shape, strict=True))
                    target = tuple(slice(max(0, -s), n + min(0, -s)) for s, n in zip((a, b), mask.shape, strict=True))
                    other[target] = near[source]
                    closer = ((other - where).astype(np.int64) ** 2).sum(-1) < ((near - where).astype(np.int64) ** 2).sum(-1)
                    near[closer] = other[closer]
            jump //= 2
        far = np.sqrt(((near - where).astype(np.float64) ** 2).sum(-1)) - 0.5
        out += np.where(mask == side, far if side else -far, 0)
    return out * STEP


def largest_piece(mask, start):
    """Only the ground one can reach on foot from `start`."""
    seen = np.zeros_like(mask)
    seen[start] = True
    while True:
        grown = seen.copy()
        for axis in (0, 1):
            # A whole run along a line is filled at once, so that a floor takes tens of rounds and not hundreds.
            for back in (False, True):
                a = np.flip(grown, axis) if back else grown
                m = np.flip(mask, axis) if back else mask
                a = np.moveaxis(a, axis, 0)
                m = np.moveaxis(m, axis, 0)
                for k in range(1, len(a)):
                    a[k] |= a[k - 1] & m[k]
        if (grown == seen).all():
            return seen
        seen = grown


# the way ------------------------------------------------------------------------------------------------------------------


def make_way(rng):
    """Stops from the lower left to the chapel, and a smooth line through them. The square is one of the stops."""
    heading = np.radians(rng.uniform(20, 35)) * rng.choice((-1, 1)) + np.radians(48)
    at = np.array((1300.0, 1200.0))
    stops = [at]
    lean = rng.choice((-1, 1))
    for k in range(4):
        # THE STREETS TURN from one side to the other, so that some run up the screen and some across it.
        angle = np.clip(heading + lean * np.radians(rng.uniform(14, 34)), np.radians(8), np.radians(98))
        at = at + rng.uniform(1050, 1350) * np.array((np.cos(angle), np.sin(angle)))
        lean = -lean
        heading = heading * 0.4 + np.radians(56) * 0.6
        stops.append(at)
        if k == 1:
            square = at.copy()
    # The chapel is entered from below and its nave runs up the screen: only so does the camera look along it.
    stops.append(stops[-1] + (rng.uniform(-120, 120), 700.0))
    way = spline(stops, 500)
    step = np.r_[0, np.cumsum(np.linalg.norm(np.diff(way, axis=0), axis=1))]
    even = np.arange(0, step[-1], 20.0)
    way = np.stack([np.interp(even, step, way[:, k]) for k in (0, 1)], 1)
    aside = rough(even, even * 0, 700, int(rng.integers(1e6)), 2) * 60
    along = np.gradient(way, axis=0)
    way = way + aside[:, None] * np.stack((-along[:, 1], along[:, 0]), 1) / 20.0
    return way, square, stops[-1]


def heading_at(way, k):
    a, b = way[max(0, k - 12)], way[min(len(way) - 1, k + 12)]
    return np.arctan2(*(b - a)[::-1])


def put_houses(rng, way, square, chapel):
    """One house after the other on both sides of the way, each a little askew, none in another."""
    houses = [chapel]
    square_at, square_far = square
    for side in (-1, 1):
        k = int(rng.integers(5, 25))
        while k < len(way) - 40:
            wide, deep = rng.uniform(300, 420), rng.uniform(245, 320)
            angle = heading_at(way, k)
            out = side * np.array((-np.sin(angle), np.cos(angle)))
            back = 330 + rng.uniform(0, 90)
            near_square = np.linalg.norm(way[k] - square_at) < square_far + 150
            if near_square:
                out = way[k] + out * 10 - square_at
                out /= max(np.linalg.norm(out), 1)
                middle = square_at + out * (square_far + deep + 40)
            else:
                middle = way[k] + out * (back + deep)
            # The front looks to the way: minus y of the house's own directions is minus `out`.
            turn = np.arctan2(out[1], out[0]) - np.pi / 2 + np.radians(rng.normal(0, 4.5))
            house = House(middle, np.array((wide, deep)), turn, bool(out[1] < -0.30), int(rng.integers(1e6)), float(rng.uniform(0.35, 0.95)))
            outline = house.world(np.array([(a, b) for a in np.linspace(-1, 1, 7) for b in np.linspace(-1, 1, 7)]) * house.half)
            clear = all(other.far(outline).min() > 45 for other in houses)
            free = house.far(way).min() > 235 and np.linalg.norm(outline - square_at, axis=1).min() > square_far - 60
            if clear and free:
                houses.append(house)
                k += int((2 * wide + rng.uniform(60, 420)) / 20)
            else:
                k += 6
    return houses


# the ground ---------------------------------------------------------------------------------------------------------------


def make_ground(rng, seed, way, square, houses, chapel, gaps):
    n = int(WIDE / STEP) + 1
    x, y = np.meshgrid(np.arange(n) * STEP, np.arange(n) * STEP, indexing="ij")
    p = np.stack((x, y), -1)
    to_way = np.empty(x.shape)
    for k in range(0, n, 40):
        to_way[k : k + 40] = to_line(p[k : k + 40], way[::4])[0]
    ground = 420 + 70 * rough(x, y, 800, seed + 1) - to_way
    square_at, square_far = square
    ground = np.maximum(ground, square_far + 80 - np.linalg.norm(p - square_at, axis=-1))
    for house in houses[1:]:
        # A HOUSE KEEPS ITS PLOT only as far as the way holds it: the back of some of them hangs over the depth.
        ground = np.maximum(ground, 90 + 170 * rough(x, y, 520, house.seed % 997) - house.far(p.reshape(-1, 2)).reshape(x.shape))
    # THE CHAPEL has lost the side to the right of the camera: there its floor ends in the depth.
    q = chapel.own(p.reshape(-1, 2)).reshape(*x.shape, 2)
    half = chapel.half
    right = half[0] * 0.62 + 130 * rough(x, y, 420, seed + 5) - 60 * smooth(-half[1], half[1], q[..., 1])
    nave = np.minimum.reduce((q[..., 0] + half[0] + 130, right - q[..., 0], q[..., 1] + half[1] + 60, half[1] + 90 - q[..., 1]))
    ground = np.maximum(ground, nave)
    for gap in gaps:
        across, along = gap["across"], gap["along"]
        d = (p - gap["at"]) @ along
        aside, flat = gap["line"](d)
        far = np.abs((p - gap["at"]) @ across - aside) * flat
        beside = np.abs(d - gap["neck_at"])
        width = gap["wide"] * smooth(gap["neck"], gap["neck"] + 140, beside) * (0.75 + 0.45 * rough(d, d * 0, 500, seed + 11))
        ground = np.minimum(ground, np.where(width > 5, far - width, 999))
    for at, reach in bites(rng, way, square):
        far = np.linalg.norm(p - at, axis=-1) + 90 * rough(x, y, 330, seed + 13)
        ground = np.minimum(ground, far - reach)
    # TORN IN THREE SIZES: broken plates of three metres, blocks of one, stones of a third of one.
    large, _ = facets(x, y, 310, seed + 21)
    middle, _ = facets(x + 25 * rough(x, y, 90, seed), y, 105, seed + 22)
    small, _ = facets(x, y, 34, seed + 23)
    ground = ground + 170 * large + 70 * middle + 17 * small
    # WHAT ONE MUST BE ABLE TO WALK ON is never torn away.
    ground = np.maximum(ground, FREE - to_way + 26 * middle + 9 * small)
    hole_at, hole_size = the_hole(chapel)
    from_hole = np.hypot(*np.moveaxis((p - hole_at) / hole_size, -1, 0)) - 1 + 0.10 * large + 0.055 * middle + 0.02 * small
    ground = np.minimum(ground, from_hole * hole_size.min())
    start = tuple((way[30] / STEP).round().astype(int))
    return distances(largest_piece(ground > 0, start))


def the_hole(chapel):
    """Where the chapel's altar stood: the hole through which the Void looks down on the city."""
    return chapel.world(np.array((-0.10 * chapel.half[0], 0.36 * chapel.half[1]))), np.array((470.0, 430.0))


def make_gaps(rng, way, square, chapel):
    """Breaks across the way: each has a neck where the way crosses it."""
    gaps, k = [], int(rng.integers(36, 50))
    while k < len(way) - 60:
        far = min(np.linalg.norm(way[k] - square[0]) - square[1], np.linalg.norm(way[k] - chapel.middle) - chapel.half[1])
        if far > 40:
            angle = heading_at(way, k) + np.radians(rng.uniform(-28, 28))
            across = np.array((np.cos(angle), np.sin(angle)))
            gaps.append({"at": way[k].copy(), "across": across, "along": np.array((-across[1], across[0])), "wide": rng.uniform(110, 220),
                         "neck": rng.uniform(150, 200), "neck_at": 0.0, "line": jag(rng, 2600, 330, 95), "k": k})
            k += int(rng.uniform(1050, 1500) / 20)
        else:
            k += 10
    return gaps


def bites(rng, way, square):
    """Pieces broken out of the street's side, so that the depth comes close every few metres, on one side and then the other."""
    side = rng.choice((-1, 1))
    k = int(rng.integers(20, 40))
    while k < len(way) - 70:
        angle = heading_at(way, k)
        out = side * np.array((-np.sin(angle), np.cos(angle)))
        if np.linalg.norm(way[k] - square[0]) > square[1] * 0.8:
            yield way[k] + out * rng.uniform(480, 600), rng.uniform(230, 340)
        side = -side
        k += int(rng.uniform(700, 1100) / 20)


# the arms -----------------------------------------------------------------------------------------------------------------


def edge_from(plan, start, way, reach=900.0):
    """The first point without ground from `start` in a direction, or None."""
    line = start + np.arange(0, reach, 10.0)[:, None] * way
    off = np.nonzero(plan.inside(line) < 0)[0]
    return line[off[0]] if len(off) else None


def make_arms(rng, plan):
    """Three kinds: `binder` holds two sides of a break, `climber` comes over an edge and goes round a house, `deep` lies far below."""
    arms = []
    for gap in plan.gaps:
        for side in (-1, 1):
            for off in (rng.uniform(260, 330), rng.uniform(520, 700)):
                d = side * (gap["neck"] + off)
                at = gap["at"] + gap["along"] * d + gap["across"] * gap["line"](np.array(d))[0]
                ends = [edge_back(plan, at, sign * gap["across"]) for sign in (-1, 1)]
                if any(e is None for e in ends):
                    continue
                a, b = ends
                twist = rng.uniform(-90, 90, 2)
                into = [rng.uniform(150, 260) for _ in ends]
                way_a, way_b = ((e - at) / max(np.linalg.norm(e - at), 1) for e in ends)
                skew = gap["along"] * side
                thick = rng.uniform(34, 58)
                points = [(*(a + way_a * into[0] + skew * twist[0]), -4), (*(a + way_a * into[0] * 0.45 + skew * twist[0] * 0.5), 12), (*(a + way_a * 8), 4),
                          (*(a * 0.68 + b * 0.32), -120 - rng.uniform(0, 90)), (*(a * 0.32 + b * 0.68), -120 - rng.uniform(0, 90)),
                          (*(b + way_b * 8), 4), (*(b + way_b * into[1] * 0.45 + skew * twist[1] * 0.5), 12), (*(b + way_b * into[1] + skew * twist[1]), -4)]
                if plan.from_way(np.array([points[0][:2], points[-1][:2]])).min() < 230:
                    continue
                arms.append(Arm(spline(points, 90), np.interp(np.linspace(0, 1, 90), (0, 0.12, 0.3, 0.5, 0.7, 0.88, 1), np.array((0.12, 0.55, 0.9, 1.15, 0.9, 0.55, 0.12)) * thick),
                                "binder", int(rng.integers(1e6))))
    for house in plan.houses[1:]:
        if house.low:
            continue
        arm = round_a_house(rng, plan, house)
        if arm is not None:
            arms.append(arm)
    for k in range(9):
        # THE DEEP ONES lie across the whole floor, thick as houses, only half seen in the mist.
        a = np.array((rng.uniform(-500, 0.7 * WIDE), -400.0)) if k % 2 else np.array((-400.0, rng.uniform(-500, WIDE)))
        angle = np.radians(rng.uniform(25, 65))
        t = np.linspace(0, 1, 7)
        line = a + t[:, None] * 8800 * np.array((np.cos(angle), np.sin(angle))) + rng.normal(0, 420, (7, 2))
        high = -rng.uniform(800, 1500) + rng.normal(0, 200, 7)
        arms.append(Arm(spline(np.c_[line, high], 260), 170 + 70 * np.sin(np.linspace(0, 9, 260) + rng.uniform(0, 6)), "deep", int(rng.integers(1e6))))
    return arms


def edge_back(plan, at, way, reach=700.0):
    """From a point in a break the first ground in a direction, or None."""
    line = at + np.arange(0, reach, 10.0)[:, None] * way
    on = np.nonzero(plan.inside(line) > 0)[0]
    return line[on[0]] if len(on) else None


def round_a_house(rng, plan, house):
    """An arm that comes over the nearest edge behind or beside a house and goes up round one of its corners."""
    best = None
    for corner in ((-1, 1), (1, 1), (-1, -1), (1, -1)):
        at = house.world(np.array(corner) * house.half)
        for angle in np.radians(np.arange(0, 360, 30)):
            way = np.array((np.cos(angle), np.sin(angle)))
            if (way * (at - house.middle)).sum() < 0:
                continue
            edge = edge_from(plan, at + way * 45, way)
            if edge is not None and plan.from_way(edge) > 330 and (best is None or np.linalg.norm(edge - at) < best[0]):
                best = (np.linalg.norm(edge - at), corner, edge, way)
    if best is None or best[0] > 800:
        return None
    _, (cx, cy), edge, way = best
    hx, hy = house.half
    thick = rng.uniform(38, 60)
    out = thick * 0.75

    def at(u, v, z):
        return (*house.world(np.array((u, v))), z)

    # Up along the short wall, over the eaves and across the roof to the other side.
    points = [(*(edge + way * 420), -620), (*(edge + way * 150), -260), (*(edge + way * 20), -10), at(cx * (hx + out * 1.6), cy * hy * 0.75, 28),
              at(cx * (hx + out), cy * hy * 0.1, 120), at(cx * (hx + out * 0.9), -cy * hy * 0.45, 235), at(cx * (hx * 0.72), -cy * (hy * 0.62), 372),
              at(cx * hx * 0.25, -cy * hy * 0.15, 500), at(-cx * hx * 0.12, cy * hy * 0.45, 418), at(-cx * hx * 0.30, cy * (hy + 20), 285), at(-cx * hx * 0.34, cy * (hy + out * 0.4), 175)]
    line = spline(points, 130)
    return Arm(line, thick * np.interp(np.linspace(0, 1, 130), (0, 0.2, 0.5, 0.8, 1), (1.5, 1.2, 0.9, 0.55, 0.12)), "climber", int(rng.integers(1e6)))


# what stands about ----------------------------------------------------------------------------------------------------------


def make_things(rng, plan):
    """Heaps of a household's things at the walls, a cart and stalls on the square: beside the way, never on it."""
    out = []

    def free(at, room):
        return plan.inside(at) > room and plan.from_way(at) > 175 + room and all(np.linalg.norm(t.place - at) > room + 45 for t in out)

    def add(kind, at, angle, room=55.0, size=1.0):
        if free(np.asarray(at), room):
            out.append(Thing(kind, np.asarray(at, float), float(angle), int(rng.integers(1e6)), size))
            return True
        return False

    square_at, square_far = plan.square
    out.append(Thing("fountain", square_at.copy(), 0.3, plan.seed))
    turn = rng.uniform(0, 6.28)
    for kind, room in (("cart", 130), ("stall", 150), ("well", 90), ("bench", 60), ("cart", 130), ("stall", 150), ("bench", 60)):
        for _ in range(30):
            turn += rng.uniform(0.3, 1.2)
            at = square_at + rng.uniform(0.55, 0.9) * square_far * np.array((np.cos(turn), np.sin(turn)))
            if add(kind, at, turn + rng.uniform(-0.6, 0.6), room):
                break
    for house in plan.houses[1:]:
        hx, hy = house.half
        for _ in range(int(rng.integers(2, 5))):
            u = rng.uniform(-hx, hx)
            if abs(u - door_of(house)) < 120:
                continue
            for k in range(int(rng.integers(2, 6))):
                at = house.world(np.array((u + rng.normal(0, 55), -hy - rng.uniform(40, 95))))
                add(("barrel", "crate", "sack", "barrel", "crate", "jar", "planks")[int(rng.integers(7))], at, house.angle + rng.normal(0, 0.5), 30 + 6 * (k > 2))
    for k in range(20, len(plan.way) - 30, 22):
        side = rng.choice((-1, 1))
        angle = heading_at(plan.way, k)
        at = plan.way[k] + side * rng.uniform(230, 340) * np.array((-np.sin(angle), np.cos(angle)))
        add(("rubble", "rubble", "post", "barrel_lying", "wheel", "rubble", "planks", "slab")[int(rng.integers(8))], at, rng.uniform(0, 6.28), 40)
    return out


def door_of(house):
    return float((np.random.default_rng(house.seed).uniform(-0.35, 0.35)) * house.half[0])


def make_drifting(rng, plan):
    """Pieces that broke off: they hang below the edge, lean, and carry what stood on them."""
    out = []
    for _ in range(4000):
        at = rng.uniform(0, WIDE, 2)
        far = -plan.inside(at)
        size = rng.uniform(70, 260)
        if not size * 1.05 + 40 < far < size + 520:
            continue
        if any(np.linalg.norm(t.place[:2] - at) < 1.15 * (t.size + size) for t in out):
            continue
        down = -60 - 0.55 * (far - size) * rng.uniform(0.7, 1.6)
        out.append(Thing("drifting", np.array((*at, down)), rng.uniform(0, 6.28), int(rng.integers(1e6)), size, tuple(rng.normal(0, 9, 2))))
        if len(out) > 120:
            break
    return out


def make_plan(seed: int) -> Plan:
    rng = np.random.default_rng(seed * 7919 + 13)
    way, square_at, door = make_way(rng)
    square = (square_at, float(rng.uniform(760, 880)))
    half = np.array((660.0, 900.0))
    chapel = House(door + (0, half[1] - 420), half, np.radians(rng.uniform(-5, 5)), False, int(rng.integers(1e6)), 0.0, "chapel")
    gaps = make_gaps(rng, way, square, chapel)
    houses = put_houses(rng, way, square, chapel)
    ground = make_ground(rng, seed * 100, way, square, houses, chapel, gaps)
    plan = Plan(seed, way, ground, houses, square, the_hole(chapel), gaps)
    # A HOUSE WITHOUT ENOUGH GROUND under it has gone into the depth.
    for house in houses[1:]:
        spots = house.world(np.random.default_rng(1).uniform(-1, 1, (200, 2)) * house.half)
        house.held = float((plan.inside(spots) > 0).mean())
    plan.houses = [houses[0]] + [h for h in houses[1:] if h.held > 0.45]
    plan.arms = make_arms(rng, plan)
    plan.things = make_things(rng, plan)
    plan.drifting = make_drifting(rng, plan)
    return plan


# drawn from above -----------------------------------------------------------------------------------------------------------


def draw(plan: Plan, path):
    from PIL import Image, ImageDraw

    k = 0.2
    size = int(WIDE * k)
    n = np.clip((np.arange(size) / k / STEP).astype(int), 0, plan.ground.shape[0] - 1)
    ground = plan.ground[n][:, n].T[::-1]
    shade = np.where(ground > 0, 150 + np.clip(ground / 8, 0, 30), 26)
    image = np.stack((shade, shade * 0.97, np.where(ground > 0, shade * 0.92, 52)), -1).astype(np.uint8)
    top, picture = Image.fromarray(image), Image.fromarray(image)
    pen = ImageDraw.Draw(picture)

    def spot(p):
        return [(float(x * k), float(size - y * k)) for x, y in np.atleast_2d(np.asarray(p)[..., :2])]

    for kind, colour in (("deep", (70, 30, 110)), ("", None), ("binder", (150, 60, 220)), ("climber", (200, 60, 160))):
        if not kind:
            # What lies deep is under the ground.
            picture.paste(top, (0, 0), Image.fromarray(((ground > 0) * 255).astype(np.uint8)))
        for arm in (a for a in plan.arms if a.kind == kind):
            for spot_at, thick in zip(spot(arm.path), arm.thick, strict=True):
                r = max(1.0, float(thick) * k)
                pen.ellipse((spot_at[0] - r, spot_at[1] - r, spot_at[0] + r, spot_at[1] + r), fill=colour)
    pen.line(spot(plan.way), fill=(90, 160, 90), width=2)
    for house in plan.houses:
        corners = house.world(np.array(((-1, -1), (1, -1), (1, 1), (-1, 1), (-1, -1))) * house.half)
        pen.line(spot(corners), fill=(230, 170, 60) if house.low else (220, 80, 40), width=3)
    for thing in plan.things:
        x, y = spot(thing.place)[0]
        r = 9 if thing.kind in ("fountain", "cart", "stall", "well") else 3
        pen.ellipse((x - r, y - r, x + r, y + r), fill=(40, 90, 160))
    for thing in plan.drifting:
        x, y = spot(thing.place)[0]
        r = thing.size * k
        pen.ellipse((x - r, y - r, x + r, y + r), outline=(110, 90, 160))
    picture.save(path)


def main(arguments):
    folder = pathlib.Path(arguments[0])
    folder.mkdir(parents=True, exist_ok=True)
    for number in arguments[1:]:
        plan = make_plan(int(number))
        draw(plan, folder / f"plan_{number}.png")
        print("plan", number, "way", round(len(plan.way) * 0.2), "m, houses", len(plan.houses), "breaks", len(plan.gaps), "arms", len(plan.arms),
              "things", len(plan.things), "ground", round((plan.ground > 0).sum() * STEP**2 / 1e4), "square metres")


if __name__ == "__main__":
    main(sys.argv[1:])
