"""The bodies of what one sees when a skill is used, as numbers only: no Blender in here.

THE FRONT IS +X AND UP IS +Z, in centimetres. A `Body` holds its corners twice, once open and once shut. The game's material moves
each corner between the two, so none of these needs a skeleton: `skill_models.py` writes the difference into the model's further
picture places, and `skill_import.py` builds the material that reads them.

Every body is made from a seed. Bodies of one kind share their place in the picture, so another seed costs no new picture.
"""

from __future__ import annotations

from dataclasses import dataclass, replace

import numpy as np
from field import noise, ridges, spline

#: Where each part lies in the one shared picture: left, bottom, wide, high.
BOXES = {
    "mouth": (0.0, 0.5, 1.0, 0.5),
    "arm": (0.0, 0.375, 1.0, 0.125),
    "neck": (0.0, 0.25, 0.5, 0.125),
    "handle": (0.5, 0.3125, 0.5, 0.0625),
    "wand": (0.5, 0.25, 0.5, 0.0625),
    "plait": (0.5, 0.0, 0.5, 0.0625),
    "eyeball": (0.0, 0.0, 0.25, 0.25),
    "lids": (0.25, 0.0, 0.25, 0.25),
    "tooth_1": (0.5, 0.19, 0.25, 0.06),
    "tooth_2": (0.75, 0.19, 0.25, 0.06),
    "tooth_3": (0.5, 0.13, 0.25, 0.06),
    "tooth_4": (0.75, 0.13, 0.25, 0.06),
    "tooth_5": (0.5, 0.07, 0.25, 0.06),
    "film": (0.75, 0.07, 0.25, 0.06),
}


@dataclass
class Body:
    """Corners open and shut, faces, and what the material needs to know of each corner."""

    open: np.ndarray
    shut: np.ndarray
    faces: list[tuple[int, ...]]
    places: list[tuple[tuple[float, float], ...]]
    late: np.ndarray  # 0 moves at once, 1 last
    sway: np.ndarray  # how far it may sway by itself, 0 to 1
    along: np.ndarray  # 0 at the root of an arm or a neck, 1 at its tip
    part: np.ndarray  # of an eye: 0 flesh, 1 ball, 2 upper lid, 3 lower lid, 4 the thin second lid
    ring: np.ndarray  # which ring of teeth, from 0 at the lips; -1 is no tooth
    pale: np.ndarray  # 1 is bone
    glow: np.ndarray  # how much violet light comes out
    fold: np.ndarray  # how deep it lies
    root: np.ndarray  # where its tooth stands
    lid: np.ndarray  # how many degrees a corner of an eyelid turns about the ball's middle until the eye is shut
    phase: np.ndarray  # when its swaying begins, 0 to 1

    def triangles(self) -> int:
        return sum(len(face) - 2 for face in self.faces)

    def at(self, share: float) -> np.ndarray:
        """The corners as the material moves them, `share` 1 being open: those that are late move after the others."""
        if np.any(self.lid):
            thick = about_y(self.open, self.lid * (1 - share))
            return np.where(self.part[:, None] == 4, about_z(self.open, self.lid * min((1 - share) * 1.6, 1.0)), thick)
        return self.shut + (self.open - self.shut) * moved(share, self.late)[:, None]


LATE = 0.35


def moved(share, late):
    """How open a corner is when the whole is `share` open. The same line stands in the game's material."""
    t = np.clip((1 - share) * (1 + LATE) - np.asarray(late) * LATE, 0, 1)
    return 1 - t * t * (3 - 2 * t)


def about_y(points, degrees):
    """Turned about the line through the middle that runs from side to side; above nought the front goes down."""
    a = np.radians(np.asarray(degrees, float))
    x, y, z = np.moveaxis(np.asarray(points, float), -1, 0)
    return np.stack((x * np.cos(a) + z * np.sin(a), y, -x * np.sin(a) + z * np.cos(a)), -1)


def about_z(points, degrees):
    """Turned about the upright line; above nought what lies at the side of +y comes to the front and passes on."""
    a = np.radians(np.asarray(degrees, float))
    x, y, z = np.moveaxis(np.asarray(points, float), -1, 0)
    return np.stack((x * np.cos(a) + y * np.sin(a), y * np.cos(a) - x * np.sin(a), z), -1)


def join(parts: list[Body]) -> Body:
    faces, places, first = [], [], 0
    for one in parts:
        faces += [tuple(int(k) + first for k in face) for face in one.faces]
        places += one.places
        first += len(one.open)
    row = {name: np.concatenate([getattr(one, name) for one in parts]) for name in (*ALONE, "root")}
    return Body(np.vstack([one.open for one in parts]), np.vstack([one.shut for one in parts]), faces, places, **row)


#: What a corner knows that is one number, and what it is when nobody says.
ALONE = {"late": 0.0, "sway": 0.0, "along": 0.0, "part": 0.0, "ring": -1.0, "pale": 0.0, "glow": 0.0, "fold": 0.0, "lid": 0.0, "phase": 0.0}


def body(corners, shut, faces, places, root=(0, 0, 0), **known) -> Body:
    count = len(corners)
    full = {name: np.broadcast_to(np.asarray(known.pop(name, usual), float), (count,)).copy() for name, usual in ALONE.items()}
    if known:
        raise TypeError(f"a corner knows nothing of {sorted(known)}")
    full["root"] = np.broadcast_to(np.asarray(root, float), (count, 3)).copy()
    return Body(np.asarray(corners, float), np.asarray(shut, float), faces, places, **full)


def step(x, low, high):
    t = np.clip((np.asarray(x, float) - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


# a mouth without a face ----------------------------------------------------------------------------------------------------
#
# Its own directions while it is made: `side` runs from one corner of the mouth to the other, `back` to the upper lip and `out`
# where it looks. Each lip stands on one half of the ring, so the mouth shuts to a slit like jaws and not to a point.


@dataclass(frozen=True)
class MouthPlan:
    """The line from the bottom of the throat over the lip to the outer edge, as radius and height, 100 being the lip's radius."""

    size: float  # the radius of the lip in centimetres
    line: tuple[tuple[float, float], ...]
    lip: int  # which point of the line is the crest of the lip
    columns: int
    rows: tuple[int, int]  # inside, outside
    teeth: tuple[tuple[int, float, float, int, int, float], ...]  # how many, how deep, how long, sides, rings of corners, lean out
    tall: float = 0.86  # how high the open mouth is, 1 being as high as wide
    depth: float = 100.0  # from the lip down to where shutting no longer moves the wall
    cords: float = 7.0  # how far the sinews outside stand out
    feelers: int = 0
    eyes: int = 0
    upright: bool = False  # looks along +X instead of +Z


SWALLOW = MouthPlan(
    100.0,
    ((0.2, -174), (9, -168), (16, -146), (25, -118), (36, -88), (50, -58), (65, -30), (76, -10), (86, 7), (100, 6), (111, -11), (106, -31), (99, -44), (101, -62),
     (90, -92), (66, -124), (45, -154), (28, -176), (6, -184)),
    8, 40, (8, 11),
    ((26, -7, 42, 4, 4, 0.20), (28, -25, 35, 3, 3, -0.10), (26, -46, 30, 3, 2, -0.35), (22, -68, 25, 3, 2, -0.5), (17, -92, 20, 3, 2, -0.6),
     (12, -117, 15, 3, 2, -0.7)),
    feelers=5, eyes=4, upright=True)

FLOOR = MouthPlan(
    20.0,
    ((0.2, 5), (24, 6), (45, 10), (64, 21), (79, 33), (92, 40), (107, 36), (121, 21), (134, 5), (148, -7)),
    5, 15, (3, 4),
    ((14, 27, 44, 3, 3, 0.35), (12, 15, 34, 3, 2, 0.05), (8, 8, 22, 3, 2, -0.1)),
    tall=0.84, depth=33.0, cords=9.0)


class Mouth:
    """Where every point of a mouth's skin lies, for any turn round it and any share of the way along its line."""

    def __init__(self, plan: MouthPlan, seed: int):
        self.plan, self.seed = plan, seed
        self.rng = np.random.default_rng(seed)
        line = np.array(plan.line, float)
        dense = spline(line, 60 * (len(line) - 1) + 1)
        gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(dense, axis=0), axis=1))]
        self.crest = gone[60 * plan.lip]
        self.long = gone[-1]
        self.gone, self.dense = gone, dense
        self.phase = self.rng.uniform(0, 2 * np.pi, 8)
        self.lean = self.rng.uniform(-1, 1, 3)
        # CREASES cross the lip at uneven distances, each as wide and as deep as it likes; at three places the rim is torn.
        count = 13 if plan.columns > 20 else 7
        gaps = self.rng.uniform(0.45, 1.55, count)
        self.creases = np.stack((2 * np.pi * np.cumsum(gaps) / gaps.sum(), self.rng.uniform(0.05, 0.13, count), self.rng.uniform(0.35, 1.0, count)), 1)
        torn = self.rng.choice(count, 3, replace=False)
        self.tears = self.creases[torn] * (1, 0.9, 0) + (0, 0.02, 0) + np.stack((0 * gaps[:3], 0 * gaps[:3], self.rng.uniform(0.6, 1.0, 3)), 1)
        fine = np.linspace(0, 2 * np.pi, 2001)
        crowd = np.r_[0, np.cumsum(1 + 1.6 * self.marks(fine, self.creases, 1.7)[1:] + 1.4 * self.marks(fine, self.tears, 1.7)[1:])]
        self.crowd, self.fine = crowd / crowd[-1], fine

    @staticmethod
    def marks(turn, which, wide=1.0):
        """How deep a point lies in the nearest of some creases, 0 to 1."""
        deep = np.zeros_like(np.asarray(turn, float))
        for middle, width, strong in which:
            gap = (turn - middle + np.pi) % (2 * np.pi) - np.pi
            deep = np.maximum(deep, strong * np.exp(-((gap / (width * wide)) ** 2)))
        return deep

    def column(self, share):
        """The turn at a share of the way round. Columns stand closer where the lip is creased or torn."""
        whole = np.floor(share)
        return 2 * np.pi * whole + np.interp(share - whole, self.crowd, self.fine)

    def way(self, share):
        """`share` runs from 0 at the bottom of the throat over 0.5 at the crest of the lip to 1 at the outer edge."""
        share = np.asarray(share, float)
        gone = np.where(share < 0.5, share * 2 * self.crest, self.crest + (share - 0.5) * 2 * (self.long - self.crest))
        return np.interp(gone, self.gone, self.dense[:, 0]), np.interp(gone, self.gone, self.dense[:, 1])

    def share_at(self, high):
        """The share of the way at which the INNER wall is `high`."""
        inside = np.linspace(0, 0.5, 400)
        return float(np.interp(high, self.way(inside)[1], inside))

    def inner(self, high):
        """How wide the hollow is at a height."""
        inside = np.linspace(0, 0.5, 400)
        r, h = self.way(inside)
        return np.interp(high, h, r)

    def place(self, turn, share, lift=0.0):
        """Points open and shut in the mouth's own directions, as (side, back, out). `lift` moves them off the skin, in centimetres."""
        plan, p = self.plan, self.phase
        turn, share = np.broadcast_arrays(np.asarray(turn, float), np.asarray(share, float))
        r, h = self.way(share)
        ahead, up = self.way(np.clip(share + 0.004, 0, 1))
        behind, down = self.way(np.clip(share - 0.004, 0, 1))
        along = np.stack((ahead - behind, up - down), -1)
        along /= np.maximum(np.linalg.norm(along, axis=-1, keepdims=True), 1e-9)
        off = np.asarray(lift, float) / plan.size * 100
        outside = step(share, 0.47, 0.60)
        # NOTHING ON IT IS EVEN: the lip runs in slow waves, and sinews of unequal strength run down the outside.
        waves = 0.040 * np.sin(2 * turn + p[0]) + 0.030 * np.sin(3 * turn + p[1]) + 0.024 * np.sin(5 * turn + p[2]) + 0.013 * np.sin(8 * turn + p[4])
        # THE LIP IS NOT EQUALLY THICK: between two creases it swells, each part by its own measure.
        lip = np.exp(-(((share - 0.555) / 0.095) ** 2))
        lumps = lip * (4.0 * np.sin(4 * turn + p[5]) + 3.5 * np.sin(7 * turn + p[6]) + 2.5 * np.sin(11 * turn + p[0]))
        creased, torn = self.marks(turn, self.creases), self.marks(turn, self.tears)
        uneven = (lumps - 11.0 * creased * lip) * (0.7 if plan.depth < 60 else 1.0)
        cords = np.zeros_like(r)
        for k in range(9):
            middle = 2 * np.pi * (k + 0.35 * np.sin(p[3] + 2.1 * k)) / 9 + 0.35 * np.sin(p[4] + k) * (share - 0.5)
            gap = (turn - middle + np.pi) % (2 * np.pi) - np.pi
            cords = np.maximum(cords, (0.55 + 0.45 * np.sin(p[5] + 3.3 * k)) * np.exp(-((gap / 0.20) ** 2)))
        swell = plan.cords * (cords - 0.35) * outside * (1 - step(share, 0.90, 1.0))
        # How thick the flesh is outside the hollow; what makes the rim uneven moves both, so the lips still meet when shut.
        near = step(h, plan.line[plan.lip][1] - plan.depth, plan.line[plan.lip - 1][1])
        flesh = np.maximum(r - self.inner(np.minimum(h, plan.line[plan.lip - 1][1])), 0) * (1 + waves)
        r = r * (1 + waves) - along[..., 1] * uneven
        h = h + along[..., 0] * uneven
        hollow = r - flesh
        r = r + swell + 9.0 * torn * np.exp(-(((share - 0.49) / 0.06) ** 2))
        h = h + (4.5 * np.sin(3 * turn + p[6]) + 3.0 * np.sin(4 * turn + p[7])) * np.exp(-(((share - 0.5) / 0.16) ** 2)) * (0.6 if plan.depth < 60 else 1.0)
        h = h - 17.0 * torn * np.exp(-(((share - 0.50) / 0.07) ** 2)) * (0.6 if plan.depth < 60 else 1.0)
        r, h = r - along[..., 1] * off, h + along[..., 0] * off
        side, back = np.cos(turn), np.sin(turn)
        opened = np.stack((r * side + self.lean[0] * 3, r * back * plan.tall, h), -1)
        # SHUT: each lip comes to the middle and a little forward, the corners stay where they are.
        shut_back = hollow * (1 - 1.03 * near) + (r - hollow) * (1 - 0.30 * near)
        forward = near * (13.0 * np.abs(back) ** 0.8 - 5.0) * (0.55 if plan.depth < 60 else 1.0)
        bow = near * (6.5 * np.sin(1.9 * side + p[1]) + 4.0 * np.sin(4.6 * side + p[2]))
        # THE CORNERS STAY BLUNT, or the shut mouth has the outline of human lips.
        back = np.sign(back) * np.abs(back) ** (1 - 0.42 * near * outside)
        closed = np.stack((r * side * (1 - 0.07 * near) + self.lean[0] * 3, (shut_back * back) * plan.tall + bow, h + forward), -1)
        return opened * plan.size / 100, closed * plan.size / 100

    def world(self, points):
        """From (side, back, out) to the model's own directions. The pivot is the back end of the throat, or the floor."""
        side, back, out = np.moveaxis(np.asarray(points, float), -1, 0)
        if self.plan.upright:
            return np.stack((out - self.plan.line[-1][1] * self.plan.size / 100, side, back), -1)
        return np.stack((-back, side, out), -1)


