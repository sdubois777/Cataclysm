"""The pieces of Death's silent village as models for the game: houses, the shed, the chapel, coffins, carts, fences, walls, graves, bare trees.

    blender --background --factory-startup --python tools/models/village_things.py -- <folder> [only these]
    python tools/models/village_things.py            # only the numbers of each piece, no Blender

Centimetres, up is up, 0 is the ground, the middle of the ground a piece covers in the origin. A HOUSE'S LONG SIDE IS ITS OWN X and its door is in its -Y
side; the plan turns it (`village_plan.House.turn`). The chapel's door, the gravestones' faces and the shafts of a cart look toward -X, where the city lies
and the camera stands. What stands on 4 m of a cell's side (fence, wall) lies along its own X. A bed of graves covers one cell.

A piece is made of up to nine looks, one `Piece` for each, as the lava islands' things are (`lava_things.py`): wood wears `village_wood`, stone the dungeons'
wall, plain their broken stone, ground and earth the village's own ground. Every corner holds a colour: red how bright (a half is as bright as the picture),
green how much light reaches it, blue how much frost lies on it. ON `ground` red is how freshly dug the earth is.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from lava_road import Piece, oblong, stone, turned  # noqa: E402
from lava_things import lathe, rod  # noqa: E402
from village_plan import CITY_DEGREES, FORMS, noise, smooth  # noqa: E402

#: How many centimetres one picture of each look covers.
LOOKS = {"wood": 200.0, "stone": 400.0, "plain": 200.0, "ground": 400.0, "earth": 200.0, "dark": 100.0, "linen": 100.0, "iron": 100.0, "grass": 100.0, "glow": 100.0}
ROOF_TONE = 0.36


class Thing(dict):
    """Its looks by name, each made when it is first asked for."""

    def __init__(self, seed):
        super().__init__()
        self.seed, self.rng = seed, np.random.default_rng(seed)

    def __missing__(self, look):
        self[look] = Piece(self.seed * 16 + list(LOOKS).index(look), LOOKS[look])
        self[look].grain = look == "wood"
        return self[look]

    def triangles(self):
        return sum(p.triangles() for p in self.values())

    def mark(self):
        return {look: len(piece.at) for look, piece in self.items()}

    def move(self, mark, turn=None, shift=(0, 0, 0), warp=None):
        """Everything made since `mark` is turned and shifted, or sent through `warp`."""
        for look, piece in self.items():
            for k in range(mark.get(look, 0), len(piece.at)):
                if warp is not None:
                    piece.at[k] = warp(piece.at[k])
                else:
                    piece.at[k] = piece.at[k] @ turn.T + shift
                    piece.way[k] = piece.way[k] @ turn.T


def turn(roll=0.0, pitch=0.0, yaw=0.0):
    return turned(np.eye(3), (roll, pitch, yaw)).T


# shapes --------------------------------------------------------------------------------------------------------------------------


def board(piece, a, b, face, wide, thick, tone=0.5, frost=0.0, skip=("back",), light=1.0):
    """A sawn board from one end to the other, its broad side looking toward `face`; its grain runs along it. Two triangles for each side that is seen."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    long = np.linalg.norm(b - a)
    d = (b - a) / long
    s = np.cross(face, d)
    s /= np.linalg.norm(s)
    n = np.cross(d, s)
    tone = tone * piece.rng.uniform(0.80, 1.20)
    shift = piece.rng.uniform(0, piece.picture, 2)
    w, t = wide / 2, thick / 2
    sides = {
        "front": (n, 1.0, ((0, -w, t), (long, -w, t), (long, w, t), (0, w, t)), lambda p: (p[0], p[1])),
        "back": (-n, 0.55, ((0, w, -t), (long, w, -t), (long, -w, -t), (0, -w, -t)), lambda p: (p[0], p[1] + 3 * w)),
        "right": (s, 0.8, ((0, w, t), (long, w, t), (long, w, -t), (0, w, -t)), lambda p: (p[0], p[2] + 2 * w)),
        "left": (-s, 0.8, ((0, -w, -t), (long, -w, -t), (long, -w, t), (0, -w, t)), lambda p: (p[0], p[2] - 2 * w)),
        "end": (d, 0.9, ((long, -w, t), (long, -w, -t), (long, w, -t), (long, w, t)), lambda p: (p[2], p[1])),
        "start": (-d, 0.9, ((0, -w, t), (0, w, t), (0, w, -t), (0, -w, -t)), lambda p: (p[2], p[1])),
    }
    for name, (way, shade, corners, place) in sides.items():
        if name in skip:
            continue
        at = [a + d * p[0] + s * p[1] + n * p[2] for p in corners]
        k = piece.ring(at, way, np.array([place(p) for p in corners]) + shift, (tone * shade, light, frost * max(way[2], 0.0) ** 0.7))
        piece.faces.append((k, k + 1, k + 2, k + 3))


def quad(piece, corners, tone=0.5, light=1.0, frost=0.0, place=None):
    """A flat face, its corners against the clock seen from outside."""
    c = np.asarray(corners, float)
    way = np.cross(c[1] - c[0], c[-1] - c[0])
    way /= np.linalg.norm(way)
    if place is None:
        along = (c[1] - c[0]) / np.linalg.norm(c[1] - c[0])
        place = np.stack(((c - c[0]) @ along, (c - c[0]) @ np.cross(way, along)), 1) + piece.rng.uniform(0, piece.picture, 2)
    k = piece.ring(c, way, place, np.broadcast_to(np.array((tone, 1.0, frost * max(way[2], 0.0))) * (1, 1, 1), (len(c), 3)) * np.c_[np.ones(len(c)), np.broadcast_to(light, len(c)), np.ones(len(c))])
    piece.faces.append(tuple(range(k, k + len(c))))


def boards(thing, a, b, low, high, skip=(), wide=23.0, lost=0.035, tone=0.5):
    """Upright boards from `a` to `b`, the wall's outer side to the right of that way; `high` is a height, or a function of the way along.
    `skip`: openings (from, to, low, high)."""
    rng, piece = thing.rng, thing["wood"]
    a, b = np.asarray(a, float), np.asarray(b, float)
    long = np.linalg.norm(b - a)
    way = np.array((*((b - a) / long), 0.0))
    out = np.array((way[1], -way[0], 0.0))
    cuts = np.r_[0, np.cumsum(rng.uniform(0.75, 1.3, int(long / wide * 1.4) + 2) * wide)]
    cuts = np.r_[cuts[cuts < long - wide * 0.4], long]
    for u0, u1 in zip(cuts, cuts[1:], strict=False):
        m = (u0 + u1) / 2
        if rng.random() < lost:
            continue
        top = (high(m) if callable(high) else high) - rng.exponential(5)
        spans = [(low - rng.uniform(0, 10), top)]
        for s0, s1, z0, z1 in skip:
            if s0 < m < s1:
                spans = [(low, z0), (z1, top)]
        foot = np.array((*a, 0.0)) + way * m + out * rng.normal(0, 1.0)
        for z0, z1 in spans:
            if z1 - z0 > 12:
                board(piece, foot + (0, 0, z0), foot + (0, 0, z1) + out * rng.normal(0, 0.8), out + way * rng.normal(0, 0.03), u1 - u0 - 1.0, 2.5, tone, 0.3, ("back", "start"))