def throat_light(deep):
    """How much violet comes out of the wall at a depth, 0 at the lip and 1 at the bottom. Weak, and nothing at the bottom."""
    return 0.20 * step(deep, 0.22, 0.42) * (1 - step(deep, 0.48, 0.78))


#: The picture of the mouth runs a little further than once round, so that a seam of any width fits in.
ROUND = 1.05


def _mouth_picture(turn, share):
    x0, y0, wide, high = BOXES["mouth"]
    return x0 + wide * (0.002 + 0.996 * turn / (2 * np.pi * ROUND)), y0 + high * (0.004 + 0.992 * share)


def mouth_skin(m: Mouth) -> Body:
    plan = m.plan
    inside, outside = plan.rows
    share = np.r_[np.linspace(0, 0.5, inside + 1)[:-1] ** 0.9 * 0.5**0.1, 0.5 + 0.5 * np.linspace(0, 1, outside + 1) ** 1.30]
    columns = plan.columns
    s, j = np.meshgrid(share, np.arange(columns + 1), indexing="ij")
    # EVERY SECOND RING STANDS HALF A FACE FURTHER, so that the triangles do not lie in rows.
    t = m.column((j + 0.5 * (np.arange(len(share)) % 2)[:, None]) / columns)
    spot = np.stack(_mouth_picture(t, s), -1)
    opened, closed = m.place(t[:, :-1].ravel(), s[:, :-1].ravel())
    faces, places = [], []
    for i in range(len(share) - 1):
        for k in range(columns):
            a, b = i * columns + k, i * columns + (k + 1) % columns
            c, d = a + columns, b + columns
            four = [tuple(spot[x]) for x in ((i, k), (i, k + 1), (i + 1, k), (i + 1, k + 1))]
            if i % 2 == 0:
                faces += [(a, c, b), (b, c, d)]
                places += [(four[0], four[2], four[1]), (four[1], four[2], four[3])]
            else:
                faces += [(a, c, d), (a, d, b)]
                places += [(four[0], four[2], four[3]), (four[0], four[3], four[1])]
    deep = np.clip(1 - s[:, :-1].ravel() * 2, 0, 1)
    return body(m.world(opened), m.world(closed), faces, places, late=deep, glow=throat_light(deep), fold=deep**0.8)


def mouth_sheet(m: Mouth, columns=150, rows=110) -> Body:
    """The same skin finely divided and open at its seam, only to photograph the folds onto: it fills the whole picture."""
    share, turn = np.linspace(0, 1, rows), np.linspace(0, 2 * np.pi * ROUND, columns)
    s, t = np.meshgrid(share, turn, indexing="ij")
    corners, _ = m.place(t.ravel(), s.ravel())
    spot = np.stack(_mouth_picture(t.ravel(), s.ravel()), -1)
    faces = [(k, k + columns, k + columns + 1, k + 1) for i in range(rows - 1) for k in range(i * columns, i * columns + columns - 1)]
    return body(m.world(corners), m.world(corners), faces, [tuple(tuple(spot[k]) for k in face) for face in faces])


#: A tooth's thickness along its length: the gum is widest below the skin, climbs up the root to a fifth, and then comes bone.
TOOTH = ((0, 0.06, 0.12, 0.17, 0.23, 0.6, 0.9, 1.0), (0.330, 0.275, 0.205, 0.158, 0.120, 0.083, 0.030, 0.002))
SUNK = 0.13
#: How light the bone of each ring is, from the lip down: the lowest are nearly lost in the dark.
TOOTH_LIGHT = (1.0, 0.80, 0.52, 0.28, 0.12)


def tooth(sides, stops, seed_turn=0.0):
    """One tooth of length 1 standing on nought along the third direction and bent towards the second. It ends in one corner."""
    stops = np.asarray(stops, float)
    thick = np.interp(stops, *TOOTH)
    turn = 2 * np.pi * np.arange(sides) / sides + seed_turn
    ring = np.stack((np.cos(turn), 0.8 * np.sin(turn)), -1)
    corners = np.array([(r * x, r * y + 0.20 * t * t, t) for t, r in zip(stops, thick, strict=True) for x, y in ring] + [(0, 0.22, 1.0)])
    faces, spots, last = [], [], len(corners) - 1
    for i in range(len(stops) - 1):
        for s in range(sides):
            n = (s + 1) % sides
            faces.append((i * sides + s, i * sides + n, (i + 1) * sides + n, (i + 1) * sides + s))
            spots.append(((stops[i], s / sides), (stops[i], (s + 1) / sides), (stops[i + 1], (s + 1) / sides), (stops[i + 1], s / sides)))
    for s in range(sides):
        faces.append(((len(stops) - 1) * sides + s, (len(stops) - 1) * sides + (s + 1) % sides, last))
        spots.append(((stops[-1], s / sides), (stops[-1], (s + 1) / sides), (1.0, (s + 0.5) / sides)))
    return corners, faces, spots


def fine_tooth(around=72, down=260):
    """The same tooth with its grooves and the wrinkled gum round its root, to be photographed."""
    along, turn = np.linspace(0, 1, down), np.linspace(0, 2 * np.pi, around, endpoint=False)
    t, a = (x.ravel() for x in np.meshgrid(along, turn, indexing="ij"))
    r = np.interp(t, *TOOTH) * (1 + 0.10 * np.sin(5 * a + 1) * (t < 0.19)) + 0.05 * (ridges(np.stack((np.cos(a), np.sin(a), t * 6), -1), 0.7, 8, 2) - 0.6) * (t < 0.21)
    grooves = ridges(np.stack((np.cos(a) * 3, np.sin(a) * 3, t * 5), -1), 0.9, 4, 2)
    r = r * (1 + 0.10 * (grooves - 0.6))
    return np.stack((r * np.cos(a), 0.8 * r * np.sin(a) + 0.20 * t * t, t), -1), _grid(down, around)[:, ::-1], {"tip": t}


def fine_ball(around=720, down=420):
    b, a = (x.ravel() for x in np.meshgrid(np.radians(np.linspace(0, 125, down)), np.linspace(0, 2 * np.pi, around, endpoint=False), indexing="ij"))
    p = np.stack((np.cos(b), np.sin(b) * np.cos(a), np.sin(b) * np.sin(a)), -1)
    # FIBRES run from the slit to the edge of the iris, hair-thin ones between thick ones, bent a little and parting here and there.
    aside = a + 0.10 * noise(np.stack((np.cos(a), np.sin(a), b * 1.4), -1), 0.55, 6) + 0.03 * np.sin(b * 17 + 3 * np.sin(4 * a))
    ring = np.stack((np.cos(aside), np.sin(aside), b * 0.10), -1)
    fibre = 0.40 * ridges(ring, 0.110, 2, 2) + 0.60 * ridges(ring + 7, 0.034, 6, 2)
    # THE SLIT stands upright, pointed at both ends, and its edge is ragged.
    slit = np.hypot(p[:, 1] / 0.080, p[:, 2] / 0.50) * (1 + 0.10 * (fibre - 0.6))
    return p, _grid(down, around), {"tip": np.degrees(b) / 90, "slit": slit, "fibre": fibre, "vein": _vessels(p, b)}


def _vessels(p, down):
    """Dark vessels over the white of an eye: they come from behind, wander, fork, get thinner and end before the iris."""
    rng, lines = np.random.default_rng(77), []
    todo = [(np.radians(112), 2 * np.pi * (k + rng.uniform(-0.35, 0.35)) / 21, rng.uniform(0.030, 0.052), rng.uniform(-0.3, 0.3)) for k in range(21)]
    while todo:
        b, a, thick, slope = todo.pop()
        end = np.radians(rng.uniform(IRIS + 2, IRIS + 14))
        while b > end and thick > 0.007:
            lines.append((b, a, thick))
            slope = 0.86 * slope + rng.normal(0, 0.34)
            b, a, thick = b - 0.012, a + 0.012 * slope / np.sin(b), thick * 0.9925
            if rng.random() < 0.030 and len(lines) < 5000:
                todo.append((b, a, thick * 0.72, slope + rng.choice((-1.3, 1.3))))
                thick *= 0.85
    b, a, thick = np.array(lines).T
    at = np.stack((np.cos(b), np.sin(b) * np.cos(a), np.sin(b) * np.sin(a)), -1)
    out = np.zeros(len(p))
    white = np.nonzero(down > np.radians(IRIS))[0]
    for some in np.array_split(white, len(white) // 2000 + 1):
        far = np.sqrt(np.maximum(2 - 2 * p[some] @ at.T, 0))
        out[some] = (1 - step(far / thick, 0.35, 1.0)).max(1)
    return out


def directions(corners, faces):
    """Which way each corner faces: the mean of its faces, the large ones counting more."""
    out = np.zeros_like(corners)
    for face in faces:
        k = list(face)
        a, b, c = corners[k[0]], corners[k[1]], corners[k[2]]
        out[k] += np.cross(b - a, c - a) if len(k) == 3 else np.cross(c - a, corners[k[3]] - b)
    return out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)


def turned(out, bend):
    """Three directions as columns: the last along `out`, the second as near to `bend` as it can be."""
    z = np.asarray(out, float) / np.linalg.norm(out)
    y = np.asarray(bend, float) - z * (z @ np.asarray(bend, float))
    if np.linalg.norm(y) < 1e-6:
        y = np.array((0, 0, 1.0)) - z * z[2] + (1e-3, 0, 0)
    y = y / np.linalg.norm(y)
    return np.stack((np.cross(y, z), y, z), 1)


STOPS = {4: (0.0, 0.12, 0.23, 0.62), 3: (0.04, 0.20, 0.62), 2: (0.07, 0.40)}


def grown_out(corners):
    """A tooth that comes straight out of a shaft: its gum is only a little thicker than its bone, without a broad foot."""
    out, low = corners.copy(), corners[:, 2] < 0.215
    r = np.linalg.norm(out[low, :2], axis=1, keepdims=True)
    out[low, :2] *= np.minimum(1, (0.150 - 0.10 * np.abs(out[low, 2:3] - 0.12)) / r)
    return out


def _broken(corners, sides, at, rng):
    """A tooth broken off at a share of its length: what is above it falls onto a slanting, splintered end."""
    out = corners.copy()
    over = out[:, 2] > at
    over[-1 - sides :] = True  # the last ring may stand below the break, and is then drawn up to it
    wide = np.interp(at, *TOOTH)
    from_middle = out[over, :2] - (0, 0.20) * out[over, 2:3] ** 2
    from_middle /= np.maximum(np.linalg.norm(from_middle, axis=1, keepdims=True), 0.03)
    out[over, :2] = from_middle * wide + (0, 0.20 * at * at)
    out[over, 2] = at + rng.uniform(-0.07, 0.07, over.sum())
    out[-1] = (0, 0.20 * at * at, at - 0.05)
    return out


def mouth_teeth(m: Mouth) -> list[Body]:
    """Closed rings, one behind the other. Upper and lower teeth stand in each other's gaps, so they cross when the mouth shuts."""
    plan, rng, made = m.plan, np.random.default_rng(m.seed + 500), []
    for ring, (count, deep, long, sides, rows, lean_out) in enumerate(plan.teeth):
        half = count // 2
        share = m.share_at(deep)
        for jaw, many in ((1, half), (-1, count - half)):
            for k in range(many):
                spot = (k + 0.5 + (0.0 if jaw > 0 else 0.5 * (many == half)) + rng.uniform(-0.13, 0.13)) / many
                # EVEN STEPS ALONG THE OVAL, not of the angle: else the teeth crowd in the corners.
                turn = jaw * np.pi * np.clip(spot - 0.045 * np.sin(2 * np.pi * spot), 0.012, 0.988)
                fault = rng.random() * 30
                if fault < 1 and ring and count > 20:  # a small ring would not be closed any more
                    continue
                size = long * plan.size / 100 * rng.uniform(0.78, 1.16) * (0.72 + 0.28 * np.abs(np.sin(turn)))
                (root,), (root_shut,) = m.place([turn], [share])
                # SOME ARE NEW AND SMALL, some are broken, and all lean their own way.
                size *= rng.uniform(0.40, 0.60) if 1 <= fault < 4 else 1
                broken = rng.uniform(0.42, 0.66) if 4 <= fault < 7 else 0
                slip = rng.normal(0, 0.24 if 7 <= fault < 10 else 0.10, 3)
                inward = -np.array((root[0] * 0.80, root[1], 0.0))
                inward /= np.linalg.norm(inward)
                way = inward + (0, 0, lean_out) + slip
                bend = np.array((0, 0, -1.0)) if ring else np.array((0, 0, -0.5)) + inward * 0.2
                # SHUT: a lip's teeth reach across to the other lip and stand out in front of it.
                # The first ring comes out BETWEEN the lips and only then bends over the other one.
                across = np.array((-0.22 * np.cos(turn), -jaw * (1.0 if ring else 0.42), 1.0 if not ring else 0.95 - 0.55 * ring)) + slip * 0.7
                roots, ways, bends = [], [], []
                for at, w, b in ((root, way, bend), (root_shut, across, np.array((0, -jaw * 0.6, -1.0)))):
                    f = turned(w, b)
                    roots.append(at - f[:, 2] * size * SUNK)
                    ways.append(f)
                    bends.append(b)
                corners, faces, spots = tooth(sides, STOPS[rows], rng.uniform(0, 6.28))
                # THE GUM swells up round each root by its own measure, on one side more than on the other.
                low = corners[:, 2] < 0.19
                corners[low, :2] *= rng.uniform(0.80, 1.22, (low.sum(), 1))
                corners[low, 2] += rng.uniform(-0.03, 0.05, low.sum())
                if broken:
                    corners = _broken(corners, sides, broken, rng)
                wide = rng.uniform(0.85, 1.2) * (1.38, 1.22, 1.1, 1.0, 1.0, 1.0)[ring]
                corners = corners * (wide, wide, 1.0) * size
                x0, y0, w, h = BOXES[f"tooth_{min(ring + 1, 5)}"]
                places = [tuple((x0 + w * (0.02 + 0.96 * u), y0 + h * (0.06 + 0.88 * v)) for u, v in spot) for spot in spots]
                late = np.clip(1 - share * 2, 0, 1)
                pale = np.where(corners[:, 2] < 0.21 * size, 0.0, TOOTH_LIGHT[min(ring, 4)])
                made.append(body(m.world(roots[0] + corners @ ways[0].T), m.world(roots[1] + corners @ ways[1].T), faces, places, m.world(root), late=late,
                                 ring=ring, pale=pale, fold=late))
    return made


def set_on(piece: Body, m: Mouth, turn, share, size, spin=0.0, sink=0.0, sway=0.0) -> Body:
    """A finished piece that looks along +Z, set on a mouth's skin. It goes with the skin when the mouth moves."""
    made = []
    for k in (0, 1):
        at, off = (np.asarray(m.place([turn], [share], lift)[k][0]) for lift in (0.0, 2.0))
        way = off - at
        f = turned(way, (np.sin(spin), 0.0, np.cos(spin)))
        made.append(m.world(at - f[:, 2] * sink + size * piece.open @ f.T))
    return body(made[0], made[1], piece.faces, piece.places, late=max(0.0, 1 - share * 2), sway=sway * piece.along**1.4, phase=m.rng.random(),
                glow=piece.glow, fold=piece.fold)


def mouth(plan: MouthPlan, seed: int) -> Body:
    m = Mouth(plan, seed)
    parts, rng = [mouth_skin(m), *mouth_teeth(m)], np.random.default_rng(seed + 700)
    for k in range(plan.feelers):
        turn = 2 * np.pi * (k + rng.uniform(0.1, 0.9)) / plan.feelers
        long = rng.uniform(0.35, 0.95) * plan.size
        parts.append(set_on(feeler(rng, long, 0.055 * plan.size), m, turn, rng.uniform(0.54, 0.62), 1.0, rng.uniform(-2, 2), 2.0, 1.0))
    taken: list[tuple[float, float]] = []
    while len(taken) < plan.eyes:
        # MOST EYES SIT ON THE UPPER SIDE, which is what the game's camera sees.
        turn, share = rng.normal(np.pi / 2, 0.75), rng.uniform(0.61, 0.90)
        if all(np.hypot(turn - a, (share - b) * 5) > 0.42 for a, b in taken):
            size = plan.size * (0.115 if not taken else rng.uniform(0.035, 0.075))
            parts.append(set_on(small_eye(seed * 10 + len(taken), rng.uniform(0.45, 1.0), True), m, turn, share, size, rng.uniform(-0.7, 0.7), size * 0.15))
            taken.append((turn, share))
    return join(parts)


EDGE = 100.0  # the radius of the hole whose edge bites


def edge_teeth(seed: int, columns=44) -> Body:
    """The edge of a hole in the floor that bites: a black gum, and two closed rings of teeth on it.

    OPEN the teeth hang down inside the hole, where one does not see them; SHUT they stand out over it towards its middle.
    The pivot is the hole's middle at the height of the floor. Each tooth bites a little before or after the next.
    """
    rng = np.random.default_rng(seed + 1100)
    p = rng.uniform(0, 6.28, 4)

    def rim(turn):
        return EDGE * (1 + 0.030 * np.sin(3 * turn + p[0]) + 0.022 * np.sin(5 * turn + p[1]) + 0.012 * np.sin(9 * turn + p[2]))

    # THE GUM, from the hole's wall over the edge to the floor: how far out from the edge, how high, and where in the picture.
    line = ((-3, -26, 0.40), (-5, -9, 0.45), (0, 3.5, 0.50), (9, 3.0, 0.54), (19, -3, 0.60))
    turn = 2 * np.pi * np.arange(columns) / columns
    corners = np.array([((rim(a) + out) * np.cos(a), (rim(a) + out) * np.sin(a), high * (1 + 0.25 * np.sin(4 * a + p[3]) * (high > 0))) for out, high, _ in line for a in turn])
    x0, y0, wide, high_ = BOXES["mouth"]
    faces, places = [], []
    for i in range(len(line) - 1):
        for j in range(columns):
            n = (j + 1) % columns
            faces.append((i * columns + j, (i + 1) * columns + j, (i + 1) * columns + n, i * columns + n))
            u, v = [x0 + wide * k / columns for k in (j, j + 1)], [y0 + high_ * line[k][2] for k in (i, i + 1)]
            places.append(((u[0], v[0]), (u[0], v[1]), (u[1], v[1]), (u[1], v[0])))
    parts = [body(corners, corners, faces, places, fold=np.repeat((1.0, 0.4, 0, 0, 0), columns))]
    for ring, (count, long, high, sides, rows) in enumerate(((36, 44.0, -1.0, 4, 3), (32, 30.0, -9.0, 3, 2))):
        for k in range(count):
            a = 2 * np.pi * (k + 0.5 * ring + rng.uniform(-0.16, 0.16)) / count
            inward = -np.array((np.cos(a), np.sin(a), 0.0))
            size = long * rng.uniform(0.68, 1.22)
            root = -inward * (rim(a) - 1) + (0, 0, high)
            slip = rng.normal(0, 0.08, 3)
            tooth_corners, tooth_faces, spots = tooth(sides, STOPS[rows], rng.uniform(0, 6.28))
            tooth_corners = tooth_corners * (rng.uniform(0.9, 1.25), rng.uniform(0.9, 1.25), 1.0) * size
            hidden, out = turned(inward * 0.12 - (0, 0, 1.0) + slip, inward), turned(inward * 0.86 + (0, 0, 0.50 - 0.25 * ring) + slip, inward - (0, 0, 1.0))
            tx, ty, tw, th = BOXES[f"tooth_{ring + 1}"]
            tooth_places = [tuple((tx + tw * (0.02 + 0.96 * u), ty + th * (0.06 + 0.88 * v)) for u, v in spot) for spot in spots]
            parts.append(body(root + tooth_corners @ hidden.T, root + tooth_corners @ out.T, tooth_faces, tooth_places, root, late=rng.random(), ring=ring,
                              pale=np.where(tooth_corners[:, 2] < 0.21 * size, 0.0, TOOTH_LIGHT[ring])))
    return join(parts)