def roof_side(thing, long, half, low, high, side, holes, courses=4, gone=None, over=55.0, eave=48.0):
    """One slope: long shakes in courses, each lying on the one below, with gaps where they have slid off. `holes`: how much is left, and which noise."""
    rng, piece = thing.rng, thing["wood"]
    slope = np.hypot(half + eave, high * (half + eave) / half)
    tilt = np.arctan2(high, half)
    each = slope / courses
    up = np.array((0.0, side * np.sin(tilt), np.cos(tilt)))

    def at(m, down, lift):
        return np.array((m, side * down * np.cos(tilt), low + high - down * np.sin(tilt))) + up * lift

    for k in range(courses):
        x = np.r_[-long / 2 - over, -long / 2 - over + np.cumsum(rng.uniform(17, 33, int((long + 2 * over) / 15)))]
        x = x[x < long / 2 + over]
        m, w = (x[:-1] + x[1:]) / 2, np.diff(x)
        keep = (noise(np.c_[m, np.full(len(m), k * each + 700.0 * side + holes[1])], 130.0, 9) < holes[0]) & (rng.random(len(m)) > 0.025)
        if gone is not None:
            keep &= ~gone(m, k / courses)
        for mk, wk in zip(m[keep], w[keep], strict=True):
            lower = (k + 1.04) * each + rng.normal(0, 5)
            board(piece, at(mk, max(k - 0.22, 0.0) * each, 2.0), at(mk + rng.normal(0, 1.5), lower, 5.5), up, wk - 0.8, 1.8, ROOF_TONE, 0.75, ("back", "start"))


def house(seed, form="chimney", lit=False):
    """A plank house gone crooked: boards with gaps, a roof of shakes with holes, its door open. `prop` leans on three props, the roof of `fallen` has come
    down in its middle, `barn` has a gate, `chimney` a stack at its gable. `lit`: the one window with a light behind it, set low under the eaves."""
    thing = Thing(seed)
    rng, wood = thing.rng, thing["wood"]
    wide, long, walls, roof = (100.0 * v for v in FORMS[form])
    hx, hy = long / 2, wide / 2
    gable = lambda s: walls + roof * (1 - np.abs(s / wide - 0.5) * 2) - 6  # noqa: E731
    door = hx * rng.uniform(0.75, 1.05)
    windows = [(door + 210, door + 300, 105, 215), (door - 330, door - 235, 100, 210)]
    front = [(door, door + 118, 0, 212), *[w for w in windows if w[0] > 40 and w[1] < long - 40]]
    if lit:
        # LOWER than the others, so that the eaves do not cover it from the game's camera.
        front = [(u0, u1, z0 - 28 if z0 else 0, z1 - 42 if z0 else z1) for u0, u1, z0, z1 in front]
    if form == "barn":
        front = [(hx - 170, hx + 170, 0, 290)]
    # INSIDE IT IS DARK: a floor and four walls that look inward, seen through the holes of the roof and the gaps of the boards.
    dark = thing["dark"]
    c = np.array(((-hx, -hy), (hx, -hy), (hx, hy), (-hx, hy))) * 0.985
    quad(dark, np.c_[c, np.full(4, 3.0)], 0.5)
    for p, q in zip(c, np.roll(c, -1, 0), strict=True):
        quad(dark, [(*q, 0), (*p, 0), (*p, walls), (*q, walls)], 0.5)
    boards(thing, (-hx, -hy), (hx, -hy), 18, walls, front)
    boards(thing, (hx, hy), (-hx, hy), 18, walls, [(long * 0.3, long * 0.3 + 90, 100, 205)])
    boards(thing, (hx, -hy), (hx, hy), 18, gable, [(wide * 0.42, wide * 0.42 + 85, 110, 215)])
    boards(thing, (-hx, hy), (-hx, -hy), 18, gable, [(wide * 0.45, wide * 0.45 + 70, 330, 420)])
    up, fallen = np.array((0, 0, 1.0)), form == "fallen"
    for sx in (-1, 1):
        for sy in (-1, 1):
            board(wood, (sx * (hx + 2), sy * (hy + 2), 0), (sx * (hx + 2), sy * (hy + 2), walls + 14), (sx, sy, 0), 21, 21, 0.44, 0.3, ("start",))
            board(wood, (sx * (hx + 54), sy * (hy + 46), walls - 46 * roof / hy), (sx * (hx + 54), -sy * 14, walls + roof + 24), (sx, 0, 0.2), 15, 7, 0.42, 0.5, ())
        board(wood, (sx * (hx + 50), 0, walls + roof), (sx * (hx - (130 if fallen else hx)), 0, walls + roof - (24 if fallen else 0)), up, 18, 18, 0.4, 0.6, ())
    for sy in (-1, 1):
        board(wood, (-hx - 10, sy * hy, walls), (hx + 10, sy * hy, walls), up, 17, 17, 0.42, 0.3, ())
        for u in np.linspace(-hx + 40, hx - 40, 9):
            short = rng.uniform(0.30, 0.95) if fallen and abs(u) < hx * 0.62 else 1.0
            top = np.array((u, sy * (hy + 30) * (1 - short), walls - 30 * roof / hy + (30 * roof / hy + roof - 4) * short)) + (rng.normal(0, 16) * (short < 1), 0, -30 * (short < 1))
            board(wood, (u, sy * (hy + 30), walls - 30 * roof / hy), top, (0, sy * 0.6, 0.8), 10, 10, 0.36, 0.3, ("back", "start"))
    out = np.array((0, -1.0, 0))
    for u0, u1, z0, z1 in front:
        for u in (u0 - 6, u1 + 6):
            board(wood, (-hx + u, -hy - 5, z0 + (4 if z0 else 0)), (-hx + u, -hy - 5, z1 + 10), out, 11, 6, 0.46, 0.2, ("back",))
        board(wood, (-hx + u0 - 18, -hy - 6, z1 + 8), (-hx + u1 + 18, -hy - 6, z1 + 8), out, 13, 7, 0.46, 0.4, ("back",))
        if z0:
            # A SHUTTER hangs open beside it, by one hinge.
            swing, tip = rng.uniform(-0.5, -0.15), rng.normal(0, 0.10)
            for k in range(3):
                foot = np.array((-hx + u0 - 62 + 21 * k, -hy - 12 - 9 * k * np.sin(-swing), z0 + tip * 21 * k))
                board(wood, foot, foot + (0, 0, z1 - z0), (np.sin(swing), -np.cos(swing), 0), 20, 2.4, 0.5, 0.2, ())
        elif form != "barn":
            # THE DOOR STANDS OPEN: whoever lived here has gone out.
            swing = -1.9 + rng.normal(0, 0.3)
            for k in range(5):
                foot = np.array((-hx + u0, -hy - 4, 6)) + np.array((np.cos(swing), np.sin(swing), 0)) * (11 + 22.4 * k)
                board(wood, foot, foot + (0, 0, 204), (-np.sin(swing), np.cos(swing), 0), 21.5, 3.0, 0.5, 0.2, ())
    holes = (rng.uniform(0.36, 0.62), rng.uniform(0, 9e3))
    gone = None
    if fallen:
        # THE ROOF HAS COME DOWN in its middle: the shakes lie inside, the rafters stand out, broken.
        ragged = rng.uniform(0, 9e3)
        gone = lambda m, k: np.abs(m) < hx * (0.86 - 0.40 * k) + 70 * noise(np.c_[m, np.full(len(m), 300 * k + ragged)], 90.0, 14)  # noqa: E731
        for _ in range(70):
            p = np.array((rng.uniform(-hx * 0.8, hx * 0.8), np.clip(rng.normal(0, hy * 0.42), -hy * 0.85, hy * 0.85), 0.0))
            p[2] = 20 + 95 * np.exp(-((p[1] / hy) ** 2) * 3) * rng.uniform(0.3, 1)
            way = turn(rng.normal(0, 0.5), rng.normal(0, 0.4), rng.uniform(0, 6))
            board(wood, p - way[:, 0] * rng.uniform(40, 80), p + way[:, 0] * rng.uniform(40, 80), way[:, 2] * np.sign(way[2, 2] or 1), rng.uniform(18, 28), 1.8, ROOF_TONE, 0.6, ("back",))
        for _ in range(7):
            u, v, t = rng.uniform(-hx * 0.6, hx * 0.6), rng.uniform(-hy * 0.6, hy * 0.6), rng.uniform(0, 6)
            board(wood, (u, v, 60), (u + 210 * np.cos(t), np.clip(v + 210 * np.sin(t), -hy * 0.9, hy * 0.9), rng.uniform(70, 260)), up, 11, 11, 0.36, 0.4, ())
    for side in (-1, 1):
        roof_side(thing, long, hy, walls, roof, side, holes, 4, gone)
    plain = thing["plain"]
    if form == "chimney":
        # A STACK of field stone at the gable, a head higher than the ridge.
        high = walls + roof + 95
        stone(plain, oblong(-39, 39, -26, 26), high * 0.5, -10, (hx + 62, 0, 0), (0, 0, 0), 4.0, 0.46, 0.0, 0.0, 1.12, 2.0)
        stone(plain, oblong(-30, 30, -22, 22), high, high * 0.5 - 4, (hx + 60, 0, 0), (rng.normal(0, 0.02), 0, 0), 5.0, 0.5, 0.5, 2.0, 1.1, 3.0)
    # THE STONES IT STANDS ON.
    for a, b, m in (((-hx - 12, hx + 12), (-13, 13), (0, -hy, 0)), ((-hx - 12, hx + 12), (-13, 13), (0, hy, 0)), ((-13, 13), (-hy, hy), (-hx, 0, 0)), ((-13, 13), (-hy, hy), (hx, 0, 0))):
        stone(plain, oblong(*a, *b) + rng.normal(0, 1.5, (4, 2)), 20, -8, m, (0, 0, 0), 5.0, 0.42, 0.3, 0.0, 1.06, 3.0)
    if form == "prop":
        # IT WOULD HAVE FALLEN: three long props hold it on the side it leans to.
        for u in (-0.62, 0.02, 0.66):
            board(wood, (u * hx, -hy - 235, -30), (u * hx + rng.normal(0, 14), -hy - 8, walls * 0.86), (0, -0.4, 0.9), 17, 17, 0.44, 0.4, ())
            board(wood, (u * hx - 40, -hy - 218, 4), (u * hx + 40, -hy - 218, 4), up, 14, 14, 0.44, 0.4, ())
    if lit:
        room(thing, front[1], hx, hy)
    # CROOKED: the house leans, its ridge sags, one end has sunk.
    lean, sag, sunk, wave = rng.normal(0, 0.05, 2), rng.uniform(30, 58), rng.normal(0, 0.022), rng.uniform(0, 6)
    if form == "prop":
        lean[1] = -0.17

    def crooked(p):
        high = np.clip(p[:, 2] / (walls + roof), 0, 1.2)
        return np.c_[p[:, 0] + lean[0] * p[:, 2], p[:, 1] + lean[1] * p[:, 2] + 10 * np.sin(p[:, 0] / 260 + wave) * high, p[:, 2] - sag * high**2 * (1 - (p[:, 0] / hx) ** 2) + sunk * p[:, 0] + 8]

    thing.move({}, warp=crooked)
    return thing