def fine_mouth(plan: MouthPlan, seed: int, around=1500, down=900):
    """The same skin with all its folds, warts and veins, only to be photographed: corners, faces and what its look reads."""
    m = Mouth(plan, seed)
    share = np.linspace(0, 1, down)
    turn = np.linspace(0, 2 * np.pi, around, endpoint=False)
    s, t = (x.ravel() for x in np.meshgrid(share, turn, indexing="ij"))
    inside, rim = 1 - step(s, 0.44, 0.52), np.exp(-(((s - 0.54) / 0.085) ** 2))
    outside = 1 - inside
    ring = np.stack((np.cos(t) * 100, np.sin(t) * 100, s * 380), -1)
    # FOLDS run across the lip into the mouth, each its own width, and die out down the outside. Between them the skin is crumpled.
    folds = ridges(ring * (1, 1, 0.16) + 3 * np.sin(ring[:, ::-1] / 17), 13.0, 3, 2)
    sinew = ridges(ring * (1, 1, 0.45) + 9 * np.sin(ring[:, ::-1] / 23), 21.0, 8, 3)
    crumpled = ridges(ring * (1, 1, 0.7) + 4 * np.sin(ring[:, ::-1] / 11), 7.5, 14, 3)
    rings_ = np.sin(s * 118 + 1.6 * np.sin(3 * t + 1) + noise(ring, 30, 4) * 2)
    creased, torn = m.marks(t, m.creases, 0.45) * np.exp(-(((s - 0.55) / 0.12) ** 2)), m.marks(t, m.tears, 0.55) * np.exp(-(((s - 0.51) / 0.09) ** 2))
    # NOT EVERYWHERE ALIKE: here the folds are deep, there the skin is nearly smooth.
    strong = step(noise(ring, 38, 23), -0.25, 0.30) * 0.8 + 0.2
    lift = 2.6 * (folds - 0.62) * (0.35 + rim) * strong + 3.4 * (sinew - 0.62) * outside + 2.1 * (crumpled - 0.62) + 1.0 * rings_ * inside - 2.2 * creased - 2.6 * torn
    # THE GUM swells in uneven beads where the first two rings of teeth stand.
    gum = sum(np.exp(-(((s - m.share_at(deep_)) / 0.016) ** 2)) for deep_ in (plan.teeth[0][1] + 1, plan.teeth[1][1]))
    gums = sum(np.exp(-(((s - m.share_at(row[1])) / 0.014) ** 2)) for row in plan.teeth)
    lift += gum * (2.0 + 1.6 * np.sin(26 * t + 2.0 * np.sin(3 * t + 1)))
    # WARTS of every size sit outside in groups.
    rng = np.random.default_rng(seed + 900)
    warts = np.zeros(len(s))
    for _ in range(300):
        a, b = rng.uniform(0, 2 * np.pi), 0.54 + 0.42 * rng.beta(1.2, 1.7)
        if noise(np.array([(np.cos(a) * 100, np.sin(a) * 100, b * 380)]), 60, 12)[0] < -0.12:
            continue
        size = 1.6 + 5.2 * rng.random() ** 2.5
        gap = (t - a + np.pi) % (2 * np.pi) - np.pi
        r, _ = m.way(b)
        far = np.hypot(gap * r, (s - b) * 2 * (m.long - m.crest)) / size
        near = far < 2.2
        warts[near] = np.maximum(warts[near], size * 0.62 * np.exp(-(far[near] ** 2) * 1.3))
    lift += warts
    cuts = np.clip(0.52 - np.minimum(np.minimum(folds + 0.35 * (1 - rim * strong), sinew + 0.3 * inside), crumpled + 0.12), 0, 1) + 0.35 * np.maximum(creased, torn)
    ridge = step(np.maximum(folds * (0.6 + 0.4 * rim), np.maximum(sinew * outside, crumpled * 0.9)), 0.66, 0.90)
    fine, _ = m.place(t, s, lift * plan.size / 100)
    deep = np.clip((0.5 - s) * 2, 0, 1) * inside
    faces = _grid(down, around)
    layers = {"open": np.clip(1 - 1.7 * cuts - 0.80 * deep**0.8, 0, 1), "rim": rim * 0.8 + 0.3 * np.clip(warts / 1.6, 0, 1), "throat": throat_light(deep) * (1 - 0.8 * np.clip(gums, 0, 1)),
              "inside": inside, "wet": np.clip(ridge + np.clip(warts / 1.6, 0, 1) + gum, 0, 1)}
    return fine, faces, layers, m


def _grid(rows, columns):
    r, c = np.meshgrid(np.arange(rows - 1), np.arange(columns), indexing="ij")
    a, b = r * columns + c, r * columns + (c + 1) % columns
    return np.stack((a, a + columns, b + columns, b), -1).reshape(-1, 4)


# an arm --------------------------------------------------------------------------------------------------------------------

ARM_LONG, ARM_THICK = 300.0, 13.0


def arm_thickness(along, seed=0):
    """How thick an arm is along its length: a swollen root, unequal muscles, and an end drawn out to a point."""
    t = np.asarray(along, float)
    p = np.random.default_rng(seed + 40).uniform(0, 6.28, 3)
    lumps = 1 + 0.10 * np.sin(t * 11 + p[0]) + 0.07 * np.sin(t * 27 + p[1]) + 0.04 * np.sin(t * 61 + p[2])
    return ARM_THICK * (1 - 0.955 * t**1.12) * lumps * (1 + 0.55 * np.exp(-t / 0.045))


def arm_place(turn, along, seed, lift=0.0, long=ARM_LONG, thick=1.0):
    """A point on a straight arm. `turn` 0 is the side the suckers are on, towards +X, which is a little flat."""
    turn, along = np.broadcast_arrays(np.asarray(turn, float), np.asarray(along, float))
    r = arm_thickness(along, seed) * thick
    p = np.random.default_rng(seed + 41).uniform(0, 6.28, 3)
    r = r * (1 - 0.15 * np.exp(-((((turn + np.pi) % (2 * np.pi) - np.pi) / 0.75) ** 2)) + 0.05 * np.sin(2 * turn + p[0] + along * 7))
    # IT IS NEVER QUITE STRAIGHT.
    aside = r[..., None] * np.stack((np.sin(along * 9 + p[1]), np.sin(along * 7 + p[2])), -1) * 0.34 * step(along, 0, 0.15)[..., None]
    r = r + lift
    return np.stack((r * np.cos(turn) + aside[..., 0], r * np.sin(turn) + aside[..., 1], along * long), -1)


def arm(seed: int, long=ARM_LONG, thick=1.0, sides=9, rows=40, box="arm") -> Body:
    along = np.linspace(0, 1, rows)
    # THE SEAM OF THE PICTURE lies where the suckers are not, at half a turn, so a corner must stand there.
    first = 0.5 * (sides % 2)
    turn = 2 * np.pi * (np.arange(sides) + first) / sides
    t, a = (x.ravel() for x in np.meshgrid(along, turn, indexing="ij"))
    corners = arm_place(a, t, seed, 0.0, long, thick)
    x0, y0, wide, high = BOXES[box]
    faces, places = [], []
    for i in range(rows - 1):
        for j in range(sides):
            n = (j + 1) % sides
            faces.append((i * sides + j, i * sides + n, (i + 1) * sides + n, (i + 1) * sides + j))
            v = (np.array((j, j + 1)) + first) / sides
            v = v + (0.5 if v[0] < 0.5 - 1e-9 else -0.5)
            u = x0 + wide * (0.003 + 0.994 * along[[i, i + 1]])
            w = y0 + high * (0.03 + 0.94 * v)
            places.append(((u[0], w[0]), (u[0], w[1]), (u[1], w[1]), (u[1], w[0])))
    return body(corners, corners, faces, places, sway=t**1.5, along=t)


CLAW = 0.08  # which share of the lash is claw


def lash(seed: int, long=ARM_LONG, sides=7, rows=44) -> Body:
    """The Void's whip: a thin arm, straight along +Z like the others, with a claw of bone as its last part."""
    skin = arm(seed, long * (1 - CLAW), 0.31, sides, rows)
    # IT DOES NOT RUN OUT TO A POINT but ends as thick as the claw's root, in a small swelling round it.
    t = skin.along
    middle = _middles(skin, sides)
    round_ = skin.open[:, :2] - middle
    round_ /= np.maximum(np.linalg.norm(round_, axis=1, keepdims=True), 1e-9)
    own = np.linalg.norm(skin.open[:, :2] - middle, axis=1)
    thick = np.maximum(own, 1.30 + 1.15 * np.exp(-(((t - 0.975) / 0.022) ** 2)) - 0.5 * step(t, 0.985, 1.0))
    skin.open[:, :2] = middle + round_ * thick[:, None]
    skin.shut, skin.along = skin.open, t * (1 - CLAW)
    corners, faces, spots = tooth(6, (0, 0.12, 0.3, 0.5, 0.7, 0.87))
    corners = grown_out(corners)
    size = long * CLAW * 1.12
    # THE CLAW HOOKS toward the suckers' side, more than a tooth does.
    hook = np.stack((corners[:, 1] + 0.30 * corners[:, 2] ** 2.2, -corners[:, 0], corners[:, 2]), 1) * (size, size, size)
    hook += (*middle[-1], long * (1 - CLAW * 1.12))
    x0, y0, w, h = BOXES["tooth_1"]
    places = [tuple((x0 + w * (0.02 + 0.96 * u), y0 + h * (0.06 + 0.88 * v)) for u, v in spot) for spot in spots]
    claw = body(hook, hook, faces, places, along=np.clip(hook[:, 2] / long, 0, 1), sway=1.0, pale=(corners[:, 2] > 0.21).astype(float))
    return join([skin, claw])


def _middles(one: Body, sides):
    """The middle of the ring that each corner stands on."""
    rings_ = one.open[:, :2].reshape(-1, sides, 2)
    return np.repeat(rings_.mean(1), sides, axis=0)


# the whip's handle ------------------------------------------------------------------------------------------------------------
#
# It is for every Cataclysm, so nothing of the Void is on it: worn leather wound round wood, an iron collar and an iron knob.

HANDLE_FROM, HANDLE_TO = -11.0, 19.0  # the hand grips at nought; the lash leaves at the far end


def handle_thickness(x):
    """How thick the handle is, from the knob over the grip to the collar the lash comes out of."""
    at = (-11.0, -10.7, -9.6, -8.2, -7.4, -7.0, -6.2, -3.0, 1.0, 5.5, 8.4, 8.8, 9.6, 10.3, 10.8, 13.5, 16.4, 16.8, 17.8, 18.5, 19.0)
    r = (0.3, 1.25, 1.95, 1.85, 1.25, 1.65, 1.42, 1.50, 1.72, 1.55, 1.38, 1.80, 1.95, 1.80, 1.30, 1.22, 1.12, 1.42, 1.45, 1.20, 0.80)
    return np.interp(x, at, r)


def handle_place(turn, share, lift=0.0):
    turn, share = np.broadcast_arrays(np.asarray(turn, float), np.asarray(share, float))
    x = HANDLE_FROM + (HANDLE_TO - HANDLE_FROM) * share
    r = handle_thickness(x)
    # HAND-MADE: the knob is hammered, the grip is worn on one side and the whole is a little bent.
    iron = (x < -7.2) | ((x > 8.5) & (x < 10.6)) | (x > 16.5)
    r = r * np.where(iron, 1 + 0.045 * np.sin(3 * turn + 1.3 * x) + 0.03 * np.sin(5 * turn + 1), 1 - 0.07 * np.cos(turn - 0.6) * np.exp(-((x / 4.5) ** 2))) + lift
    return np.stack((x, r * np.cos(turn), r * np.sin(turn) + 0.22 * np.sin((x + 11) / 9.5)), -1), iron


def handle(seed=1, sides=9) -> Body:
    """The seed changes nothing yet: there is one handle."""
    stops = (np.array((-11, -10.7, -9.6, -8.2, -7.4, -7.0, -6.2, -3.0, 1.0, 5.5, 8.4, 8.8, 9.6, 10.3, 10.8, 13.5, 16.4, 16.8, 17.8, 18.5, 19.0)) - HANDLE_FROM) / (HANDLE_TO - HANDLE_FROM)
    return handle_skin(stops, sides)


def handle_skin(stops, sides) -> Body:
    return _rod(handle_place, "handle", stops, sides)


def _rod(place, box, stops, sides) -> Body:
    """A rod along +X whose picture runs once along the box."""
    turn = 2 * np.pi * np.arange(sides) / sides
    t, a = (x.ravel() for x in np.meshgrid(stops, turn, indexing="ij"))
    corners, _ = place(a, t)
    x0, y0, wide, high = BOXES[box] if isinstance(box, str) else box
    faces, places = [], []
    for i in range(len(stops) - 1):
        for j in range(sides):
            n = (j + 1) % sides
            faces.append((i * sides + j, i * sides + n, (i + 1) * sides + n, (i + 1) * sides + j))
            u = [x0 + wide * (0.006 + 0.988 * stops[k]) for k in (i, i + 1)]
            v = [y0 + high * (0.05 + 0.90 * k / sides) for k in (j, j + 1)]
            places.append(((u[0], v[0]), (u[0], v[1]), (u[1], v[1]), (u[1], v[0])))
    return body(corners, corners, faces, places, along=t)


def fine_handle(around=400, down=1700):
    """The leather's windings, its stitches worn flat by the hand, and the hammer's marks on the iron, to be photographed."""
    t, a = (x.ravel() for x in np.meshgrid(np.linspace(0, 1, down), np.linspace(0, 2 * np.pi, around, endpoint=False), indexing="ij"))
    _, iron = handle_place(a, t)
    x = HANDLE_FROM + (HANDLE_TO - HANDLE_FROM) * t
    at = np.stack((x, 1.6 * np.cos(a), 1.6 * np.sin(a)), -1)
    # STRIPS OF LEATHER, one over the edge of the next, no two of one width.
    wound = x / 1.15 + a / (2 * np.pi) + 0.10 * np.sin(x * 1.9) + 0.05 * noise(at, 1.2, 3)
    strip = wound % 1.0
    worn_flat = np.exp(-((x / 5.0) ** 2)) * (0.6 + 0.4 * np.cos(a - 0.6))
    edge = np.exp(-((np.minimum(strip, 1 - strip) / 0.10) ** 2))
    leather = 0.10 * strip**0.7 - 0.10 * edge * (1 - 0.45 * worn_flat) + 0.025 * (ridges(at, 0.35, 5, 2) - 0.6)
    dents = 0.05 * noise(at, 0.8, 8) + 0.035 * noise(at, 0.3, 9)
    lift = np.where(iron, dents, leather)
    corners, _ = handle_place(a, t, lift)
    layers = {"open": np.where(iron, 1.0, 1 - 0.85 * edge), "rim": np.where(iron, np.clip(dents * 9 + 0.35, 0, 1), worn_flat), "iron": iron.astype(float)}
    return corners, _grid(down, around)[:, ::-1], layers


# the whip's own lash, and the wand: for every Cataclysm ------------------------------------------------------------------------

PLAIT_TURN = 34.0  # how many centimetres of the plaited leather the picture holds; it runs to and fro along the lash


def plait(seed=1, long=ARM_LONG, sides=6, rows=46) -> Body:
    """The lash of worn leather, straight along +Z like an arm so that the same movement bends it. Its last part is a loose cord."""
    along = np.linspace(0, 1, rows)
    turn = 2 * np.pi * np.arange(sides) / sides
    t, a = (x.ravel() for x in np.meshgrid(along, turn, indexing="ij"))
    p = np.random.default_rng(seed + 1300).uniform(0, 6.28, 3)
    r = np.interp(t, (0, 0.05, 0.80, 0.86, 0.875, 0.89, 0.99, 1), (1.35, 1.20, 0.52, 0.45, 0.72, 0.32, 0.20, 0.05)) * (1 + 0.06 * np.sin(t * 90 + p[0]))
    corners = np.stack((r * np.cos(a) + 0.5 * np.sin(t * 13 + p[1]), r * np.sin(a) + 0.4 * np.sin(t * 9 + p[2]), t * long), -1)
    x0, y0, wide, high = BOXES["plait"]
    faces, places = [], []
    for i in range(rows - 1):
        # TO AND FRO, always the whole way between two rings, so that no face runs past the picture's end.
        step_ = max(1, round(PLAIT_TURN / (long / (rows - 1))))
        far = [abs((k + step_) % (2 * step_) - step_) / step_ for k in (i, i + 1)]
        for j in range(sides):
            n = (j + 1) % sides
            faces.append((i * sides + j, i * sides + n, (i + 1) * sides + n, (i + 1) * sides + j))
            u, v = [x0 + wide * (0.01 + 0.98 * k) for k in far], [y0 + high * (0.05 + 0.90 * k / sides) for k in (j, j + 1)]
            places.append(((u[0], v[0]), (u[0], v[1]), (u[1], v[1]), (u[1], v[0])))
    return body(corners, corners, faces, places, sway=t**1.5, along=t)


def plait_place(turn, share, lift=0.0):
    r = 1.0 + lift
    return np.stack((PLAIT_TURN * share, r * np.cos(turn), r * np.sin(turn)), -1), None


def fine_plait(around=300, down=2000):
    """Four strands over and under each other, cracked and rubbed."""
    t, a = (x.ravel() for x in np.meshgrid(np.linspace(0, 1, down), np.linspace(0, 2 * np.pi, around, endpoint=False), indexing="ij"))
    x = PLAIT_TURN * t
    one, two = (2 * a / (2 * np.pi) + x / 3.1) % 1.0, (2 * a / (2 * np.pi) - x / 3.1) % 1.0
    up = [np.sin(np.pi * k) ** 0.7 for k in (one, two)]
    over = np.sin(2 * np.pi * (x / 3.1 * 2)) * 0.18
    lift = 0.24 * np.maximum(up[0] * 0.85 + over * up[0], up[1] * 0.85 - over * up[1])
    at = np.stack((x, np.cos(a), np.sin(a)), -1)
    cracks = ridges(at * (1, 1.4, 1.4), 0.42, 15, 3)
    lift = lift + 0.035 * (cracks - 0.6)
    corners, _ = plait_place(a, t, lift - 0.12)
    return corners, _grid(down, around)[:, ::-1], {"open": step(lift, 0.05, 0.17), "rim": step(lift, 0.15, 0.24), "iron": np.zeros(len(t))}


WAND_FROM, WAND_TO = -9.0, 31.0
WAND_STOPS = (-9.0, -8.7, -7.4, -6.2, -5.4, -4.4, -2.0, 1.0, 4.0, 6.4, 6.9, 8.6, 9.2, 11.5, 14.0, 16.0, 18.5, 21.5, 24.0, 24.6, 26.0, 27.5, 29.4, 31.0)
WAND_THICK = (0.2, 0.85, 1.25, 1.05, 0.80, 0.98, 1.10, 1.18, 1.05, 0.95, 1.32, 1.28, 0.90, 0.84, 1.02, 0.78, 0.72, 0.66, 0.62, 0.88, 0.72, 0.52, 0.30, 0.03)


def wand_place(turn, share, lift=0.0):
    """A crooked branch of dark wood with an iron band above the grip and another that holds a splinter of bone at the tip."""
    turn, share = np.broadcast_arrays(np.asarray(turn, float), np.asarray(share, float))
    x = WAND_FROM + (WAND_TO - WAND_FROM) * share
    iron = ((x > 6.6) & (x < 8.9)) | ((x > 24.2) & (x < 25.6))
    bone_ = x >= 25.6
    r = np.interp(x, WAND_STOPS, WAND_THICK)
    r = r * np.where(iron, 1 + 0.04 * np.sin(3 * turn + x), 1 + 0.10 * np.sin(2 * turn + 0.45 * x) + 0.07 * np.sin(3 * turn - 0.7 * x + 1)) + lift
    # IT GREW and was not turned on a lathe: it goes aside at each knot.
    off_y, off_z = 0.55 * np.sin(x / 5.1 + 0.4) + 0.25 * np.sin(x / 2.3), 0.70 * np.sin(x / 7.3 + 2.0) + 0.20 * np.sin(x / 2.9 + 1)
    return np.stack((x, r * np.cos(turn) + off_y, r * np.sin(turn) + off_z), -1), (iron, bone_)


def wand(sides=7) -> Body:
    return _rod(wand_place, "wand", (np.array(WAND_STOPS) - WAND_FROM) / (WAND_TO - WAND_FROM), sides)


def fine_wand(around=360, down=2000):
    t, a = (x.ravel() for x in np.meshgrid(np.linspace(0, 1, down), np.linspace(0, 2 * np.pi, around, endpoint=False), indexing="ij"))
    _, (iron, bone_) = wand_place(a, t)
    x = WAND_FROM + (WAND_TO - WAND_FROM) * t
    at = np.stack((x, np.cos(a), np.sin(a)), -1)
    grain = ridges(at * (0.13, 1, 1) + 0.05 * np.sin(at[:, ::-1] * 3), 0.36, 21, 3)
    knots = np.zeros(len(t))
    for where, side, size in ((-3.2, 1.1, 0.55), (3.1, 4.0, 0.45), (13.8, 2.2, 0.70), (19.4, 5.1, 0.40)):
        far = np.hypot(x - where, (a - side + np.pi) % (2 * np.pi) - np.pi) / size
        knots = np.maximum(knots, np.exp(-((far - 0.8) ** 2) / 0.10))
    dents = 0.035 * noise(at, 0.7, 8)
    lift = np.where(iron, dents, np.where(bone_, 0.05 * (grain - 0.6), 0.15 * (grain - 0.62) + 0.10 * knots))
    corners, _ = wand_place(a, t, lift)
    dark = np.clip(0.55 - grain, 0, 1) * ~iron
    return corners, _grid(down, around)[:, ::-1], {"open": np.clip(1 - 2.0 * dark, 0, 1), "rim": np.where(iron, np.clip(dents * 12 + 0.35, 0, 1), step(grain, 0.6, 0.85)),
                                                 "iron": iron.astype(float), "tip": bone_.astype(float)}


def feeler(rng, long, thick) -> Body:
    """A short arm that is bent for good, to be set on a skin."""
    made = arm(int(rng.integers(1, 9)), long, thick / ARM_THICK, 4, 7)
    low, middle, tip = rng.uniform(-40, 40), rng.uniform(-70, 70), rng.uniform(-120, 120)
    made.open = made.shut = bent(made.open, made.along, long, low, middle, tip)
    return made


def turning(along, low, middle, tip):
    """How many degrees an arm has turned at each place, when its three parts turn by `low`, `middle` and `tip`."""
    s = np.asarray(along, float)
    return low * step(s, 0.0, 0.45) + middle * step(s, 0.28, 0.75) + tip * step(s, 0.60, 1.0)


STEPS = 16


def bent(corners, along, long, low, middle, tip, grown=1.0, reach=1.0, axis="z"):
    """The arm with its three parts turned towards its suckers. The same steps stand in the game's material.

    `grown` below 1 leaves the root's part below the floor, so that an arm comes out with its tip first. A corner at the tip
    end keeps its place to the end's own directions, so a mouth can sit there. More than a full turn winds beside itself.
    """
    p = np.asarray(corners, float)
    if axis == "x":
        p = np.stack((-p[:, 2], p[:, 1], p[:, 0]), 1)
    out = np.maximum(np.asarray(along, float) - (1 - grown), 0.0)
    under = np.minimum(np.asarray(along, float) - (1 - grown), 0.0) * long * reach
    x, z = np.zeros(len(p)), under
    for k in range(STEPS):
        a = np.radians(turning(out * (k + 0.5) / STEPS, low, middle, tip))
        x, z = x + np.sin(a) * out * long * reach / STEPS, z + np.cos(a) * out * long * reach / STEPS
    a = np.radians(turning(out, low, middle, tip))
    off_z = p[:, 2] - np.asarray(along, float) * long
    beside = p[:, 1] + np.sign(a) * 0.09 * long * np.maximum(np.abs(a) / (2 * np.pi) - 0.55, 0.0)
    made = np.stack((x + p[:, 0] * np.cos(a) + off_z * np.sin(a), beside, z - p[:, 0] * np.sin(a) + off_z * np.cos(a)), 1)
    return np.stack((made[:, 2], made[:, 1], -made[:, 0]), 1) if axis == "x" else made