def room(thing, window, hx, hy):
    """Behind the one lit window: its deep sill, a bar, a table's edge, and the wall the light falls on."""
    wood, (u0, u1, z0, z1) = thing["wood"], window
    middle, half = (u0 + u1) / 2 - hx, (u1 - u0) / 2
    up, out = np.array((0, 0, 1.0)), np.array((0, -1.0, 0))
    board(wood, (middle - half - 4, -hy + 7, z0 - 1), (middle + half + 4, -hy + 7, z0 - 1), up, 30, 5.2, 0.5, 0.5, ())
    board(wood, (middle + 12, -hy + 2, z0), (middle + 13, -hy + 2, z1), out, 4.5, 4, 0.4, 0.0, ())
    board(wood, (middle - 66, -hy + 78, z0 - 6), (middle + 102, -hy + 78, z0 - 6), up, 72, 5.2, 0.55, 0.0, ())
    # WHAT THE LIGHT FALLS ON: seen through the window as a pale wall, the only one in the dungeon.
    thing.window = (middle, -hy, (z0 + z1) / 2)
    quad(thing["glow"], [(middle - 150, -hy + 190, 40), (middle + 150, -hy + 190, 40), (middle + 150, -hy + 190, z1 + 60), (middle - 150, -hy + 190, z1 + 60)], 0.5)


def shed(seed):
    """An open shed, 13.6 x 6.4 m: posts, a frame, and the few roof boards that are left. The coffins under it are pieces of their own."""
    thing = Thing(seed)
    rng, wood = thing.rng, thing["wood"]
    up = np.array((0, 0, 1.0))
    for u in (-620, -210, 210, 620):
        for v, high in ((-240, 250), (240, 330)):
            board(wood, (u, v, -20), (u + rng.normal(0, 14), v + rng.normal(0, 10), high), (0, -1, 0), 19, 19, 0.44, 0.3, ("start",))
        board(wood, (u, -300, 238), (u, 300, 345), up, 15, 15, 0.4, 0.5, ())
    for v, high in ((-240, 256), (0, 300), (240, 340)):
        board(wood, (-680, v, high), (690, v, high + rng.normal(0, 8)), up, 12, 12, 0.4, 0.5, ())
    for u in np.arange(-680, 690, 27):
        if rng.random() < 0.40 and not -330 < u < 60:
            board(wood, (u, -330, 252), (u + rng.normal(0, 6), 330, 368), (0, -0.17, 1), 25, 3, ROOF_TONE, 0.75, ())
    return thing


#: A coffin's outline from above: its head toward -X.
COFFIN = np.array([(-97, -19.5), (-38, -33), (97, -16.5), (97, 16.5), (-38, 33), (-97, 19.5)], float)


def lid(thing, middle, way, lost=()):
    """Three boards along a coffin, narrowed to its foot, and two battens across."""
    wood = thing["wood"]
    for k, v in enumerate((-20, 0, 20)):
        if k in lost:
            continue
        wide = 19.0
        a, b = np.array((-96.0, v * 0.62, 0)), np.array((96.0, v * 0.52, 0))
        board(wood, middle + way @ a, middle + way @ b, way[:, 2], wide if k == 1 else 17.0, 2.4, 0.52, 0.5, ())
    for u in (-55, 50):
        board(wood, middle + way @ (u, -24, 2.4), middle + way @ (u, 24, 2.4), way[:, 2], 7, 2.0, 0.46, 0.5, ("back",))


def coffin(seed, kind="closed"):
    """Of planks: two boards high all round and a bottom. `closed`, `ajar` (its lid slid aside), `open` (none, grave linen over its edge), `lid` (a lid alone)."""
    thing = Thing(seed)
    rng, wood = thing.rng, thing["wood"]
    if kind == "lid":
        lid(thing, np.array((0, 0, 2.0)), turn(rng.normal(0, 0.03), rng.normal(0, 0.03), 0), (2,) if rng.random() < 0.5 else ())
        return thing
    for p, q in zip(COFFIN, np.roll(COFFIN, -1, 0), strict=True):
        way = np.array((*(q - p), 0.0))
        out = np.array((way[1], -way[0], 0.0)) / np.linalg.norm(way)
        for row in range(2):
            board(wood, (*p, 9.5 + 18.5 * row), (*q, 9.5 + 18.5 * row), out, 18.0 - rng.uniform(0.3, 0.9), 2.5, 0.5, 0.3, () if kind != "closed" else ("back",))
    stone(wood, COFFIN * 0.97, 3.0, 0.0, soft=0.4, tone=0.34)
    if kind == "closed":
        lid(thing, np.array((0, 0, 38.6)), turn(rng.normal(0, 0.012), 0, rng.normal(0, 0.03)))
    elif kind == "ajar":
        lid(thing, np.array((rng.normal(0, 2), 27.0, 39.4)), turn(0.05, 0, 0.17))
    else:
        linen = thing["linen"]
        for k in range(5):
            u = -46 + 9 * k
            quad(linen, [(u, 30, 38), (u + 9, 30, 38), (u + 9 + rng.normal(0, 1), 36 + rng.uniform(0, 3), 38 - (16 + 7 * np.sin(k)) - rng.uniform(0, 5)), (u + rng.normal(0, 1), 36 + rng.uniform(0, 3), 38 - (16 + 7 * np.sin(k + 1)))], 0.5)
    return thing


def wheel(thing, middle, radius=52.0):
    """A cart's wheel, standing, its axle along Y."""
    mark = thing.mark()
    wood, iron = thing["wood"], thing["iron"]
    lathe(wood, (0, 0, 0), [(radius, -3.2), (radius, 3.2), (radius - 8, 3.2), (radius - 8, -3.2), (radius, -3.2)], 14, 0.42)
    lathe(iron, (0, 0, 0), [(radius + 0.8, -3.6), (radius + 0.8, 3.6)], 14, 0.4)
    lathe(wood, (0, 0, 0), [(9, -8), (9, 8), (0.1, 8)], 8, 0.4)
    for a in np.arange(8) * np.pi / 4:
        board(wood, (9 * np.cos(a), 9 * np.sin(a), 0), ((radius - 7) * np.cos(a), (radius - 7) * np.sin(a), 0), (0, 0, 1), 5.5, 4.0, 0.44, 0.0, ("start", "end"))
    thing.move(mark, turn(np.pi / 2, 0, 0), middle)


def cart(seed, load=4):
    """A cart with coffins across it, its shafts toward -X and on the ground: nothing draws it any more."""
    thing = Thing(seed)
    rng, wood = thing.rng, thing["wood"]
    up = np.array((0, 0, 1.0))
    tip = turn(rng.normal(0, 0.02), 0.05, 0)
    mark = thing.mark()
    for v in np.linspace(-66, 66, 7):
        board(wood, (-165, v, 0), (165, v, 0), up, 21.5, 3.5, 0.5, 0.5, ())
    for v in (-80, 80):
        board(wood, (-170, v, 14), (172, v, 14), (0, np.sign(v), 0), 22, 8, 0.46, 0.4, ())
        board(wood, (-150, v * 0.5, -5), (-395, v * 0.5, -62), up, 9, 9, 0.44, 0.4, ())
    for u in (-118, -40, 38, 116)[:load]:
        part = coffin(int(rng.integers(1, 9999)), "closed")
        for look, piece in part.items():
            first = len(thing[look].at)
            for at, way, place, colour in zip(piece.at, piece.way, piece.place, piece.colour, strict=True):
                thing[look].at.append(at @ turn(0, 0, np.pi / 2 + rng.normal(0, 0.03)).T + (u, 0, 2.0))
                thing[look].way.append(way @ turn(0, 0, np.pi / 2).T)
                thing[look].place.append(place)
                thing[look].colour.append(colour)
            base = thing[look].many
            thing[look].faces += [tuple(k + base for k in f) for f in piece.faces]
            thing[look].many += piece.many
            del first
    thing.move(mark, tip, (0, 0, 72.0))
    for v in (-98, 98):
        wheel(thing, np.array((20.0, v, 58.0)))
    return thing


def fence(seed, broken=0):
    """Two rails on crooked posts along 4 m. `broken` 1: its upper rail hangs down at one end; 2: it has fallen but for one post."""
    thing = Thing(seed)
    rng, wood = thing.rng, thing["wood"]
    posts = [np.array((u + rng.normal(0, 5), rng.normal(0, 4), 0.0)) for u in (-105, 105)]
    lean = [np.array((rng.normal(0, 9), rng.normal(0, 9), rng.uniform(98, 124))) for _ in posts]
    for k, (p, d) in enumerate(zip(posts, lean, strict=True)):
        if broken == 2 and k == 1:
            board(wood, p + (0, -40, 6), p + (30, 60, 9), (0, 0, 1), 10, 10, 0.44, 0.6, ())
            continue
        board(wood, p - (0, 0, 25), p + d, (0, -1, 0), 10, 10, 0.44, 0.5, ("start",))
    for high in (48, 88):
        a, b = posts[0] + lean[0] * high / 110 + (-95, -6, 0), posts[1] + lean[1] * high / 110 + (95, -6, 0)
        if broken == 2:
            b = np.array((60.0, -50.0, 5.0 + 0.1 * high))
        elif broken == 1 and high == 88:
            b = b - (30, 0, high * 0.9)
        board(wood, a, b, (0, -1, 0.05), 9, 5, 0.5, 0.5, ())
    return thing


def dry_wall(seed, broken=False):
    """Flat field stones laid dry along 4 m, four courses, knee high, each stone of its own outline; `broken`: a gap where they have fallen out."""
    thing = Thing(seed)
    rng, plain = thing.rng, thing["plain"]

    def slab(long, deep, high, low, middle, lean, frost):
        n = int(rng.integers(5, 8))
        a = 2 * np.pi * (np.arange(n) + rng.uniform(-0.3, 0.3, n)) / n
        edge = np.stack((np.cos(a) * long / 2, np.sin(a) * deep), 1) * rng.uniform(0.86, 1.14, (n, 1))
        stone(plain, edge, high, low, middle, lean, rng.uniform(2.5, 5.5), rng.uniform(0.26, 0.46), frost, 1.5, rng.uniform(0.92, 1.08), 1.5)

    top = 0.0
    for course in range(4):
        u, each = -200.0 + rng.uniform(-12, 0), rng.uniform(15, 21)
        while u < 196:
            long = min(rng.uniform(34, 72), 206 - u)
            if long > 14 and not (broken and -45 < u + long / 2 < 75 and course > 0):
                slab(long, rng.uniform(19, 27), top + each + rng.uniform(-2, 2), top - 5, (u + long / 2, rng.normal(0, 3.5), 0), (rng.normal(0, 0.05), rng.normal(0, 0.04), rng.normal(0, 0.16)), 0.6 if course == 3 else 0.15)
            u += long * rng.uniform(0.86, 1.0)
        top += each
    if broken:
        for _ in range(5):
            slab(rng.uniform(26, 48), rng.uniform(12, 20), rng.uniform(8, 15), -6, (rng.uniform(-45, 75), rng.choice((-1, 1)) * rng.uniform(34, 78), 0), (rng.normal(0, 0.2), rng.normal(0, 0.2), rng.uniform(0, 3)), 0.4)
    return thing