def fine_arm(seed=1, around=260, down=2600):
    """The arm with its suckers in two rows that do not run evenly, to be photographed."""
    along, turn = np.linspace(0, 1, down), np.linspace(-np.pi, np.pi, around, endpoint=False)
    t, a = (x.ravel() for x in np.meshgrid(along, turn, indexing="ij"))
    r = arm_thickness(t, seed)
    under = np.exp(-((a / 0.95) ** 2))
    skin = np.stack((np.cos(a) * r, np.sin(a) * r, t * ARM_LONG), -1)
    grooves = ridges(skin * (1, 1, 0.30) + 1.5 * np.sin(skin[:, ::-1] / 9), 7.0, 5, 3)
    rings_ = ridges(np.stack((a * 1.2, np.zeros_like(a), t * ARM_LONG / 3.2 + np.sin(a * 2)), -1), 1.0, 9, 2)
    crumpled = ridges(skin * (1, 1, 0.55) + 1.2 * np.sin(skin[:, ::-1] / 5), 3.4, 11, 3)
    lift = r * (0.17 * (grooves - 0.6) * (1 - 0.6 * under) + 0.06 * (rings_ - 0.6) + 0.07 * (crumpled - 0.6))
    rng = np.random.default_rng(seed + 60)
    warts, cup, edge = np.zeros(len(t)), np.zeros(len(t)), np.zeros(len(t))
    for _ in range(260):
        b, c = rng.random() ** 0.8 * 0.9, rng.uniform(1.2, 2 * np.pi - 1.2)
        size = arm_thickness(b, seed) * (0.05 + 0.16 * rng.random() ** 2)
        gap = (a - c + np.pi) % (2 * np.pi) - np.pi
        far = np.hypot(gap * r, (t - b) * ARM_LONG) / size
        near = far < 2.2
        warts[near] = np.maximum(warts[near], 0.45 * size * np.exp(-1.3 * far[near] ** 2))
    place, k = 0.035, 0
    while place < 0.955:
        here = float(arm_thickness(place, seed))
        size = here * 0.50 * rng.uniform(0.46, 1.22)
        off = (0.45 if k % 2 else -0.45) + rng.normal(0, 0.05)
        if rng.random() > 0.05:
            far = np.hypot((t - place) * ARM_LONG, (a - off) * r) / size
            near = far < 2
            if rng.random() < 0.16:
                # TORN: a piece of its edge is gone, and the rest hangs aside.
                side_ = np.arctan2((a - off) * r, (t - place) * ARM_LONG)
                gone = step(np.cos(side_ - rng.uniform(0, 6.28)), 0.35, 0.75)
                far = far + 0.75 * gone + 0.16 * np.sin(3 * side_)
                near = far < 2
            lift[near] += size * (0.46 * np.exp(-(((far[near] - 0.78) / 0.22) ** 2)) - 0.42 * np.exp(-((far[near] / 0.52) ** 2)))
            cup = np.maximum(cup, np.exp(-((far / 0.50) ** 4)))
            edge = np.maximum(edge, np.exp(-(((far - 0.80) / 0.20) ** 2)))
        place += size * 1.18 / ARM_LONG
        k += 1
    lift += warts * (1 - np.maximum(cup, edge))
    cuts = np.clip(0.52 - np.minimum(grooves, crumpled + 0.10), 0, 1) * (1 - 0.7 * under)
    layers = {"open": np.clip(1 - 1.5 * cuts - 0.75 * cup, 0, 1), "rim": np.clip(0.95 * edge + 0.25 * np.clip(warts, 0, 1), 0, 1),
              "throat": np.zeros(len(t)), "inside": np.zeros(len(t)), "cup": cup, "edge": edge * (1 - cup),
              "wet": np.clip(step(np.maximum(grooves, 0.9 * crumpled), 0.66, 0.90) + np.clip(warts, 0, 1) + edge, 0, 1)}
    return arm_place(a, t, seed, lift), _grid(down, around)[:, ::-1], layers


# an eye with two lids -----------------------------------------------------------------------------------------------------
#
# It looks along +X and is made with a ball of radius 1 about the middle. A lid's corner turns about the line from one corner
# of the eye to the other, so it slides over the ball and never cuts into it.

LID_WIDE, LID_UP, LID_DOWN = 60.0, 19.0, 30.0  # degrees from the middle to a corner, and to the two lids: the upper one hangs


def _lid_edge(turn, uneven=0.0):
    """How far from the middle the edge of the open eye is, in degrees up and in degrees to the side."""
    side, up = np.cos(turn), np.sin(turn)
    return LID_WIDE * side, np.where(up > 0, LID_UP, LID_DOWN) * np.sign(up) * np.abs(up) ** 0.85 * (1 + uneven * np.sin(3 * turn + 1.0)) + 5.0 * side


def lid_place(turn, share, seed, lift=0.0, flat=0.0):
    """A point of the lids and the flesh round them, and the degrees it turns until the eye is shut.

    `share` 0 lies under the lid's edge on the ball, 0.2 is the edge, 1 the far end: the back of the ball, or, with `flat`, the
    skin that the eye sits in.
    """
    turn, share = np.broadcast_arrays(np.asarray(turn, float), np.asarray(share, float))
    p = np.random.default_rng(seed + 20).uniform(0, 6.28, 4)
    side, up = _lid_edge(turn, 0.10)
    go = np.clip((share - 0.2) / 0.8, 0, 1)
    far = 176.0 if not flat else 88.0
    grow = go**0.9
    round_ = np.hypot(side, up)
    out = round_ + (far - round_) * grow
    side_way, up_way = side / round_, up / round_
    # THE FLESH IS THICK AT THE LID and folds once more behind it.
    thick = np.interp(share, (0, 0.10, 0.2, 0.30, 0.42, 0.55, 0.75, 1), (0.02, 0.06, 0.18, 0.27, 0.18, 0.29, 0.22, 0.10))
    # THE UPPER LID is a heavy fold that hangs over the edge, and a bag lies under the eye.
    thick = thick + 0.13 * np.clip(np.sin(turn), 0, 1) * np.exp(-(((share - 0.33) / 0.10) ** 2)) + 0.09 * np.clip(-np.sin(turn), 0, 1) * np.exp(-(((share - 0.50) / 0.10) ** 2))
    thick = thick * (0.80 if flat else 1.0)
    thick = thick * (1 + 0.26 * np.sin(2 * turn + p[0]) + 0.20 * np.sin(5 * turn + p[1]) + 0.13 * np.sin(9 * turn + p[2]))
    # CREASES run from the lid outward at uneven places, and between them the flesh hangs in bags.
    q = np.random.default_rng(seed + 21)
    creases = np.stack((np.cumsum(q.uniform(0.35, 1.15, 9)), q.uniform(0.05, 0.12, 9), q.uniform(0.3, 1.0, 9)), 1)
    thick = np.maximum(thick * (1 - 0.55 * Mouth.marks(turn, creases) * step(share, 0.18, 0.30)), 0.02) + lift
    b = np.radians(np.where(share < 0.2, out - (0.2 - share) * 40, out))
    r = 1 + thick
    point = np.stack((r * np.cos(b), r * np.sin(b) * side_way, r * np.sin(b) * up_way), -1)
    # The degrees are those of the edge's own height above the middle line; they die out toward the far end.
    rise = np.degrees(np.arctan2(np.sin(np.radians(round_)) * up_way, np.cos(np.radians(round_))))
    meet = -7.0 * np.cos(turn) ** 2 * 0 - 9.0 + 4.0 * np.sin(turn * 0 + np.cos(turn) * 2.6)
    lid = (rise - meet) * (1 - step(share, 0.22, 0.85))
    if flat:
        # ON A SKIN: what is behind the ball's middle spreads out over the skin instead of closing round the ball.
        away = step(share, 0.45, 1.0)
        spread = 1.0 + 0.95 * away * (1 + 0.18 * np.sin(3 * turn + p[2]) + 0.12 * np.sin(4 * turn + p[3]))
        point = np.stack((point[..., 0] * (1 - away) + (-0.38 + lift) * away, point[..., 1] * spread, point[..., 2] * spread), -1)
    return point, lid


def _lids(turns, shares, seed, flat=0.0) -> Body:
    turn = 2 * np.pi * np.arange(turns) / turns
    s, t = (x.ravel() for x in np.meshgrid(shares, turn, indexing="ij"))
    corners, lid = lid_place(t, s, seed, 0.0, flat)
    x0, y0, wide, high = BOXES["lids"]
    faces, places = [], []
    for i in range(len(shares) - 1):
        for j in range(turns):
            n = (j + 1) % turns
            faces.append((i * turns + j, (i + 1) * turns + j, (i + 1) * turns + n, i * turns + n))
            u, v = x0 + wide * (0.01 + 0.98 * np.array((j, j + 1)) / turns), y0 + high * (0.01 + 0.98 * np.array((shares[i], shares[i + 1])))
            places.append(((u[0], v[0]), (u[0], v[1]), (u[1], v[1]), (u[1], v[0])))
    # A LID is what moves; the flesh behind it stays.
    part = np.where(np.abs(lid) < 0.5, 0, np.where(lid > 0, 2, 3))
    return body(corners, about_y(corners, lid), faces, places, lid=lid, part=part, fold=1 - step(s, 0.02, 0.17))


BALL_SHOWN = 105.0  # degrees of the ball that the picture holds


def _ball(turns, rings_) -> Body:
    corners, spots = [(1.0, 0, 0)], [(0.0, 0.0)]
    for b in rings_:
        for k in range(turns):
            a = 2 * np.pi * k / turns
            far = np.radians(b)
            corners.append((np.cos(far), np.sin(far) * np.cos(a), np.sin(far) * np.sin(a)))
            spots.append((b / BALL_SHOWN * np.cos(a), b / BALL_SHOWN * np.sin(a)))
    faces = [(0, 1 + k, 1 + (k + 1) % turns) for k in range(turns)]
    for i in range(len(rings_) - 1):
        for k in range(turns):
            n = (k + 1) % turns
            faces.append((1 + i * turns + k, 1 + (i + 1) * turns + k, 1 + (i + 1) * turns + n, 1 + i * turns + n))
    x0, y0, wide, high = BOXES["eyeball"]
    places = [tuple((x0 + wide * (0.5 + 0.49 * spots[i][0]), y0 + high * (0.5 + 0.49 * spots[i][1])) for i in face) for face in faces]
    shown = np.r_[0.0, np.repeat(rings_, turns)]
    return body(corners, corners, faces, places, part=1.0, glow=1 - step(shown, IRIS - 9, IRIS))


IRIS = 32.0  # degrees from the middle to the iris's edge


def film_place(along, up, lift=0.0):
    """The thin second lid: a shell close to the ball. While the eye is open it lies in the flesh at the side of +y."""
    round_ = np.radians(FILM_FROM + FILM_WIDE * np.asarray(along, float))
    high = np.radians(52.0 * np.asarray(up, float))
    r = 1.010 + lift
    return np.stack((r * np.cos(high) * np.cos(round_), r * np.cos(high) * np.sin(round_), r * np.sin(high)), -1)


FILM_FROM, FILM_WIDE = 66.0, 126.0


def _film(columns=8, rows=5) -> Body:
    u, v = np.meshgrid(np.linspace(0, 1, columns), np.linspace(-1, 1, rows), indexing="ij")
    # ITS EDGE is hollow, so it comes over the ball like a tide and not like a door.
    corners = film_place(np.maximum(u.ravel(), 0.0) + 0.05 * (1 - u.ravel()) * (1 - v.ravel() ** 2), v.ravel())
    x0, y0, wide, high = BOXES["film"]
    faces = [(i * rows + j, (i + 1) * rows + j, (i + 1) * rows + j + 1, i * rows + j + 1) for i in range(columns - 1) for j in range(rows - 1)]
    spot = np.stack((x0 + wide * (0.02 + 0.96 * u.ravel()), y0 + high * (0.05 + 0.90 * (v.ravel() + 1) / 2)), 1)
    return body(corners, corners, faces, [tuple(tuple(spot[k]) for k in face) for face in faces], part=4.0, lid=FILM_FROM + 64.0)


def fine_film(columns=700, rows=170):
    """Skin so thin that its vessels show, wrinkled across."""
    u, v = (x.ravel() for x in np.meshgrid(np.linspace(0, 1, columns), np.linspace(-1, 1, rows), indexing="ij"))
    at = np.stack((u * 2.2, v * 0.9, 0 * u), -1)
    vessels = ridges(at + 0.05 * noise(at, 0.2, 5)[:, None], 0.36, 12, 3)
    wrinkle = ridges(at * (3.2, 1, 1), 0.30, 7, 2)
    i, j = np.meshgrid(np.arange(columns - 1), np.arange(rows - 1), indexing="ij")
    k = (i * rows + j).ravel()
    faces = np.stack((k, k + rows, k + rows + 1, k + 1), 1)
    return film_place(u, v, 0.006 * (wrinkle - 0.6) + 0.006 * step(vessels, 0.80, 0.95)), faces, {"vein": step(vessels, 0.80, 0.96), "fibre": wrinkle}