def gravestone(seed, kind=0):
    """A grave's mark, its face toward -X: a stone with a round top, a pointed one, a broken one, a board, or a post with a rag."""
    thing = Thing(seed)
    rng = thing.rng
    wide, high, thick = 34.0, 118.0, 8.5
    if kind == 3:
        wood = thing["wood"]
        board(wood, (0, 0, -14), (rng.normal(0, 2), 0, high * 0.92), (-1, 0, 0), 22, 3.4, 0.5, 0.4, ("start",))
        board(wood, (-2.6, -24, high * 0.62), (-2.6, 25, high * 0.62 + rng.normal(0, 3)), (-1, 0, 0), 11, 2.6, 0.48, 0.4, ())
        return thing
    if kind == 4:
        wood = thing["wood"]
        board(wood, (0, 0, -14), (rng.normal(0, 3), rng.normal(0, 3), high * 1.05), (-1, 0, 0), 9, 9, 0.44, 0.5, ("start",))
        for k in range(4):
            quad(thing["linen"], [(-5, 2 + 6 * k, high * 0.95 - 3 * k), (-5, 8 + 6 * k, high * 0.95 - 3 * k - 2), (-5 + rng.normal(0, 1), 8 + 6 * k, high * 0.80 - 5 * k - rng.uniform(0, 8)), (-5, 2 + 6 * k, high * 0.82 - 4 * k)], 0.5)
        return thing
    plain = thing["plain"]
    t = np.linspace(0, 1, 13)
    if kind == 0:
        top = np.c_[wide * np.cos(np.pi * t), high - wide * 0.8 + wide * 0.8 * np.sin(np.pi * t)]
    elif kind == 1:
        top = np.c_[wide * (1 - 2 * t), high * (0.80 + 0.22 * (1 - np.abs(1 - 2 * t)))]
    else:
        top = np.c_[wide * (1 - 2 * t), high * (0.62 + 0.16 * np.interp(t, np.linspace(0, 1, 7), rng.uniform(-1, 1, 7)) + 0.16 * t)]
    top[:, 0] = np.linspace(wide, -wide, 13) if kind else top[:, 0]
    top[1:-1] += rng.normal(0, 0.9, (11, 2)) * (0 if kind == 0 else 1, 1)
    tone, shift = rng.uniform(0.44, 0.6), rng.uniform(0, 200, 2)
    for face in (-1, 1):
        # BOTH FACES go straight down from each point of the top, so that a broken top leaves no hole.
        low = plain.ring(np.c_[np.full(13, face * thick), top[:, 0], np.full(13, -14.0)], (face, 0, 0), np.c_[top[:, 0], np.full(13, -14.0)] + shift, (tone * 0.8, 0.6, 0))
        up = plain.ring(np.c_[np.full(13, face * thick), top[:, 0], top[:, 1]], (face, 0, 0), top + shift, (tone * (1.0 if face < 0 else 0.8), 1.0, 0))
        plain.faces += [(low + k, low + k + 1, up + k + 1, up + k) if face < 0 else (low + k + 1, low + k, up + k, up + k + 1) for k in range(12)]
    for k in range(12):
        a, b = top[k], top[k + 1]
        way = np.array((0, b[1] - a[1], a[0] - b[0]))
        quad(plain, [(-thick, *a), (-thick, *b), (thick, *b), (thick, *a)], tone * 1.1, 1.0, 0.7, np.array([(0, a[0]), (0, b[0]), (17, b[0]), (17, a[0])]) + shift)
        del way
    for y, z in ((wide, top[0, 1]), (-wide, top[-1, 1])):
        c = [(-thick, y, -14), (thick, y, -14), (thick, y, z), (-thick, y, z)]
        quad(plain, c if y > 0 else c[::-1], tone * 0.85, 0.8)
    return thing


def bed(seed, opened=(False, False)):
    """One cell of a bed of graves: two graves side by side, each a mound, or a hole with the earth beside it. Its stones are pieces of their own and
    stand at x = 120, y = -100 and 100. THE HOLE'S FLOOR IS DUG EARTH with clods, or it reads as water from above; one side of every hole has fallen in."""
    thing = Thing(seed)
    piece = thing["ground"]
    n = 40
    line = np.linspace(-200, 200, n + 1)
    x, y = np.meshgrid(line, line, indexing="ij")
    p = np.stack((x, y), -1) / 100
    lumps, clods, crumbs = noise(p + seed, 0.21, 11), noise(p + seed, 0.085, 12), noise(p + seed, 0.04, 13)
    a = np.radians(CITY_DEGREES)
    c, k = -np.cos(a), -np.sin(a)
    z, fresh, pit = np.zeros(x.shape), np.zeros(x.shape), np.zeros(x.shape)
    torn = 0.045 * lumps + 0.03 * clods + 0.012 * crumbs
    for file, (off, open_) in enumerate(zip((-1.0, 1.0), opened, strict=True)):
        q = p - (1.2, off)
        u, v = q[..., 0] * c + q[..., 1] * k, -q[..., 0] * k + q[..., 1] * c
        if not open_:
            hill = np.exp(-(((u - 1.15) / 1.0) ** 4) - (v / 0.42) ** 4)
            z += 25 * hill * (1 + 0.5 * lumps)
            fresh = np.maximum(fresh, np.clip(hill * 1.2, 0, 1) * 0.7)
            continue
        u = u - 1.2
        long, wide, deep = 1.02, 0.44, 165.0
        fallen = (seed + file) % 3
        sides = [long - u + torn, long + u + torn, wide + v + torn, wide - v + torn]
        bite = np.ones(x.shape)
        for side, d in enumerate(sides):
            bite = np.minimum(bite, smooth(d / 0.58 + 0.25 + 0.5 * torn) if side == (0, 2, 1)[fallen] else smooth(d / 0.17 + 0.35))
        off_ = np.minimum.reduce(sides)
        lip = np.exp(-(((off_ + 0.07) / 0.075) ** 2)) * (off_ < 0.05)
        heap = np.exp(-((u / (0.88 * long)) ** 2) - ((v - (wide + 0.50) * (1 if file else -1)) / 0.30) ** 2)
        down = deep * bite * (1 + 0.10 * lumps) - bite * (1 - bite) * 4 * (5 * clods + 3 * crumbs) - bite * bite * (4.5 * lumps + 5.0 * clods + 2.0 * crumbs)
        z += -down + lip * (3.0 + 2.6 * clods + 1.2 * crumbs) + (1 - bite) * heap * (30 + 9 * lumps + 7 * clods + 4 * crumbs)
        fresh = np.maximum(fresh, np.clip(1.9 * heap + 1.5 * bite + lip + 0.55 * np.exp(-((u / long) ** 2) * 0.8 - (v / wide) ** 2 * 0.35) * (1 + clods), 0, 1))
        pit = np.maximum(pit, smooth((down - 25) / 105))
    # LEVEL AT ITS SIDES, where the next cell begins.
    rim = smooth((200 - np.maximum(np.abs(x), np.abs(y))) / 22)
    z, fresh = z * rim, fresh * rim
    gx, gy = np.gradient(z, line, line)
    way = np.stack((-gx, -gy, np.ones(x.shape)), -1).reshape(-1, 3)
    frost = smooth(1.0 - 1.6 * fresh)
    piece.ring(np.c_[x.ravel(), y.ravel(), z.ravel()], way, np.c_[x.ravel(), y.ravel()] + 200.0, np.c_[fresh.ravel(), 1 - 0.9 * pit.ravel(), frost.ravel()])
    index = np.arange((n + 1) ** 2).reshape(n + 1, n + 1)
    piece.faces += [(int(index[i, j]), int(index[i + 1, j]), int(index[i + 1, j + 1]), int(index[i, j + 1])) for i in range(n) for j in range(n)]
    return thing