def scaled(one: Body, size, move=(0, 0, 0)) -> Body:
    one.open, one.shut = one.open * size + move, one.shut * size + move
    return one


def small_eye(seed: int, share=None, simple=False) -> Body:
    """An eye that sits in a skin, looking along +Z, its skirt about 4 wide for a ball of radius 1; the pivot is on the skin.

    With `share` it is made that far open for good; without, it can still blink.
    """
    made = join([_ball(7, (40, 82)), _lids(9, (0.1, 0.2, 0.36, 1.0), seed, 1.0)] if simple else
                [_ball(10, (24, 48, 80)), _lids(12, (0.05, 0.2, 0.30, 0.55, 1.0), seed, 1.0)])
    if share is not None:
        made.open = made.at(share)
        made.shut, made.lid = made.open, made.lid * 0
    for name in ("open", "shut"):
        x, y, z = getattr(made, name).T
        setattr(made, name, np.stack((-z, y, x), 1))
    return made


def strand(rng, long, thick, rows=9) -> Body:
    """A torn strand of flesh: broad where it hangs on, flat, frayed along one edge, and thin at its end."""
    sides = 5
    t, a = (x.ravel() for x in np.meshgrid(np.linspace(0, 1, rows), 2 * np.pi * np.arange(sides) / sides, indexing="ij"))
    r = thick * (0.05 + 1.75 * (1 - t) ** 2.2 + 0.62 * (1 - t) ** 0.7 * t**0.2) * np.repeat(rng.uniform(0.72, 1.28, rows), sides)
    fray = 1 + 0.9 * (np.cos(a) > 0.9) * np.repeat(rng.uniform(-0.4, 0.8, rows), sides) * step(t, 0.05, 0.2)
    corners = np.stack((r * np.cos(a) * fray, 0.42 * r * np.sin(a), t * long), -1)
    x0, y0, wide, high = BOXES["neck"]
    start = rng.uniform(0.05, 0.6)
    faces, places = [], []
    for i in range(rows - 1):
        for j in range(sides):
            n = (j + 1) % sides
            faces.append((i * sides + j, i * sides + n, (i + 1) * sides + n, (i + 1) * sides + j))
            # AS LARGE ON THE STRAND as on the neck the picture was made for, else its rings look like a rope's.
            u, v = [x0 + wide * (start + long / NECK_LONG * k / (rows - 1)) for k in (i, i + 1)], [y0 + high * (0.03 + 0.94 * k / sides) for k in (j, j + 1)]
            places.append(((u[0], v[0]), (u[0], v[1]), (u[1], v[1]), (u[1], v[0])))
    curved = bent(corners, np.clip(corners[:, 2] / long, 0, 1), long, rng.uniform(-25, 25), rng.uniform(-50, 50), rng.uniform(-90, 90))
    return body(curved, curved, faces, places, sway=t**1.4, along=t, phase=rng.random(), fold=0.35 * t)


def large_eye(seed: int, size=39.0, hangs=True) -> Body:
    """The large eye: ball, two heavy lids, a thin one under them, and the flesh round it.

    One that `hangs` in the air trails torn strands behind it, no two of one length. One in the ground or in a wall has none.
    """
    rng = np.random.default_rng(seed + 300)
    parts = [scaled(_ball(18, (10, 19, 28, 37, 50, 68, 90)), size), scaled(_film(), size)]
    parts.append(scaled(_lids(38, (0.0, 0.1, 0.2, 0.25, 0.32, 0.40, 0.50, 0.62, 0.80, 1.0), seed), size))
    for k in range(19 if hangs else 0):
        # THEY COME OUT OF THE BACK, close together, and none from the side that is seen: at the side they looked like legs.
        turn, back = 2.4 * k + rng.uniform(-0.4, 0.4), np.radians(180 - 48 * np.sqrt((k + 0.5) / 19))
        way = np.array((np.cos(back), np.sin(back) * np.cos(turn), np.sin(back) * np.sin(turn)))
        long = size * (1.0 + 2.6 * rng.random() ** 1.5)
        one = strand(rng, long, rng.uniform(0.10, 0.20) * size)
        laid = way * size * 1.02 + one.open @ turned(way + (-0.5, 0, 0), rng.normal(size=3)).T
        # THEY HANG DOWN and trail behind.
        laid[:, 2] -= 0.70 * long * one.along**1.5
        laid[:, 0] -= 0.30 * long * one.along**1.3
        one.open = one.shut = laid
        parts.append(one)
    return join(parts)


def fine_lids(seed=1, flat=0.0, around=700, down=520):
    turn, share = np.linspace(0, 2 * np.pi, around, endpoint=False), np.linspace(0, 1, down)
    s, t = (x.ravel() for x in np.meshgrid(share, turn, indexing="ij"))
    skin = np.stack((np.cos(t) * 10, np.sin(t) * 10, s * 22), -1)
    # WRINKLES RUN ALONG THE LIDS near the edge and away from the eye further out.
    along = ridges(np.stack((np.cos(t) * 3, np.sin(t) * 3, s * 34 + 0.8 * np.sin(3 * t)), -1), 1.5, 4, 2)
    across = ridges(skin * (1, 1, 0.25) + np.sin(skin[:, ::-1] / 2), 1.9, 7, 3)
    edge = step(s, 0.24, 0.55)
    lift = 0.050 * (along - 0.6) * (1 - 0.7 * edge) + 0.075 * (across - 0.6) * edge
    crumpled = ridges(skin * (1, 1, 0.6) + 0.5 * np.sin(skin[:, ::-1]), 0.95, 12, 3)
    lift = (1.5 * lift + 0.045 * (crumpled - 0.6)) * step(s, 0.10, 0.22)
    # A WET FILM stands in the corner of the eye and along the edge.
    corner = np.exp(-(((np.cos(t) - 1) / 0.10) ** 2)) * np.exp(-(((s - 0.17) / 0.07) ** 2))
    rim = np.exp(-(((s - 0.2) / 0.06) ** 2))
    cuts = np.clip(0.5 - np.where(edge > 0.5, across, along), 0, 1) * step(s, 0.2, 0.3)
    point, _ = lid_place(t, s, seed, lift, flat)
    layers = {"open": np.clip(1 - 1.7 * cuts - 0.6 * (1 - step(s, 0.02, 0.17)), 0, 1), "rim": rim, "throat": np.zeros(len(s)), "inside": np.zeros(len(s)),
              "wet": np.clip(step(np.where(edge > 0.5, across, along), 0.66, 0.90) + rim, 0, 1), "corner": corner}
    return point, _grid(down, around), layers


# a mouth on a neck -----------------------------------------------------------------------------------------------------------

NECK_LONG = 300.0


def neck_skin(seed, sides, rows, size=0.62) -> Body:
    share = np.linspace(0, 1, rows)
    turn = 2 * np.pi * np.arange(sides) / sides
    t, a = (x.ravel() for x in np.meshgrid(share, turn, indexing="ij"))
    r = _neck_thickness(t, seed, size)
    corners = np.stack((t * NECK_LONG, r * np.cos(a), r * np.sin(a)), -1)
    x0, y0, wide, high = BOXES["neck"]
    faces, places = [], []
    for i in range(rows - 1):
        for j in range(sides):
            n = (j + 1) % sides
            faces.append((i * sides + j, i * sides + n, (i + 1) * sides + n, (i + 1) * sides + j))
            u, v = x0 + wide * (0.003 + 0.994 * share[[i, i + 1]]), y0 + high * (0.03 + 0.94 * np.array((j, j + 1)) / sides)
            places.append(((u[0], v[0]), (u[0], v[1]), (u[1], v[1]), (u[1], v[0])))
    return body(corners, corners, faces, places, along=t)


def necked_mouth(seed: int, size=0.62) -> Body:
    """The large mouth at the end of a long neck. The pivot is the neck's root; the neck lies along +X."""
    head = mouth(replace(SWALLOW, feelers=3, eyes=2), seed)
    for name in ("open", "shut"):
        setattr(head, name, getattr(head, name) * size + (NECK_LONG - 14.0, 0, 0))
    head.along[:] = 1.0
    return join([neck_skin(seed, 8, 24, size), head])


def _neck_thickness(share, seed=1, size=0.62):
    p = np.random.default_rng(seed + 80).uniform(0, 6.28, 2)
    knots = 1 + 0.10 * np.sin(share * 21 + p[0]) + 0.06 * np.sin(share * 47 + p[1])
    return size * (17 + 20 * step(share, 0.76, 1.02) + 9 * np.exp(-share / 0.06)) * knots


def fine_neck(around=360, down=2200):
    share, turn = np.linspace(0, 1, down), np.linspace(0, 2 * np.pi, around, endpoint=False)
    t, a = (x.ravel() for x in np.meshgrid(share, turn, indexing="ij"))
    r = _neck_thickness(t)
    skin = np.stack((t * NECK_LONG, np.cos(a) * 12, np.sin(a) * 12), -1)
    # A GULLET: rings of gristle that show through, and sinews along it.
    rings_ = np.sin(t * 150 + 1.2 * np.sin(a * 2 + 1) + noise(skin, 20, 3) * 2.2) * 0.5 + 0.5
    sinew = ridges(skin * (0.16, 1, 1) + 2 * np.sin(skin[:, ::-1] / 11), 6.5, 6, 3)
    lift = 1.6 * (rings_ - 0.5) + 2.3 * (sinew - 0.62)
    layers = {"open": np.clip(1 - 1.6 * np.clip(0.52 - sinew, 0, 1) - 0.4 * (1 - rings_) ** 2, 0, 1), "rim": 0.25 * rings_, "throat": 0 * t, "inside": 0 * t,
              "wet": step(sinew, 0.64, 0.88)}
    r = r + lift
    return np.stack((t * NECK_LONG, r * np.cos(a), r * np.sin(a)), -1), _grid(down, around)[:, ::-1], layers


# spear, leech and moon ---------------------------------------------------------------------------------------------------------
#
# They need no picture of their own: skin comes from the neck's part of the picture, and bone from the teeth's.


def _bone(corners, faces, spots, box, size, wide=1.0) -> Body:
    """A tooth of `tooth()` as a piece of its own, standing on nought along +Z."""
    x0, y0, w, h = BOXES[box]
    places = [tuple((x0 + w * (0.02 + 0.96 * u), y0 + h * (0.06 + 0.88 * v)) for u, v in spot) for spot in spots]
    corners = np.asarray(corners) * (wide, wide, 1.0) * size
    return body(corners, corners, faces, places, pale=(corners[:, 2] > 0.21 * size).astype(float))


def _stand(piece: Body, at, way, bend) -> Body:
    """Such a piece set on a point, its length along `way` and its tip bent toward `bend`."""
    piece.open = piece.shut = np.asarray(at, float) + piece.open @ turned(way, bend).T
    return piece


def _hose(middle, thick, sides, turns=1.0) -> Body:
    """A tube of the neck's skin round a line of points, its corners even round it. `turns` is how often the picture runs to and fro."""
    middle, thick = np.asarray(middle, float), np.asarray(thick, float)
    rows = len(middle)
    ahead = np.gradient(middle, axis=0)
    ahead /= np.linalg.norm(ahead, axis=1, keepdims=True)
    side = np.cross(ahead, (0.0, 0.0, 1.0))
    side /= np.linalg.norm(side, axis=1, keepdims=True)
    up = np.cross(side, ahead)
    a = 2 * np.pi * np.arange(sides) / sides
    thick = np.broadcast_to(thick.reshape(rows, -1), (rows, sides))
    corners = (middle[:, None] + thick[..., None] * (np.cos(a)[None, :, None] * side[:, None] + np.sin(a)[None, :, None] * up[:, None])).reshape(-1, 3)
    x0, y0, wide, high = BOXES["neck"]
    share = np.linspace(0, turns, rows)
    share = np.abs((share + 1) % 2 - 1)
    faces, places = [], []
    for i in range(rows - 1):
        for j in range(sides):
            n = (j + 1) % sides
            faces.append((i * sides + j, (i + 1) * sides + j, (i + 1) * sides + n, i * sides + n))
            u, v = x0 + wide * (0.003 + 0.994 * share[[i, i + 1]]), y0 + high * (0.03 + 0.94 * np.array((j, j + 1)) / sides)
            places.append(((u[0], v[0]), (u[1], v[0]), (u[1], v[1]), (u[0], v[1])))
    return body(corners, corners, faces, places, along=np.repeat(np.linspace(0, 1, rows), sides))


SPEAR_FROM, SPEAR_TO = -105.0, 105.0  # it is thrown and lies in the hand at nought


def spear(seed: int, sides=7) -> Body:
    """Anchor's spear, along +X: a shaft of black sinew grown round itself, a long point of bone, and hooks that point backwards."""
    rng = np.random.default_rng(seed + 1500)
    x = np.linspace(SPEAR_FROM, 66.0, 26)
    p = rng.uniform(0, 6.28, 5)
    # NOT A TURNED POLE: it goes aside a little, has knots, and swells where the bone comes out of it.
    middle = np.stack((x, 1.3 * np.sin(x / 31 + p[0]) + 0.5 * np.sin(x / 11 + p[1]), 1.1 * np.sin(x / 37 + p[2]) + 0.4 * np.sin(x / 13 + p[3])), 1)
    a = 2 * np.pi * np.arange(sides) / sides
    thick = 2.1 * (1 + 0.14 * np.sin(x / 6.1 + p[4])) + 2.7 * step(x, 14, 48) * (1 - 0.25 * step(x, 58, 66)) - 1.7 * (1 - step(x, SPEAR_FROM, SPEAR_FROM + 22))
    thick = thick[:, None] * (1 + 0.20 * np.cos(2 * (a[None] - x[:, None] / 19)))
    parts = [_hose(middle, thick, sides, 1.0)]
    corners, faces, spots = tooth(6, (0.0, 0.06, 0.12, 0.23, 0.45, 0.7, 0.9))
    corners = grown_out(corners)
    long = (SPEAR_TO - middle[-1, 0]) / (1 - SUNK)
    parts.append(_stand(_bone(corners, faces, spots, "tooth_1", long, 0.72), middle[-1] - (long * SUNK, 0, 0), (1, 0, 0), (0, 0.3, -1)))
    # THE HOOKS stand round the front part, each a different length; they let the spear in and not out again.
    for k in range(9):
        at = 60.0 - 5.6 * k + rng.uniform(-1.5, 1.5)
        turn = 2.4 * k + rng.uniform(-0.35, 0.35)
        out = np.array((0.0, np.cos(turn), np.sin(turn)))
        root = np.array([np.interp(at, x, middle[:, i]) for i in range(3)]) + out * 1.4
        corners, faces, spots = tooth(4, (0.0, 0.12, 0.23, 0.42, 0.62, 0.82))
        corners = grown_out(corners)
        # A HOOK bends more than a tooth.
        corners[:, 1] += 0.42 * corners[:, 2] ** 2.2
        size = rng.uniform(16, 26) * (1 - 0.040 * k)
        if k == 5:
            corners = _broken(corners, 4, 0.55, rng)
        parts.append(_stand(_bone(corners, faces, spots, f"tooth_{1 + k % 2}", size), root, out + (-0.30, 0, 0), (-1, 0, 0)))
    return join(parts)


LEECH_LONG = 42.0


def leech(seed: int, sides=9) -> Body:
    """The wound that walks: a fat black leech along +X, flat below and on the floor, its middle at nought, a ring of teeth in front."""
    rng = np.random.default_rng(seed + 1600)
    share = np.r_[0.0, 0.03, np.linspace(0.09, 0.90, 17), 0.95, 0.985, 1.0, 0.975, 0.93]
    p = rng.uniform(0, 6.28, 3)
    # THE LAST THREE RINGS go back into the head: that is its mouth.
    r = np.interp(share, (0, 0.03, 0.10, 0.30, 0.55, 0.78, 0.92, 1.0), (0.4, 2.0, 3.6, 6.4, 6.8, 4.6, 3.7, 3.9))
    r[-2:] = 2.5, 0.05
    ringed = np.where((np.arange(len(share)) > 1) & (np.arange(len(share)) < len(share) - 5), 1 + 0.075 * (-1.0) ** np.arange(len(share)), 1.0)
    r = r * ringed * (1 + 0.05 * np.sin(share * 9 + p[0]))
    x = (share - 0.5) * LEECH_LONG
    a = 2 * np.pi * np.arange(sides) / sides
    lifted = 2.6 * step(share, 0.72, 1.0)
    side = 1.6 * np.sin(share * 5 + p[1])
    corners = np.stack((np.repeat(x, sides), (side[:, None] - r[:, None] * 1.18 * np.cos(a)).ravel(), (r[:, None] * (np.sin(a) * 0.72)).ravel()), -1)
    low = np.repeat(r * 0.72 * 0.72, sides)
    corners[:, 2] = np.maximum(corners[:, 2], -low) + low + np.repeat(lifted, sides)
    made = _hose(np.stack((np.arange(len(share)), 0 * x, 0 * x), 1), r, sides, 1.0)
    made.open = made.shut = corners
    made.along = np.repeat(share, sides)
    made.fold = np.where(np.arange(len(corners)) >= (len(share) - 2) * sides, 0.9, 0.0)
    parts = [made]
    head = np.array((x[-3] - 0.7, side[-3], 0.72 * 0.72 * r[-3] + lifted[-3] - 0.1))
    for k in range(11):
        turn = 2 * np.pi * (k + rng.uniform(-0.2, 0.2)) / 11
        out = np.array((0.0, np.cos(turn), 0.75 * np.sin(turn)))
        corners, faces, spots = tooth(3, STOPS[2])
        parts.append(_stand(_bone(corners, faces, spots, "tooth_2", rng.uniform(2.6, 4.0), 1.2), head + out * 3.1, (1.0, *(-0.55 * out[1:])), -out))
        parts[-1].along[:] = 1.0
    return join(parts)


MOON_WIDE, MOON_EYE = 200.0, 88.0  # the moon's radius, and the radius of the ball of its eye


def _moon_holes(seed):
    """Where the holes are, as directions, how wide in degrees and how deep in shares of the radius. None lies under the eye."""
    rng, made = np.random.default_rng(seed + 1700), []
    for wide in (*rng.uniform(19, 26, 7), *rng.uniform(12, 16, 13), *rng.uniform(8, 10, 22)):
        for _ in range(200):
            way = rng.normal(size=3)
            way /= np.linalg.norm(way)
            if np.degrees(np.arccos(way[0])) > 44 + wide and all(np.degrees(np.arccos(np.clip(way @ w, -1, 1))) > (wide + other) * 1.12 for w, other, _ in made):
                made.append((way, wide, rng.uniform(0.9, 1.4) * np.sin(np.radians(wide))))
                break
    return made


def moon(seed: int, across=14) -> Body:
    """Fallen Moon: a black ball full of holes. Its one eye looks along +X and blinks and looks about like the large eye."""
    x0, y0, wide, high = BOXES["mouth"]
    line = np.tan(np.linspace(-np.pi / 4, np.pi / 4, across + 1))
    u, v = (g.ravel() for g in np.meshgrid(line, line, indexing="ij"))
    ways, faces, places, first = [], [], [], 0
    for axis in range(3):
        for sign in (1, -1):
            way = np.zeros((len(u), 3))
            way[:, axis], way[:, (axis + 1) % 3], way[:, (axis + 2) % 3] = sign, u * sign, v
            ways.append(way / np.linalg.norm(way, axis=1, keepdims=True))
            for i in range(across):
                for j in range(across):
                    k = first + i * (across + 1) + j
                    faces.append((k, k + across + 1, k + across + 2, k + 1))
                    # THE SKIN is that of the large mouth's outside, half its round on each side of the ball and twice across, to and fro.
                    spot = [(g / across, h / across * 2) for g, h in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))]
                    row, half = j * 2 // across, 0.25 * (axis + (sign > 0)) % 0.5
                    places.append(tuple((x0 + wide * (0.01 + half + 0.48 * g), y0 + high * (0.64 + 0.33 * (h - row if row == 0 else 2 - h))) for g, h in spot))
            first += len(u)
    way = np.vstack(ways)
    holes = _moon_holes(seed)
    # THE CORNERS NEAR A HOLE'S EDGE are drawn onto it, so that the edge is round and sharp.
    for middle, broad, _ in holes:
        far = np.degrees(np.arccos(np.clip(way @ middle, -1, 1)))
        near = (far > 0.62 * broad) & (far < 1.38 * broad)
        if near.any():
            beside = way[near] - (way[near] @ middle)[:, None] * middle
            beside /= np.maximum(np.linalg.norm(beside, axis=1, keepdims=True), 1e-9)
            to = np.radians(broad * (1 + 0.25 * (far[near] / broad - 1)))[:, None]
            way[near] = np.cos(to) * middle + np.sin(to) * beside
    height, deep = 1 + 0.045 * noise(way * 100, 55, seed) + 0.018 * noise(way * 100, 21, seed + 1), np.zeros(len(way))
    for middle, broad, down in holes:
        far = np.degrees(np.arccos(np.clip(way @ middle, -1, 1))) / broad
        inside = 1 - step(far, 0.70, 1.02)
        height += 0.030 * np.exp(-(((far - 1.12) / 0.16) ** 2)) - down * inside
        deep = np.maximum(deep, inside)
    # A HOLLOW FOR THE EYE, with its edge heaped up.
    far = np.degrees(np.arccos(np.clip(way[:, 0], -1, 1)))
    height += 0.07 * np.exp(-(((far - 37) / 7) ** 2)) - 0.42 * (1 - step(far, 14, 33))
    ball = way * (height * MOON_WIDE)[:, None]
    made = body(ball, ball, faces, places, fold=deep)
    made, eye = _welded(made), large_eye(seed + 6, MOON_EYE, hangs=False)
    return join([made, scaled(eye, 1.0, (MOON_WIDE - 0.62 * MOON_EYE, 0, 0))])


def _welded(one: Body) -> Body:
    """Corners that lie at the same place become one, so that no edge shows between two parts of a skin."""
    _, keep, new = np.unique(one.open.round(3), axis=0, return_index=True, return_inverse=True)
    faces = [tuple(int(new.ravel()[k]) for k in face) for face in one.faces]
    return Body(one.open[keep], one.shut[keep], faces, one.places, **{name: getattr(one, name)[keep] for name in (*ALONE, "root")})


# what the game's material reads --------------------------------------------------------------------------------------------------


def eight_sided(way):
    """A direction as two numbers between -1 and 1, folded onto an eight-sided body; the game's material unfolds it."""
    way = way / np.abs(way).sum(1, keepdims=True)
    two = way[:, :2].copy()
    low = way[:, 2] < 0
    two[low] = (1 - np.abs(way[low][:, 1::-1])) * np.where(way[low][:, :2] >= 0, 1, -1)
    return two


def further_places(one: Body, kind: str) -> list[np.ndarray]:
    """The model's picture places from the second on, in Unreal's directions: there the y runs the other way.

    `mouth` 1: a tooth's root, x and y in metres. 2: the root's z, and the tooth's ring from 0 at the lips; -1 is no tooth.
            3, 4, 5: what `skill_mouth.ush` reads. 6: how far it may sway by itself, and when that begins, both 0 to 1.
    `eye`, `moon`   1: what `skill_eye.ush` reads. 2: how far it may sway by itself, and when that begins.
    `arm`, `lash`, `whip`, `wand`, `spear`, `leech`   none.
    """
    turned_y = np.array((1.0, -1.0, 1.0))
    sways = np.stack((one.sway, one.phase), 1)
    if kind in ("eye", "moon"):
        return [np.stack((one.part, one.lid), 1), sways]
    if kind in ("arm", "lash", "whip", "wand", "spear", "leech"):
        return []
    root, gone = one.root * turned_y / 100, (one.shut - one.open) * turned_y
    return [root[:, :2], np.stack((root[:, 2], one.ring), 1), gone[:, :2], np.stack((gone[:, 2], one.late), 1),
            eight_sided(directions(one.shut, one.faces) * turned_y), sways]


def corner_colours(one: Body) -> np.ndarray:
    """Red: 1 is pale bone, 0 slimy black. Green: how much violet light comes out. Blue: how deep in a fold or a throat it lies."""
    return np.stack((one.pale, one.glow, one.fold, np.ones(len(one.open))), 1)