def tree(seed, size=1.0, spread=1.0):
    """A bare old beech: the trunk splits, and every branch splits again, down to twigs."""
    thing = Thing(seed)
    rng, bark = thing.rng, thing["wood"]

    def grow(at, way, long, r, depth):
        n = (9, 6, 5, 4, 3)[depth]
        points, d = [at], way / np.linalg.norm(way)
        for _ in range(n - 1):
            d = d + rng.normal(0, 0.16 + 0.03 * depth, 3) + (0, 0, 0.05 if depth < 3 else 0.0)
            d /= np.linalg.norm(d)
            points.append(points[-1] + d * long / (n - 1))
        points = np.array(points)
        t = np.linspace(0, 1, n)
        radii = r * (1 - 0.42 * t if depth < 4 else 1 - 0.85 * t)
        if not depth:
            radii = radii * (1 + 0.95 * np.exp(-t * 9))
        rod(bark, points, radii, (8, 6, 5, 4, 3)[depth], 0.30 + 0.04 * depth, 0.55 if depth < 3 else 0.3, 0.0, 1.0)
        if depth == 4:
            return
        for k in range((3, 3, 3, 2)[depth]):
            j = n - 1 if k == 0 else int(rng.integers(n // 2, n))
            aside = rng.normal(0, 1, 3)
            aside -= d * (aside @ d)
            aside /= np.linalg.norm(aside)
            open_ = rng.uniform(0.35, 0.62) if k == 0 else rng.uniform(0.65, 1.15)
            grow(points[j], d * np.cos(open_) + aside * np.sin(open_) * spread, long * rng.uniform(0.60, 0.80) * (0.75 if not depth else 1), radii[j] * (0.86 if k == 0 else rng.uniform(0.5, 0.72)), depth + 1)

    grow(np.array((0, 0, -30.0)), np.array((rng.normal(0, 0.12), rng.normal(0, 0.12), 1.0)), 640 * size, 44 * size, 0)
    return thing


def tuft(seed, blades=12):
    """Dead grass: a tuft of bent blades, pale as straw."""
    thing = Thing(seed)
    rng, grass = thing.rng, thing["grass"]
    for _ in range(blades):
        foot = np.array((*rng.normal(0, 5, 2), -1.0))
        a, high, bend = rng.uniform(0, 2 * np.pi), rng.uniform(14, 44), rng.uniform(0.2, 0.9)
        out, across = np.array((np.cos(a), np.sin(a), 0)), np.array((-np.sin(a), np.cos(a), 0))
        mid, tip = foot + out * high * 0.25 * bend + (0, 0, high * 0.6), foot + out * high * 0.75 * bend + (0, 0, high * (1 - 0.35 * bend))
        tone = rng.uniform(0.35, 0.65)
        k = grass.ring([foot - across * 0.9, foot + across * 0.9, mid + across * 0.6, mid - across * 0.6, tip], np.cross(across, tip - foot), np.zeros((5, 2)), np.array([(tone * 0.6, 0.6, 0), (tone * 0.6, 0.6, 0), (tone, 1, 0.3), (tone, 1, 0.3), (tone * 1.1, 1, 0.5)]))
        grass.faces += [(k, k + 1, k + 2, k + 3), (k + 3, k + 2, k + 4)]
    return thing


def well(seed):
    """A ring of field stones, a roller on two posts and what is left of its little roof."""
    thing = Thing(seed)
    rng, plain, wood = thing.rng, thing["plain"], thing["wood"]
    for row in range(4):
        n = 11
        for a in 2 * np.pi * (np.arange(n) + 0.5 * (row % 2)) / n + rng.normal(0, 0.02, n):
            r = 92 + rng.normal(0, 2)
            stone(plain, oblong(-24, 24, -17, 17) + rng.normal(0, 1.5, (4, 2)), 20.0 * row + 16, 20.0 * row - 6, (r * np.cos(a), r * np.sin(a), 0), (0, 0, a + np.pi / 2), 4.0, rng.uniform(0.42, 0.6), 0.5 if row == 3 else 0.0, 1.5, 1.0, 1.5)
    lathe(thing["dark"], (0, 0, 0), [(82, 26), (0.1, 26)], 12, 0.5)
    for u in (-1, 1):
        board(wood, (u * 104, 0, -10), (u * 100, 4, 215), (0, -1, 0), 15, 15, 0.44, 0.4, ("start",))
    board(wood, (-120, 2, 180), (122, 4, 184), (0, 0, 1), 13, 13, 0.42, 0.4, ())
    for k in (-1, 1):
        for u in np.arange(-130, 131, 26):
            if rng.random() < 0.72:
                board(wood, (u, k * 4, 262), (u + rng.normal(0, 3), k * 92, 196), (0, k * 0.72, 0.7), 24, 2.2, ROOF_TONE, 0.75, ())
    return thing


def spade(seed):
    thing = Thing(seed)
    wood = thing["wood"]
    board(wood, (0, 0, 2), (0, 0, 104), (0, -1, 0), 4.2, 4.2, 0.5, 0.2, ())
    board(wood, (-9, 0, 104), (9, 0, 104), (0, -1, 0), 4, 4, 0.5, 0.2, ())
    board(thing["iron"], (0, 0, -24), (0, 0, 6), (0, -1, 0), 19, 1.0, 0.45, 0.0, ())
    return thing


def table(seed):
    """Supper, left standing before a house: a table, a bench that has fallen over."""
    thing = Thing(seed)
    rng, wood = thing.rng, thing["wood"]
    up = np.array((0, 0, 1.0))
    for v in (-27, -9, 9, 27):
        board(wood, (-84, v, 74), (84, v + rng.normal(0, 0.6), 74), up, 17.4, 2.6, 0.52, 0.6, ())
    for u in (-70, 70):
        for v in (-24, 24):
            board(wood, (u, v, 0), (u, v, 72.5), (0, -1, 0), 7, 7, 0.46, 0.0, ("start", "end"))
    board(wood, (-75, -70, 9), (70, -62, 9), (0, -1, 0.1), 24, 3, 0.5, 0.5, ())
    lathe(thing["plain"], (30, 8, 75.3), [(7.5, 0), (10, 4.5), (8.5, 4.5), (6, 1.2), (0.1, 1.2)], 8, 0.5)
    return thing


def chapel(seed):
    """Stone below, shakes above: 24 x 12 m. Its door looks at the city from under the tower; the nave's roof has fallen in but for a ring along the eaves,
    and a tall crooked spire stands over the door. THE STAIRS DOWN begin behind the sill, in the tower's foot."""
    thing = Thing(seed)
    rng, wall, plain, wood = thing.rng, thing["stone"], thing["plain"], thing["wood"]
    hx, hy, walls, roof, t, thick = 820.0, 430.0, 520.0, 640.0, 270.0, 75.0
    shift = np.array((395.0, 0.0, 0.0))

    def masonry(a, b, high, openings=(), tone=0.5):
        """A wall of stone from `a` to `b`, its outer side to the right; `high` a height or a function of the way along; `openings`: (from, to, low, top)."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        long = np.linalg.norm(b - a)
        way = (b - a) / long
        out = np.array((way[1], -way[0]))
        cuts = sorted({0.0, long, *np.arange(100.0, long, 100.0), *[c for o in openings for c in o[:2]]})
        begin = rng.uniform(0, 400)
        for u0, u1 in zip(cuts, cuts[1:], strict=False):
            tops = [high(u) if callable(high) else high for u in (u0, u1)]
            tops = [top - 26 * (0.5 + 0.5 * noise(np.array((u + begin, long)), 90.0, 31)) for top, u in zip(tops, (u0, u1), strict=True)]
            spans = [(0.0, None)]
            for o0, o1, z0, z1 in openings:
                if o0 <= (u0 + u1) / 2 <= o1:
                    spans = [(0.0, z0), (z1, None)] if z0 > 0 else [(z1, None)]
            for face, depth in ((1, 0.0), (-1, thick)):
                p0, p1 = a + way * u0 - out * depth, a + way * u1 - out * depth
                for low, top in spans:
                    z = [top, top] if top is not None else tops
                    if min(z) - low < 4:
                        continue
                    c = [(*p0, low), (*p1, low), (*p1, z[1]), (*p0, z[0])]
                    place = np.array([(u0 + begin, low), (u1 + begin, low), (u1 + begin, z[1]), (u0 + begin, z[0])])
                    quad(wall, c[::-1] if face > 0 else c, tone * (1.0 if face > 0 else 0.6), [0.55, 0.55, 1.0, 1.0] if face < 0 else [1.0, 1.0, 0.7, 0.7][::1], 0.0, place[::-1] if face > 0 else place)
            # ITS TOP, broken and frosted.
            p0, p1 = a + way * u0, a + way * u1
            quad(plain, [(*p0, tops[0]), (*p1, tops[1]), (*(p1 - out * thick), tops[1]), (*(p0 - out * thick), tops[0])][::-1], 0.5, 1.0, 0.6)

    gable = lambda s: walls + roof * (1 - np.abs(s / (2 * hy) - 0.5) * 2)  # noqa: E731
    side = [(k - 45, k + 45, 190, 400) for k in (330, 700, 1070, 1400)]
    mark = thing.mark()
    masonry((hx, -hy), (hx, hy), gable)
    masonry((-hx, -hy), (hx, -hy), walls, side)
    masonry((hx, hy), (-hx, hy), walls, side)
    masonry((-hx, hy), (-hx, -hy), gable, [(hy - 95, hy + 95, 0, 330)])
    for k in (-1, 1):
        # THE NAVE'S ROOF HAS FALLEN IN: a ring of shakes along the eaves and at both ends, the rafters bare.
        roof_side(thing, 2 * hx, hy, walls, roof, k, (0.55, 40.0), 6, lambda m, part, k=k: np.abs(m - 90 * k) < 640 * (0.94 - 0.55 * part) + 90 * noise(np.c_[m, np.full(len(m), 330 * part + 77.0 * k)], 110.0, 15))
        for u in np.linspace(-hx + 60, hx - 60, 13):
            short = rng.uniform(0.35, 1.0) if abs(u) < 600 else 1.0
            board(wood, (u, k * (hy + 20), walls - 20), (u + rng.normal(0, 10), k * (hy + 20) * (1 - short), walls - 20 + (roof + 15) * short), (0, k * 0.8, 0.6), 14, 14, 0.36, 0.4, ("back", "start"))
        for u in (-620, -250, 120, 470, 800):
            stone(plain, oblong(-42, 42, -66, 66), 300, -10, (u, k * (hy + 62), 0), (0, 0, 0), 9.0, 0.5, 0.5, 0.0, 1.0, 0.0)
            stone(plain, oblong(-36, 36, -44, 44), 455, 290, (u, k * (hy + 48), 0), (0, 0, 0), 14.0, 0.52, 0.6, 0.0, 1.0, 0.0)
    # THE TOWER over the door.
    high = 1330.0
    masonry((-hx - 2 * t, t), (-hx - 2 * t, -t), high, [(t - 100, t + 100, 0, 350)])
    masonry((-hx - 2 * t, -t), (-hx, -t), high)
    masonry((-hx, t), (-hx - 2 * t, t), high)
    masonry((-hx, -t), (-hx, t), high, [(0, 2 * t, 0, 700)])
    a = 2 * np.pi * (np.arange(9) + 0.5) / 8
    middle = np.array((-hx - t, 0.0, 0.0))
    for i in range(8):
        p0, p1 = np.array((np.cos(a[i]), np.sin(a[i]))), np.array((np.cos(a[i + 1]), np.sin(a[i + 1])))
        face = np.array((*(p0 + p1), 0.6))
        for row in range(9):
            f0, f1 = row / 9, (row + 1.16) / 9
            r0, r1 = 350 * (1 - f0) ** 1.12 + 6, 350 * max(1 - f1, 0) ** 1.12 + 6
            for j in range(3):
                if rng.random() < 0.05:
                    continue
                u = (j + 0.5) / 3
                low, top = np.array((*((p0 + (p1 - p0) * u) * (r0 + 5)), 1320 + 1150 * f0)), np.array((*((p0 + (p1 - p0) * u) * r1), 1320 + 1150 * f1))
                board(wood, middle + top, middle + low, face, np.linalg.norm(p1 - p0) * (r0 + r1) / 2 / 3 - 1.0, 3.0, ROOF_TONE, 0.7, ("back", "start"))
    # THREE LOW STEPS up to the door, each of five worn stones, and the sill.
    for k in range(3):
        for j, v in enumerate(np.linspace(-1, 1, 5)):
            stone(plain, oblong(-27, 27, -(47 + 8 * k) + 1, (47 + 8 * k) - 1) + rng.normal(0, 1.0, (4, 2)), 44.0 - 14 * k - 3.0 * (1 - abs(v)), -8, (-hx - 2 * t - 30 - 50 * k, v * (190 + 32 * k), 0), (rng.normal(0, 0.02), rng.normal(0, 0.02), 0), 3.0, rng.uniform(0.5, 0.62), 0.25, 0.0, 1.0, 1.0)
            del j
    quad(plain, [(-hx - 2 * t, -100, 46), (-hx - 2 * t + 260, -100, 46), (-hx - 2 * t + 260, 100, 46), (-hx - 2 * t, 100, 46)], 0.62)
    # THE STAIRS go down into the dark from the fourth flag.
    quad(thing["dark"], [(-hx - 2 * t + 150, -95, 47), (-hx - 2 * t + 520, -95, 47), (-hx - 2 * t + 520, 95, 47), (-hx - 2 * t + 150, 95, 47)], 0.5)
    # ONE LEAF OF THE DOOR hangs by its lower hinge, the other lies on the steps.
    out_ = -hx - 2 * t - 8
    for k in range(4):
        foot = np.array((out_ - 6 - 20 * k, -100 - 10 * k, 46.0))
        board(wood, foot, foot + (-12, 4, 300), (-0.45, -0.9, 0), 23, 3.4, 0.5, 0.3, ())
        board(wood, (out_ - 70 - 24 * k, 30, 40 - 13 * k), (out_ - 78 - 24 * k, 330, 34 - 13 * k), (0.25, 0, 1), 23, 3.4, 0.5, 0.5, ())
    # INSIDE: the ends of the pews on both sides of the way, seen through the fallen roof.
    for i in range(7):
        for s in (-1, 1):
            u = -hx + 150 + 170 * i
            board(wood, (u, s * 80, 50), (u + rng.normal(0, 6), s * 350, 50), (0, 0, 1), 38, 4.8, 0.44, 0.6, ())
            board(wood, (u + 21, s * 80, 78), (u + 21, s * 350, 78), (-1, 0, 0), 48, 4.4, 0.44, 0.4, ())
    quad(plain, [(-hx, -hy + thick, 2), (hx - thick, -hy + thick, 2), (hx - thick, hy - thick, 2), (-hx, hy - thick, 2)], 0.34, 1.0, 0.5)

    def crooked(p):
        # THE SPIRE BENDS to one side, more and more towards its tip.
        bend = (np.clip(p[:, 2] - 1300, 0, None) / 1170) ** 1.7
        return np.c_[p[:, 0] - 40 * bend, p[:, 1] - 165 * bend, p[:, 2] - 15 * bend] + shift

    thing.move(mark, warp=crooked)
    return thing


THINGS = {f"house_{form}_{v}": (lambda s, form=form: house(s, form), 5100 + 10 * v + k) for k, form in enumerate(FORMS) for v in (1, 2)}
THINGS |= {"house_lit": (lambda s: house(s, "chimney", True), 5109), "shed": (shed, 5121), "chapel": (chapel, 5131), "well": (well, 5141), "cart_1": (cart, 5151), "cart_2": (lambda s: cart(s, 2), 5152)}
THINGS |= {"coffin_closed": (coffin, 5161), "coffin_ajar": (lambda s: coffin(s, "ajar"), 5162), "coffin_open": (lambda s: coffin(s, "open"), 5163), "coffin_lid": (lambda s: coffin(s, "lid"), 5164)}
THINGS |= {"fence_1": (fence, 5171), "fence_2": (fence, 5172), "fence_hangs": (lambda s: fence(s, 1), 5173), "fence_fallen": (lambda s: fence(s, 2), 5174)}
THINGS |= {"wall_1": (dry_wall, 5181), "wall_2": (dry_wall, 5182), "wall_broken": (lambda s: dry_wall(s, True), 5183)}
THINGS |= {f"gravestone_{k + 1}": (lambda s, k=k: gravestone(s, k), 5191 + k) for k in range(5)}
THINGS |= {"bed_closed_1": (bed, 5201), "bed_closed_2": (bed, 5202), "bed_open_1": (lambda s: bed(s, (True, True)), 5203), "bed_open_2": (lambda s: bed(s, (True, True)), 5204),
           "bed_left": (lambda s: bed(s, (True, False)), 5205), "bed_right": (lambda s: bed(s, (False, True)), 5206)}
THINGS |= {f"tree_{k}": (lambda s, k=k: tree(s, (1.0, 1.2, 0.85, 1.1)[k - 1], (1.0, 0.8, 1.2, 1.0)[k - 1]), 5210 + k) for k in range(1, 5)}
THINGS |= {f"tuft_{k}": (lambda s, k=k: tuft(s, 8 + 3 * k), 5220 + k) for k in range(1, 4)} | {"spade": (spade, 5231), "table": (table, 5232)}
#: At most so many triangles: what stands a few times on a floor, and everything else, which stands often.
MOST = {name: 9000 for name in THINGS if name.startswith("house")} | {"chapel": 20000, "shed": 3000, "well": 3000, "cart_1": 3000, "cart_2": 3000} | {name: 3500 for name in THINGS if name.startswith(("bed", "tree"))} | {name: 1500 for name in THINGS if name.startswith("wall")}
OFTEN = 900


def numbers():
    for name, (make, seed) in THINGS.items():
        thing = make(seed)
        low, high, wrong, of = np.full(3, 9e9), np.full(3, -9e9), 0, 0
        for piece in thing.values():
            at, way, _, _ = piece.whole()
            low, high = np.minimum(low, at.min(0)), np.maximum(high, at.max(0))
            wrong += sum(np.dot(np.cross(at[f[1]] - at[f[0]], at[f[2]] - at[f[0]]), way[list(f)].mean(0)) < -1e-6 for f in piece.faces)
            of += len(piece.faces)
        most = MOST.get(name, OFTEN)
        print(f"{name:16} triangles {thing.triangles():6} of {most:6}{'  TOO MANY' if thing.triangles() > most else ''}  wrong {wrong} of {of}  {low.round()} to {high.round()} ", {k: p.triangles() for k, p in thing.items()})


def mesh_of(name, thing):
    """One Blender mesh with a material for each look, named `village_<look>`."""
    import bpy

    at, way, place, tint, faces, look = [], [], [], [], [], []
    many = 0
    mesh = bpy.data.meshes.new(name)
    for number, (which, piece) in enumerate(thing.items()):
        a, b, c, d = piece.whole()
        at.append(a), way.append(b), place.append(c), tint.append(d)
        faces += [tuple(k + many for k in f) for f in piece.faces]
        look += [number] * len(piece.faces)
        many += len(a)
        mesh.materials.append(bpy.data.materials.get(f"village_{which}") or bpy.data.materials.new(f"village_{which}"))
    at, way, place, tint = (np.concatenate(k) for k in (at, way, place, tint))
    mesh.from_pydata(at.tolist(), [], faces)
    if len(mesh.polygons) != len(faces) or mesh.validate():
        raise RuntimeError(f"{name}: Blender dropped or changed a face")
    corner = np.empty(len(mesh.loops), int)
    mesh.loops.foreach_get("vertex_index", corner)
    mesh.uv_layers.new(name="UVMap").uv.foreach_set("vector", place[corner].astype(np.float32).ravel())
    mesh.color_attributes.new("Col", "FLOAT_COLOR", "CORNER").data.foreach_set("color", np.c_[tint, np.ones(len(tint))][corner].astype(np.float32).ravel())
    mesh.polygons.foreach_set("material_index", look)
    mesh.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
    mesh.normals_split_custom_set_from_vertices(way.tolist())
    return mesh


def export(folder, only=()):
    import bpy

    folder.mkdir(parents=True, exist_ok=True)
    for name, (make, seed) in ((n, t) for n, t in THINGS.items() if not only or n in only):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.context.scene.unit_settings.scale_length = 0.01
        thing = make(seed)
        body = bpy.data.objects.new(name, mesh_of(name, thing))
        bpy.context.scene.collection.objects.link(body)
        body.select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="FACE",
                                 axis_forward="-Z", axis_up="Y", colors_type="LINEAR")
        print("VILLAGE file", name, "triangles", thing.triangles(), flush=True)


if __name__ == "__main__":
    if "--" in sys.argv:
        folder, *only = sys.argv[sys.argv.index("--") + 1 :]
        export(pathlib.Path(folder), only)
    else:
        numbers()
