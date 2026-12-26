"""The large things of the lava islands as models for the game: furnace, cages, anvil, spikes, the horns that hold the roads' chains, and what the
fire has left: houses, well, cart, trees, crags and heaps of broken lava.

    blender --background --factory-startup --python tools/models/lava_things.py -- <folder> [only these]
    python tools/models/lava_things.py            # only the numbers of each thing, no Blender

Centimetres, up is up, 0 is the ground, the middle of the ground it covers in the origin. THE GAME'S CAMERA ALWAYS LOOKS ALONG +X, so a thing's front is
-X, and faces that only its back would show are left out. What is made for a place before walked ground stands no higher than 85 cm (`LOW`).

A thing is made of up to seven looks, one `Piece` for each: iron, stone (black, what the demons have cut), wall (the land's own field stone), rock (the
islands'), wood (burnt) and fire. Every corner holds a colour as in `lava_road.py`: red how bright, green how much light reaches it, blue how much ash
lies on it; on fire, red is how hot it is. FIRE IS ONLY INSIDE THE FURNACE'S MOUTH.
"""

from __future__ import annotations

import itertools
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from lava_road import IRON_CM, STONE_CM, Piece, chain, oblong, rivets, stone, turned  # noqa: E402

LOW = 85.0
WOOD_CM = 200.0
LOOKS = {"iron": IRON_CM, "stone": STONE_CM, "wall": STONE_CM, "rock": STONE_CM, "clinker": 200.0, "wood": WOOD_CM, "fire": 100.0}


class Thing(dict):
    """Its looks by name, each made when it is first asked for."""

    def __init__(self, seed):
        super().__init__()
        self.seed, self.rng = seed, np.random.default_rng(seed)

    def __missing__(self, look):
        self[look] = Piece(self.seed * 10 + list(LOOKS).index(look), LOOKS[look])
        self[look].grain = look == "wood"
        return self[look]

    def triangles(self):
        return sum(p.triangles() for p in self.values())


# shapes --------------------------------------------------------------------------------------------------------------------------


def smooth(line, n):
    """`n` places on a line that runs through all of `line` (Catmull-Rom)."""
    p = np.asarray(line, float)
    p = np.vstack((2 * p[0] - p[1], p, 2 * p[-1] - p[-2]))
    t = np.linspace(0, len(p) - 3 - 1e-9, n)
    k, f = t.astype(int), (t % 1)[:, None]
    a, b, c, d = (p[k + i] for i in range(4))
    return 0.5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f**2 + (3 * b - a - 3 * c + d) * f**3)


def rod(piece, line, radii, around=6, tone=0.42, ash=0.0, rough=0.0, light=1.0, end=False):
    """A round bar along a line. `rough` dents it; `end` closes its far end."""
    line = np.asarray(line, float)
    n = len(line)
    r = np.broadcast_to(np.asarray(radii, float), n)
    way = np.gradient(line, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    side = np.cross(way[0], (0, 0, 1.0) if abs(way[0][2]) < 0.9 else (0, 1.0, 0))
    turn = 2 * np.pi * np.arange(around) / around
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    shift, first = piece.rng.uniform(0, piece.picture, 2), None
    dent = 1 + piece.rng.normal(0, rough, (n, around)) if rough else np.ones((n, around))

    def place(round_, far):
        # THE GRAIN OF BURNT WOOD runs along the picture's first side.
        far = np.full(around, far)
        return np.c_[far, round_] if piece.grain else np.c_[round_, far]

    slim = np.gradient(r, np.maximum(run, 1e-9)) if n > 2 and np.all(np.diff(run) > 0) else np.zeros(n)
    for k in range(n):
        side = side - way[k] * (side @ way[k])
        side /= np.linalg.norm(side)
        up = np.cross(way[k], side)
        out = np.cos(turn)[:, None] * side + np.sin(turn)[:, None] * up
        ring = piece.ring(line[k] + out * (r[k] * dent[k])[:, None], out - way[k] * slim[k], place(turn * max(r.max(), 1.0), run[k]) + shift,
                          np.c_[np.full(around, tone), np.full(around, light), ash * np.clip(out[:, 2], 0, 1)])
        if first is not None:
            piece.faces += [(first + j, first + (j + 1) % around, ring + (j + 1) % around, ring + j) for j in range(around)]
        first = ring
    if end:
        cap = piece.ring(line[-1] + (np.cos(turn)[:, None] * side + np.sin(turn)[:, None] * np.cross(way[-1], side)) * r[-1], way[-1], np.stack((np.cos(turn), np.sin(turn)), 1) * r[-1] + shift, (tone * 0.9, light, 0))
        piece.faces.append(tuple(range(cap, cap + around)))


def horn(piece, line, r, around=8, n=9, tone=0.42, tip=0.05, light=1.0):
    """A forged spike along a bent line, thick at its foot."""
    t = np.linspace(0, 1, n)
    rod(piece, smooth(line, n), r * (1 - t) ** 0.75 + tip * r, around, tone, rough=0.03, light=light)


def beam(piece, a, b, wide, thick, tone=0.5, roll=0.0, ash=0.0, soft=1.2):
    """A squared timber or bar from one place to another."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    d = b - a
    long = np.linalg.norm(d)
    stone(piece, oblong(-long / 2, long / 2, -wide / 2, wide / 2), thick / 2, -thick / 2, (a + b) / 2, (roll, -np.arcsin(d[2] / long), np.arctan2(d[1], d[0])), soft, tone, ash)


def lathe(piece, middle, outline, around, tone=0.42, light=1.0, part=(0.0, 2 * np.pi), ash=0.0):
    """A shape turned round a standing line. `outline`: (radius, height), from its foot on the outside; `light` may differ for each."""
    outline = np.asarray(outline, float)
    whole = part[1] - part[0] > 6.28
    a = np.linspace(*part, around + 1)
    light = np.broadcast_to(np.asarray(light, float), len(outline))
    for k, ((r0, z0), (r1, z1)) in enumerate(zip(outline, outline[1:], strict=False)):
        out = np.stack((np.cos(a), np.sin(a)), 1)
        face = np.array((z1 - z0, -(r1 - r0)))
        face /= np.linalg.norm(face)
        ways = np.c_[out * face[0], np.full(len(a), face[1])]
        far = np.hypot(r1 - r0, z1 - z0)
        rows = [piece.ring(np.c_[out * r + middle[:2], np.full(len(a), z + middle[2])], ways, np.c_[a * max(r0, r1), np.full(len(a), k * 31.0 + s * far)], (tone, light[k + s], ash * max(0.0, face[1])))
                for s, (r, z) in enumerate(((r0, z0), (r1, z1)))]
        piece.faces += [(rows[0] + j, rows[0] + j + 1, rows[1] + j + 1, rows[1] + j) for j in range(around)]
    return whole


def finer(ball, faces):
    """Every triangle of a ball in four."""
    q, known, fine = ball.tolist(), {}, []

    def between(a, b):
        key = (min(a, b), max(a, b))
        if key not in known:
            m = np.asarray(q[a]) + np.asarray(q[b])
            known[key] = len(q)
            q.append((m / np.linalg.norm(m)).tolist())
        return known[key]

    for a, b, c in faces:
        x, y, z = between(a, b), between(b, c), between(c, a)
        fine += [(a, x, z), (b, y, x), (c, z, y), (x, y, z)]
    return np.array(q), fine


def smallest_ball():
    g = (1 + 5**0.5) / 2
    p = np.array([(-1, g, 0), (1, g, 0), (-1, -g, 0), (1, -g, 0), (0, -1, g), (0, 1, g), (0, -1, -g), (0, 1, -g), (g, 0, -1), (g, 0, 1), (-g, 0, -1), (-g, 0, 1)], float)
    f = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)]
    return p / np.linalg.norm(p, axis=1, keepdims=True), f


SMALL = smallest_ball()
LARGE = finer(*SMALL)
HUGE = finer(*LARGE)


def rocks(piece, at, size, flat=0.75, tone=0.5, ash=0.6, large=(17.0, 38.0)):
    """Broken stones: each a ball that ten to sixteen planes have been struck off, worn a little. `large`: from which size on it has 80 and 320 faces."""
    rng = piece.rng
    at = np.asarray(at, float).reshape(-1, 3)
    for middle, r in zip(at, np.broadcast_to(size, len(at)), strict=True):
        ball, faces = SMALL if r < large[0] else LARGE if r < large[1] else HUGE
        cuts = rng.normal(0, 1, (rng.integers(10, 17), 3))
        cuts /= np.linalg.norm(cuts, axis=1, keepdims=True)
        deep = rng.uniform(0.58, 0.97, len(cuts))
        share = ball @ cuts.T
        reach = np.minimum(1.04, np.min(np.where(share > 0.05, deep / np.maximum(share, 0.05), 9), axis=1))
        # DENTS in its faces, larger and smaller ones, so none is level.
        k = rng.normal(0, 1, (3, 3)) * np.array([[2.5], [5.0], [9.0]])
        reach = reach + sum(h * np.sin(ball @ k[i] + rng.uniform(0, 6)) for i, h in enumerate((0.030, 0.020, 0.014)))
        shape = turned(ball * reach[:, None] * (1, rng.uniform(0.65, 1.0), flat), (rng.normal(0, 0.2), rng.normal(0, 0.2), rng.uniform(0, 6.28))) * r
        corner = np.array(faces)
        p = shape[corner]
        ways = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
        round_ = np.zeros_like(shape)
        for j in range(3):
            np.add.at(round_, corner[:, j], ways)
        round_ /= np.maximum(np.linalg.norm(round_, axis=1, keepdims=True), 1e-9)
        t = tone * rng.uniform(0.80, 1.2)
        shift = rng.uniform(0, piece.picture, 2)
        for f, q, way in zip(faces, p, ways, strict=True):
            long = np.linalg.norm(way)
            if long < 1e-6 or q[:, 2].max() + middle[2] < -4:
                continue
            way = way / long
            axis = int(np.argmax(np.abs(way)))
            high = np.clip((q[:, 2] + middle[2]) / max(r, 1) + 0.5, 0.35, 1)
            # EDGES ARE WORN: half its own face, half what its neighbours say.
            soft = way + 0.9 * round_[list(f)]
            first = piece.ring(q + middle, soft, np.delete(q, axis, 1) + shift, np.c_[np.full(3, t), high, ash * np.clip(soft[:, 2] * 0.75 - 0.35, 0, 1)])
            piece.faces.append((first, first + 1, first + 2))


def wavy(rng, long, *waves):
    """A line of chance: sums of waves (how long, how high)."""
    parts = [(2 * np.pi / w, h, rng.uniform(0, 6.28), rng.uniform(0, 6.28)) for w, h in waves]
    return lambda u: sum(h * 0.7 * (np.sin(k * u + a) + np.sin(1.7 * k * u + b)) for k, h, a, b in parts)


# what the demons have built ------------------------------------------------------------------------------------------------------


def girth(z):
    return np.interp(z, (0, 60, 150, 250, 330, 380), (236, 232, 210, 172, 150, 154))


def furnace(seed):
    """A kiln of black stone, almost five metres high, that iron claws hold; its mouth has teeth, and coals burn behind them. Slag and iron lie beside it."""
    thing = Thing(seed)
    rng, iron, black, fire = thing.rng, thing["iron"], thing["stone"], thing["fire"]

    def at(a, r, z):
        """`a` is counted from the mouth, which looks along -X."""
        a = np.asarray(a, float) + np.pi
        return np.stack(np.broadcast_arrays(np.asarray(r, float) * np.cos(a), np.asarray(r, float) * np.sin(a), np.asarray(z, float)), -1)

    z, row = -6.0, 0
    while z < 372:
        high = rng.uniform(23, 33)
        middle = z + high / 2
        r = float(girth(middle))
        n = int(2 * np.pi * r / rng.uniform(46, 64))
        a = (np.arange(n) + 0.5 * (row % 2) + rng.uniform(-0.14, 0.14, n)) * 2 * np.pi / n + 0.2 * row
        a = (a + np.pi) % (2 * np.pi) - np.pi
        half = np.pi * r / n
        mouth = 92 * np.sqrt(np.clip(1 - np.clip((middle - 80) / 98, 0, 1) ** 2, 0, 1)) if middle < 172 else -99
        for each in a[(np.abs(a) < 2.05) & (np.abs(a) * r > mouth + 0.55 * half)]:
            wide = np.clip(half * rng.uniform(0.94, 1.02) - 0.6, 14, 34)
            stone(black, oblong(-24, 24, -wide, wide), high / 2 - 0.7, -high / 2, at(each, r + rng.normal(0, 2.2), middle), (rng.normal(0, 0.02), rng.normal(0, 0.02), each + np.pi), 2.8, 0.5 * (1 - 0.28 * np.exp(-abs(each) * r / 90) * (middle < 260)), 0.35)
        z += high
        row += 1
    # WHAT IS BEHIND THE STONES, and the throat, which is dark.
    lathe(black, (0, 0, 0), [(212, -5), (212, 90), (186, 200), (150, 300), (130, 364), (112, 372), (96, 330), (90, 250)], 28, 0.26, (0.3, 0.5, 0.5, 0.5, 0.7, 0.8, 0.25, 0.05), (np.pi + 0.46, 3 * np.pi - 0.46))
    lathe(black, (0, 0, 0), [(208, 182), (186, 200), (150, 300), (130, 364)], 8, 0.26, 0.4, (np.pi - 0.46, np.pi + 0.46))
    lathe(black, (0, 0, 0), [(90, 250), (3, 246)], 16, 0.12, 0.05)
    # ITS FIRE: a bed of coals that climbs toward the back, and the cave behind the teeth, lit red from below.
    bed = np.linspace(0, 1, 7)
    cave = [np.c_[np.full(9, -214 + 190 * s), np.linspace(-1, 1, 9) * (92 - 22 * s), 6 + 58 * s + rng.normal(0, 2, 9)] for s in bed]
    rows = [fire.ring(c, (-0.3, 0, 1), c[:, :2], np.c_[(0.16 + 0.62 * s) * (1 - 0.55 * np.linspace(-1, 1, 9) ** 2), np.ones(9), np.zeros(9)]) for c, s in zip(cave, bed, strict=True)]
    fire.faces += [(p + j, q + j, q + j + 1, p + j + 1) for p, q in zip(rows, rows[1:], strict=False) for j in range(8)]
    turn = np.linspace(0, np.pi, 13)
    arch = np.c_[np.cos(turn), np.sin(turn)]
    rows = []
    for s in (0.0, 0.5, 1.0):
        p = np.c_[np.full(13, -192 + 166 * s), arch[:, 0] * (90 - 22 * s), 64 + arch[:, 1] * (76 - 8 * s)]
        p[[0, -1], 2] = 0
        rows.append(fire.ring(p, np.c_[np.zeros(13), -arch], np.c_[turn * 90, np.full(13, s * 180)], np.c_[(0.06 + 0.24 * s**2) * (1.15 - 0.7 * arch[:, 1]), np.ones(13), np.zeros(13)]))
    fire.faces += [(p + j, p + j + 1, q + j + 1, q + j) for p, q in zip(rows, rows[1:], strict=False) for j in range(12)]
    back = fire.ring(np.c_[np.full(13, -26.0), arch[:, 0] * 68, np.r_[0, 70 + arch[1:-1, 1] * 68, 0]], (-1, 0, 0), arch * 60, np.c_[0.55 - 0.38 * arch[:, 1], np.ones(13), np.zeros(13)])
    fire.faces.append(tuple(range(back, back + 13))[::-1])
    n = 58
    s = rng.random(n) ** 0.8
    rocks(fire, np.c_[-212 + 180 * s, rng.uniform(-1, 1, n) * (84 - 20 * s), 10 + 58 * s + rng.uniform(0, 8, n)], rng.uniform(7, 16, n), 0.8, 0.46, 0, (99.0, 99.0))
    # ITS MOUTH: an iron frame with teeth from above and below.
    t = np.linspace(0, np.pi, 15)
    frame = np.r_[[(-0.38 * 242, -4)], np.c_[-94 * np.cos(t), 80 + 100 * np.sin(t)], [(0.38 * 242, -4)]]
    rod(iron, at(frame[:, 0] / 244, 246 - 0.12 * frame[:, 1], frame[:, 1]), 14.5, 8, 0.40, rough=0.05)
    for x in (-70, -46, -20, 7, 33, 60):
        z0 = 80 + 100 * np.sqrt(1 - (x / 94) ** 2) - 4
        long = rng.uniform(48, 72)
        horn(iron, [at(x / 240, 240 - 0.12 * z0, z0), at(x / 244, 247 - 0.10 * z0, z0 - 0.5 * long), at(x / 240, 232 - 0.08 * z0, z0 - long)], 10.5, 7, 6)
    for x in (-76, -52, -27, -2, 24, 50, 76):
        horn(iron, [at(x / 244, 246, -6), at(x / 248, 252, 22), at(x / 244, 240, rng.uniform(36, 56))], 10, 7, 5)
    # CLAWS grip it from the ground to above its throat.
    for a in (-1.92, -1.25, -0.66, 0.64, 1.28, 1.95, 2.75, -2.75):
        a += rng.normal(0, 0.04)
        horn(iron, [at(a, 292, -20), at(a, 278, 45), at(a, 256, 140), at(a, 213, 250), at(a, 186, 340), at(a, 184, 410), at(a, 128, 468)], 20, 8, 14)
        if abs(a) < 2.1:
            stone(iron, oblong(-34, 34, -27, 27), 15, -8, at(a, 292, 0), (0, 0, a + np.pi), 2.5, 0.36)
            rivets(iron, [at(a, 292 + p, 15) + turned([(0, q, 0)], (0, 0, a + np.pi))[0] for p in (-24, 24) for q in (-18, 18)], 4.5, 2.6)
    for z in (204, 316):
        r = float(girth(z)) + 23
        lathe(iron, (0, 0, 0), [(r - 7, z - 10), (r + 1, z - 9), (r + 1, z + 9), (r - 9, z + 10)], 26, 0.40, 1.0, (np.pi - 2.2, np.pi + 2.2))
    # SLAG raked out on one side, forged plates in a stack and shackle chain on the other.
    n = 85
    far = np.abs(rng.normal(0, 66, n))
    a = rng.uniform(0, 6.28, n)
    size = np.clip(8 * (rng.random(n) + 0.02) ** -0.5, 8, 38)
    where = np.c_[np.clip(-70 + 1.3 * far * np.cos(a), -330, 300), np.clip(405 + far * np.sin(a), 300, 545), 46 * np.exp(-((far / 70) ** 2)) * rng.random(n) + size * 0.2]
    rocks(thing["rock"], where, size, 0.8, 0.30, 0.25)
    for k in range(7):
        x, y = -60 + rng.normal(0, 8), -430 + rng.normal(0, 7)
        stone(iron, oblong(-rng.uniform(100, 135), rng.uniform(100, 135), -62, 62), 6 + 7.2 * k, 7.2 * k - 1, (x, y, 0), (rng.normal(0, 0.006), rng.normal(0, 0.006), rng.normal(0, 0.05)), 0.9, rng.uniform(0.36, 0.55))
    t = np.linspace(0, 1, 40)
    chain(iron, np.c_[-60 + 150 * np.cos(5.2 * t + 1.2), -430 + 96 * np.sin(5.2 * t + 1.2), 60 - 57 * np.clip(3 * t - 0.4, 0, 1)], 30, 3.4, 5, 8)
    return thing


def cage(seed, opened=0.0, lean=(0.0, 0.0), broken=False):
    """An iron cage for people, empty. `opened`: how far its door stands open; `broken`: it has been torn down to its foot, no higher than `LOW`."""
    thing = Thing(seed)
    rng, iron = thing.rng, thing["iron"]
    w, h = 80.0, 212.0
    top = 60.0 if broken else h

    def at(x, y, z):
        p = np.stack(np.broadcast_arrays(np.asarray(x, float), np.asarray(y, float), np.asarray(z, float)), -1)
        return turned(p.reshape(-1, 3), (*lean, 0)).reshape(p.shape)

    def bars(a, b, r=2.1):
        for p, q in zip(a, b, strict=True):
            if broken:
                q = p + (*rng.normal(0, 9, 2), rng.uniform(22, 66))
            rod(iron, [p, (p + q) / 2 + rng.normal(0, 1.4 + 5 * broken, 3) * (1, 1, 0), q], r, 5, rng.uniform(0.34, 0.5), end=broken)

    def band(a, b, wide, thick):
        beam(iron, a, b, wide, thick, rng.uniform(0.34, 0.46), soft=0.8)

    stone(iron, oblong(-w, w, -w, w), 14, 9, (0, 0, 0), (*lean, 0), 0.8, 0.34, 0.5)
    for s in (-1, 1):
        band(at(-w - 14, s * 0.72 * w, 4), at(w + 14, s * 0.72 * w, 4), 13, 11)
        for t in (-1, 1):
            high = rng.uniform(40, 78) if broken else h
            band(at(s * w, t * w, 4), at(s * w, t * w, high), 11, 11)
            if not broken:
                horn(iron, [at(s * w, t * w, h), at(s * (w + 3), t * (w + 3), h + 15), at(s * (w + 13), t * (w + 13), h + 32)], 6.5, 6, 5)
    x = np.linspace(-1, 1, 10)[1:-1] * w
    e = np.ones(8)
    sides = ([(x, w * e)] if opened else [(x, w * e), (-w * e, x)]) + [(x, -w * e), (w * e, x)]
    for a, b in sides:
        bars(at(a, b, 12.0), at(a, b, top))
    if broken:
        # ITS ROOF lies bent on its foot.
        grid = (rng.normal(0, 0.10), rng.normal(0, 0.16), rng.uniform(0.3, 1.0))
        for u in np.linspace(-1, 1, 8) * w:
            for p, q in (((u, -w, 0), (u, w, 0)),):
                rod(iron, turned([p, (np.add(p, q) / 2 + (0, 0, 7)), q], grid) + (rng.normal(12, 1), 0, 36), 2.1, 5, 0.4)
        for s in (-1, 1):
            p, q = turned([(-w, s * w, 0), (w, s * w, 0)], grid) + (12, 0, 36)
            band(p, q, 8, 7)
        return thing
    bars(at(x, -w * e, h), at(x, w * e, h))
    for z in (0.40 * h, 0.74 * h, h):
        for s in (-1, 1):
            band(at(-w, s * w, z), at(w, s * w, z), 4 if z < h else 9, 8)
            if s > 0 or z == h or not opened:
                band(at(s * w, -w, z), at(s * w, w, z), 4 if z < h else 9, 8)
    for s in (-0.42, 0.42):
        band(at(-w, s * w, h + 2.5), at(w, s * w, h + 2.5), 9, 3)
    if opened:
        # ITS DOOR hangs on the left front post.
        c, s = np.sin(opened), np.cos(opened)

        def door(u, z):
            u = np.asarray(u, float)
            return at(-w - 5 - u * c, -w + 5 + u * s, z)

        wide = 2 * w - 12
        for z in (22, 0.40 * h, 0.74 * h, h - 10):
            band(door(0, z), door(wide, z), 4, 8)
        for u in (2, wide - 2):
            band(door(u, 18), door(u, h - 7), 7, 6)
        u = np.linspace(0, wide, 9)[1:-1]
        bars(door(u, np.full(7, 22.0)), door(u, np.full(7, h - 10)))
        band(door(wide - 9, 0.45 * h), door(wide - 9, 0.54 * h), 15, 9)
    else:
        band(at(-w - 5, 12, 0.45 * h), at(-w - 5, 12, 0.54 * h), 20, 10)
        band(at(-w - 1, 0, 12), at(-w - 1, 0, h), 8, 6)
    # A SHACKLE hangs from its roof.
    p = at(rng.uniform(-0.3, 0.3) * w, rng.uniform(-0.3, 0.3) * w, h - 4)
    chain(iron, np.linspace(p, p - (5, 3, rng.uniform(70, 110)), 5), 17, 2.0, 4, 8)
    return thing


def anvil(seed):
    """Where the shackles are made: a block of iron on a stone, tongs across it, and a heap of new chain."""
    thing = Thing(seed)
    rng, iron = thing.rng, thing["iron"]
    rocks(thing["rock"], [(0, 0, 2)], [66], 0.42, 0.34, 0.5)
    stone(iron, oblong(-24, 24, -34, 34), 40, 10, soft=3, tone=0.36, foot=1.15)
    stone(iron, oblong(-17, 17, -22, 22), 54, 38, soft=2, tone=0.34)
    stone(iron, oblong(-23, 23, -56, 50), 76, 53, soft=3.2, tone=0.46)
    horn(iron, [(0, 48, 65), (0, 72, 66), (0, 104, 72)], 12, 9, 7)
    beam(iron, (-46, -20, 79.5), (34, -34, 78), 5, 4, 0.5)
    beam(iron, (-46, -32, 79.5), (34, -20, 80), 5, 4, 0.5)
    t = np.linspace(0, 11.5, 90)
    r = 58 - 3.6 * t
    chain(iron, np.c_[-78 + r * np.cos(t), -98 + 0.85 * r * np.sin(t), 4 + 1.5 * t + 3 * np.sin(7 * t)], 27, 3.3, 5, 8)
    for _ in range(4):
        # SHACKLES, open, thrown down.
        x, y, a = rng.uniform(-120, -40), rng.uniform(40, 120), rng.uniform(0, 6.28)
        k = np.linspace(a, a + 5.0, 9)
        rod(iron, np.c_[x + 13 * np.cos(k), y + 13 * np.sin(k), np.full(9, 4.0) + rng.uniform(0, 3)], 3.4, 5, 0.5)
    return thing


def spikes(seed):
    """A hedge of iron spikes, seven metres and a half along Y, that leans toward the land the player comes from."""
    thing = Thing(seed)
    rng, iron = thing.rng, thing["iron"]
    for row, x0, many in ((0, 62, 11), (1, -40, 9)):
        for y in np.linspace(-350, 350, many) + rng.normal(0, 11, many):
            if rng.random() < 0.10:
                continue
            h, x = rng.uniform(60, 82) - 14 * row, x0 + rng.normal(0, 13)
            d = np.array((-rng.uniform(0.7, 1.25) * h, rng.normal(0, 11)))
            horn(iron, [(x, y, -22), (x + 0.16 * d[0], y + 0.16 * d[1], 0.38 * h), (x + 0.55 * d[0], y + 0.55 * d[1], 0.78 * h), (x + d[0], y + d[1], h)], rng.uniform(8.5, 12), 7, 8)
            rocks(thing["rock"], np.c_[x + rng.normal(0, 13, 3), y + rng.normal(0, 15, 3), np.full(3, 1.0)][:2], rng.uniform(7, 15, 2), 0.7, 0.44, 0.5)
    # ONE BEAM ties them at their feet.
    for y0, y1 in ((-368, -8), (4, 366)):
        beam(iron, (68 + rng.normal(0, 4), y0, 5), (64 + rng.normal(0, 4), y1, 7), 15, 13, 0.38)
    return thing


def road_horn(seed, side=1.0):
    """A horn at a road's corner, 2.9 m high, bent over the road, and the great chain that hangs from its foot to the lava. The road lies at -Y."""
    thing = Thing(seed)
    rng, iron = thing.rng, thing["iron"]
    stone(iron, oblong(-36, 36, -30, 30), 17, -60, (0, 6, 0), (0, 0, rng.normal(0, 0.05)), 3, 0.36)
    rivets(iron, [(x, y, 17) for x in (-27, 27) for y in (-15, 27)], 5, 3)
    horn(iron, [(0, 4, 8), (3 * side, 10, 70), (0, 5, 140), (-8 * side, -26, 215), (-20 * side, -78, 288)], 25, 12, 18)
    for z in (30, 44):
        t = np.linspace(0, 2 * np.pi, 13)
        rod(iron, np.c_[29 * np.cos(t), 6 + 29 * np.sin(t), z + 1.5 * np.sin(2 * t)], 6, 6, 0.4)
    t = np.linspace(0, 2 * np.pi, 13)
    rod(iron, np.c_[4 + 0 * t, 50 + 22 * np.cos(t), 34 + 22 * np.sin(t)], 6.5, 7, 0.42)
    t = np.linspace(0, 1, 30)
    chain(iron, np.c_[4 + 60 * side * t, 62 + 200 * t, 24 - 190 * t**1.35], 58, 7.4, 7, 12)
    return thing


# what the fire has left ----------------------------------------------------------------------------------------------------------


def wall(thing, a, b, height, thick=44.0, door=None):
    """Field stone from one corner to the next, its top as `height` says, every stone as deep as the wall. `door`: from and to."""
    rng, own = thing.rng, thing["wall"]
    a, b = np.asarray(a, float), np.asarray(b, float)
    long = np.linalg.norm(b - a)
    way, turn = (b - a) / long, np.arctan2(*(b - a)[::-1])
    z = -8.0
    row = 0
    while z < 330:
        high = rng.uniform(17, 38)
        u = -rng.uniform(0, 40)
        while u < long:
            wide = rng.uniform(1.4, 3.2) * high + 14
            u0, u1 = max(u, 0), min(u + wide, long)
            u += wide
            middle = (u0 + u1) / 2
            if u1 - u0 < 13 or z + 0.45 * high > height(middle) or (door and u1 > door[0] + 6 and u0 < door[1] - 6):
                continue
            free = z + 1.5 * high > height(middle)
            half = (u1 - u0) / 2 - 0.6
            cut = np.minimum(rng.uniform(2, 13, 4), 0.42 * half)
            t = thick / 2 + rng.normal(0, 2.6)
            edge = np.array(((-half + cut[0], -t), (half - cut[1], -t), (half, -t + cut[1]), (half, t - cut[2]), (half - cut[2], t), (-half + cut[3], t), (-half, t - cut[3]), (-half, -t + cut[0]))) if free else oblong(-half, half, -t, t)
            soot = 0.52 * (1 - 0.45 * np.clip(rng.normal(0.5, 0.35), 0, 1))
            stone(own, edge, high / 2 - 0.7, -high / 2, (*(a + way * middle), z + high / 2), (rng.normal(0, 0.012), rng.normal(0, 0.02 + 0.045 * free), turn + rng.normal(0, 0.03 + 0.07 * free)), 5.0 if free else 3.4, soot, 0.8 if free else 0.1, 2.5 if free else 0, 1.0, 3.0 if free else 0)
        z += high
        row += 1
    # MORTAR behind the joints.
    for u in np.arange(0, long, 60.0):
        u1 = min(u + 60, long)
        top = min(height(u + 5), height((u + u1) / 2), height(u1 - 5)) - 26
        if top > 5 and not (door and u1 > door[0] - 5 and u < door[1] + 5):
            stone(own, oblong(-(u1 - u) / 2, (u1 - u) / 2, -thick / 2 + 4, thick / 2 - 4), top, -8, (*(a + way * (u + u1) / 2), 0), (0, 0, turn), 0.5, 0.26)


def house(seed, deep=700.0, wide=700.0, most=285.0, low=False):
    """Four walls of field stone that the fire has eaten down, highest at the back; the roof's burnt timbers lie inside. `low`: no higher than `LOW`."""
    thing = Thing(seed)
    rng = thing.rng
    x, y = deep / 2 - 24, wide / 2 - 24
    corner = [(-x, y), (-x, -y), (x, -y), (x, y)]
    heights = ((95, 95), (95, 0.9 * most), (0.9 * most, most), (most, 95))
    for k in range(4):
        a, b = corner[k], corner[(k + 1) % 4]
        long = float(np.hypot(b[0] - a[0], b[1] - a[1]))
        rough = wavy(rng, long, (420, 0.18), (130, 0.13), (50, 0.06))

        def height(u, ends=heights[k], rough=rough, long=long):
            u = np.asarray(u, float)
            h = (ends[0] + (ends[1] - ends[0]) * u / long) * (0.86 + rough(u))
            return np.clip(h, 16, LOW - 14 if low else most)

        wall(thing, a, b, height, door=(0.40 * long, 0.40 * long + 125) if k == 0 else None)
    rafters = 9
    for _ in range(rafters):
        # THE ROOF HAS COME DOWN: timbers from a wall into the middle, charred through where they lie.
        side = rng.choice((-1, 1))
        u = rng.uniform(-0.8, 0.8) * x
        up = rng.uniform(30, 60) if low else np.interp(u, (-x, x), (50, 0.55 * most)) * rng.uniform(0.6, 1.0)
        a = (u, side * (y - 30), up)
        b = (u + rng.normal(0, 90), -side * rng.uniform(-0.1, 0.55) * y, rng.uniform(8, 22))
        beam(thing["wood"], a, np.clip(b, (-x + 40, -y, 0), (x - 40, y, 99)), rng.uniform(15, 22), rng.uniform(13, 18), rng.uniform(0.4, 0.62), rng.normal(0, 0.2), 0.45)
    n = 36
    size = np.clip(10 * (rng.random(n) + 0.02) ** -0.45, 9, 34)
    rocks(thing["wall"], np.c_[rng.uniform(-0.96, 0.96, n) * (x - 30), rng.uniform(-0.94, 0.94, n) * (y - 30), size * 0.25], size, 0.75, 0.42, 0.7, (27.0, 99.0))
    # ASH AND SOOT fill the floor, heaped against the walls.
    own = thing["rock"]
    k = np.linspace(-1, 1, 9)
    gx, gy = np.meshgrid(k * (x - 18), k * (y - 18), indexing="ij")
    lift = 5 + 14 * np.maximum(np.abs(gx) / x, np.abs(gy) / y) ** 3 + rng.normal(0, 3.5, gx.shape)
    lift[0] = 1.0
    first = own.ring(np.stack((gx, gy, lift), -1).reshape(-1, 3), (0, 0, 1), np.stack((gx, gy), -1).reshape(-1, 2), np.c_[rng.uniform(0.25, 0.7, 81), np.full(81, 0.85), rng.uniform(0.2, 0.9, 81)])
    own.faces += [(first + i * 9 + j, first + (i + 1) * 9 + j, first + (i + 1) * 9 + j + 1, first + i * 9 + j + 1) for i in range(8) for j in range(8)]
    return thing


def well(seed):
    """A farm's well: its ring broken on one side, its frame burnt off, the bucket beside it."""
    thing = Thing(seed)
    rng, own, wood = thing.rng, thing["wall"], thing["wood"]
    for row in range(4):
        n = 17
        b = (np.arange(n) + 0.5 * (row % 2) + rng.normal(0, 0.05, n)) * 2 * np.pi / n
        lost = np.clip(1.15 - np.abs((b - 4.4 + np.pi) % (2 * np.pi) - np.pi), 0, 1) * row * 0.6
        for a in b[rng.random(n) > lost]:
            half = np.pi * 88 / n - 0.8
            stone(own, np.array(((-17, -half * 0.8), (17, -half * 1.12), (17, half * 1.12), (-17, half * 0.8))), 8.4, -9, (88 * np.cos(a), 88 * np.sin(a), 6 + 18.4 * row), (rng.normal(0, 0.03), rng.normal(0, 0.03), a), 2.8, rng.uniform(0.40, 0.60), 0.6 if row == 3 else 0.2)
    lathe(own, (0, 0, 0), [(72, -130), (72, 52)][::-1], 18, 0.34, (0.6, 0.0))
    lathe(own, (0, 0, 0), [(74, -128), (2, -128)], 12, 0.05, 0.02)
    lathe(own, (0, 0, 0), [(100, -5), (100, 34)], 18, 0.26, 0.5)
    beam(wood, (12, -118, -10), (6, -122, 78), 17, 16, 0.5)
    beam(wood, (-4, 120, -10), (-10, 126, 46), 17, 16, 0.5)
    beam(wood, (40, -80, 77), (-130, 96, 12), 14, 13, 0.55, 0.3, 0.4)
    n = 24
    b, far = 4.4 + rng.normal(0, 0.5, n), 112 + np.abs(rng.normal(0, 34, n))
    size = rng.uniform(8, 21, n)
    rocks(own, np.c_[np.clip(far * np.cos(b), -165, 165), np.clip(far * np.sin(b), -168, 165), size * 0.3], size, 0.8, 0.5, 0.6)
    # THE BUCKET lies on its side.
    t = 2 * np.pi * np.arange(10) / 10
    for r0, r1, way in ((15, 18, 1), (13.5, 16.5, -1)):
        p = [np.c_[np.full(10, -124.0 + s * 34), 40 + r * np.cos(t), 17 + r * np.sin(t)] for s, r in ((0, r0), (1, r1))]
        q = [wood.ring(k, np.c_[0 * t, np.cos(t), np.sin(t)] * way, np.c_[t * 16, np.full(10, s * 34.0)], (0.5, 1.0 if way > 0 else 0.4, 0)) for s, k in enumerate(p)]
        wood.faces += [((q[0] + j, q[0] + (j + 1) % 10, q[1] + (j + 1) % 10, q[1] + j)[::way]) for j in range(10)]
    return thing


def wheel(thing, middle, lean, r=62.0, lost=()):
    """A cart's wheel lying in its own plane before `lean` turns it: rim, twelve spokes and a hub."""
    wood, iron = thing["wood"], thing["iron"]
    middle = np.asarray(middle, float)
    n = 20
    for piece, outer, inner, half in ((wood, r - 2, r - 11, 4.5), (iron, r, r - 2.4, 5.2)):
        t = 2 * np.pi * np.arange(n) / n
        c = np.stack((np.cos(t), np.sin(t)), 1)
        for (r0, z0), (r1, z1), way in (((outer, -half), (outer, half), (1, 0)), ((outer, half), (inner, half), (0, 1)), ((inner, half), (inner, -half), (-1, 0)), ((inner, -half), (outer, -half), (0, -1))):
            q = [piece.ring(turned(np.c_[c * a, np.full(n, z)], lean) + middle, turned(np.c_[c * way[0], np.full(n, way[1])], lean), np.c_[t * r, np.full(n, k * 9.0)], (0.5, 1, 0.3 * max(way[1], 0))) for k, (a, z) in enumerate(((r0, z0), (r1, z1)))]
            piece.faces += [(q[0] + j, q[0] + (j + 1) % n, q[1] + (j + 1) % n, q[1] + j) for j in range(n)]
    for k in range(12):
        if k in lost:
            continue
        a = 2 * np.pi * k / 12
        p, q = turned([(9 * np.cos(a), 9 * np.sin(a), 0), ((r - 9) * np.cos(a), (r - 9) * np.sin(a), 0)], lean) + middle
        rod(wood, [p, (p + q) / 2, q], (3.4, 2.6, 3.0), 5, 0.52)
    rod(wood, turned([(0, 0, -12), (0, 0, 0), (0, 0, 13)], lean) + middle, (8, 11, 8), 9, 0.46, end=True)


def cart(seed):
    """A farmer's cart on broken wheels, seven metres along Y with its shafts, nowhere higher than `LOW`; a barrel and sacks of ash beside it."""
    thing = Thing(seed)
    rng, wood, iron = thing.rng, thing["wood"], thing["iron"]
    lean = (0.10, 0.13, 0.05)

    def at(x, y, z):
        return turned([(x, y, z)], lean)[0] + (10, 20, 34)

    for x in np.linspace(-68, 68, 8):
        if rng.random() < 0.88:
            beam(wood, at(x + rng.normal(0, 1), -150 + rng.uniform(-6, 9), 0), at(x, 150 - (rng.uniform(0, 90) if rng.random() < 0.3 else rng.uniform(-6, 9)), 0), 17, 4.5, rng.uniform(0.40, 0.66), ash=0.5)
    for y in (-120, 0, 118):
        beam(wood, at(-78, y, -9), at(78, y, -9), 12, 12, 0.45)
    for s in (-1, 1):
        beam(wood, at(s * 74, -156, 4), at(s * 74, 156, 4), 9, 14, 0.5)
        for y in np.linspace(-140, 140, 6):
            if rng.random() < 0.8:
                beam(wood, at(s * 76, y, 4), at(s * (80 + rng.normal(0, 3)), y + rng.normal(0, 3), rng.uniform(20, 28)), 6, 6, 0.5)
        beam(wood, at(s * 80, -150 + 60 * (s > 0), 26), at(s * 80, rng.uniform(60, 150), 27), 6, 7, 0.55)
        # THE SHAFTS lie on the ground.
        beam(wood, (s * 46, -128, 26), (s * 40 + rng.normal(0, 7), -335 + 70 * (s > 0), 6), 9, 9, 0.52)
    beam(wood, at(-104, 62, -16), at(104, 62, -16), 11, 11, 0.42)
    wheel(thing, (122, 66, 34), (0.10, np.pi / 2 - 1.0, 0.1), 56, (3,))
    wheel(thing, (-112, 178, 9), (0.08, -0.05, 0.4), 58, (1, 7, 8))
    # THE BARREL lies burst.
    s = np.linspace(0, 1, 6)
    t = 2 * np.pi * np.arange(12) / 12
    turn = np.array(((0.92, -0.39), (0.39, 0.92)))
    rows = []
    for k, r in zip(s, 24 + 7 * np.sin(np.pi * s), strict=True):
        p = np.c_[np.full(12, -44 + 88 * k), r * np.cos(t), 28 + r * np.sin(t)]
        p[:, :2] = p[:, :2] @ turn.T + (-60, -262)
        rows.append(wood.ring(p, np.c_[-0.39 * np.cos(t), 0.92 * np.cos(t), np.sin(t)], np.c_[t * 28, np.full(12, k * 88)], (0.5, 1, 0.2)))
    wood.faces += [(p + j, p + (j + 1) % 12, q + (j + 1) % 12, q + j) for p, q in zip(rows, rows[1:], strict=False) for j in range(12) if j not in (2, 3)]
    for k in (0.12, 0.42, 0.62, 0.9):
        r = 25.2 + 7 * np.sin(np.pi * k)
        t2 = np.linspace(0, 2 * np.pi, 13)
        p = np.c_[np.full(13, -44 + 88 * k), r * np.cos(t2), 28 + r * np.sin(t2)]
        p[:, :2] = p[:, :2] @ turn.T + (-60, -262)
        rod(iron, p, 1.8, 4, 0.45)
    n = 14
    size = rng.uniform(6, 15, n)
    rocks(wood, np.c_[rng.uniform(-120, 100, n), rng.uniform(-230, 260, n), size * 0.3], size, 0.6, 0.35, 0.5)
    return thing


def tree(seed, high=430.0, r=21.0):
    """A trunk burnt to coal, with the stumps of its boughs and a few that are left."""
    thing = Thing(seed)
    rng, wood = thing.rng, thing["wood"]
    n = 13
    t = np.linspace(0, 1, n)
    sway = [wavy(rng, 1, (1.1, 26), (0.45, 9)) for _ in range(2)]
    line = np.c_[sway[0](t) * t**0.6, sway[1](t) * t**0.6, t * high - 18]
    rod(wood, line, r * (1 - 0.68 * t) * (1 + 0.75 * np.exp(-t * 13)), 10, 0.5, 0.2, 0.09, end=True)
    for k in range(5):
        a = 2 * np.pi * (k + rng.uniform(-0.3, 0.3)) / 5
        d = np.array((np.cos(a), np.sin(a)))
        rod(wood, [(*(d * 14), 26), (*(d * 34), 7), (*(d * rng.uniform(58, 92)), -8)], (r * 0.5, r * 0.36, 2.5), 6, 0.48, 0.3, 0.06)
    for _ in range(8):
        j = int(rng.integers(5, n - 1))
        a, long = rng.uniform(0, 6.28), rng.uniform(50, 190) * (1.25 - t[j])
        d = np.array((np.cos(a), np.sin(a), rng.uniform(0.35, 1.0)))
        k = np.linspace(0, 1, 6)[:, None]
        q = line[j] + k * d * long + np.cumsum(rng.normal(0, 0.05 * long, (6, 3)), 0) * k
        rod(wood, q, r * 0.44 * (1 - 0.5 * t[j]) * (1 - 0.82 * k[:, 0]), 6, 0.5, 0.2, 0.07, end=True)
        for m in (2, 3, 4):
            if long > 80 and rng.random() < 0.65:
                e = d * 0.5 + rng.normal(0, 0.6, 3)
                rod(wood, [q[m], q[m] + e * long * 0.16 + (0, 0, 5), q[m] + e * long * 0.34], (3.4, 2.2, 0.6), 4, 0.5)
    return thing


def crag(seed, deep=330.0, wide=330.0, most=400.0):
    """Basalt that has cooled in columns, split and leaning, low before and high behind, with what has fallen off at its foot."""
    thing = Thing(seed)
    rng, own = thing.rng, thing["rock"]
    pitch = 68.0
    top = wavy(rng, 1, (260, 0.20), (120, 0.12))
    lean = rng.normal(0, 0.07, 2) + (0.0, -0.10)
    for i, x in enumerate(np.arange(-deep / 2 + 38, deep / 2 - 20, pitch * 0.86)):
        for y in np.arange(-wide / 2 + 36 + (i % 2) * pitch / 2, wide / 2 - 20, pitch):
            px, py = x + rng.normal(0, 4), y + rng.normal(0, 4)
            back, out = (px / deep + 0.5), max(abs(px / deep), abs(py / wide)) * 2
            high = most * np.clip(0.12 + 0.86 * back**0.8 + top(py + 0.6 * px) - 0.30 * max(0, abs(py / wide) * 2 - 0.55), 0.06, 1.0) * rng.uniform(0.86, 1.06)
            if high < 26 or (out > 0.86 and rng.random() < 0.35):
                continue
            n = int(rng.integers(5, 8))
            t = 2 * np.pi * (np.arange(n) + rng.uniform(-0.18, 0.18, n)) / n + rng.uniform(0, 1)
            edge = np.stack((np.cos(t), np.sin(t)), 1) * pitch * rng.uniform(0.50, 0.60, (n, 1))
            # A COLUMN BREAKS ACROSS: one or two joints, each part turned and shifted a little.
            cuts = [-25.0, *np.sort(rng.uniform(0.2, 0.9, 1 + (high > 180)) * high), high]
            shift = np.zeros(2)
            for z0, z1 in zip(cuts, cuts[1:], strict=False):
                shift = shift + rng.normal(0, 2.2, 2)
                m = (z0 + z1) / 2
                stone(own, edge * rng.uniform(0.95, 1.03), (z1 - z0) / 2, -(z1 - z0) / 2 - 3, (px + shift[0] + m * lean[1], py + shift[1] + m * lean[0], m), (-lean[0] + rng.normal(0, 0.02), lean[1] + rng.normal(0, 0.02), rng.normal(0, 0.05)), rng.uniform(3, 7), 0.46, 0.75 if z1 == high else 0.4, rng.uniform(-3, 5), 1.0, 5.0)
    n = 30
    size = np.clip(11 * (rng.random(n) + 0.02) ** -0.5, 11, 46)
    x = np.where(rng.random(n) < 0.6, -deep / 2 + np.abs(rng.normal(0, 45, n)), rng.uniform(-0.45, 0.45, n) * deep)
    y = rng.uniform(-0.48, 0.48, n) * wide
    rocks(own, np.c_[x, y, size * 0.25], size, 0.8, 0.46, 0.7, (26.0, 99.0))
    return thing


def struck(ways, deep):
    """What planes leave of space: its corners and, for each plane, its corners in order. `ways` point outward, `deep` is how far each plane lies from the middle."""
    many = len(ways)
    i, j, k = (np.array(each) for each in zip(*itertools.combinations(range(many), 3), strict=True))
    three = np.stack((ways[i], ways[j], ways[k]), 1)
    good = np.abs(np.linalg.det(three)) > 1e-3
    at = np.linalg.solve(three[good], np.stack((deep[i], deep[j], deep[k]), 1)[good][..., None])[..., 0]
    at = at[(at @ ways.T <= deep + 1e-6).all(1)]
    faces = []
    for way, far in zip(ways, deep, strict=True):
        on = np.flatnonzero(np.abs(at @ way - far) < 1e-5)
        if len(on) < 3:
            continue
        side = np.cross(way, (0, 0, 1) if abs(way[2]) < 0.9 else (1, 0, 0))
        q = at[on] - at[on].mean(0)
        faces.append((way, on[np.argsort(np.arctan2(q @ np.cross(way, side), q @ side))]))
    return at, faces


def lump(own, rng, place, planes, broken, under, highest, outside=False):
    """One lump of broken lava at x, y with so large a radius: struck flat on `planes` sides, `broken` of its edges broken. `under` is how high what it lies on is there."""
    px, py, r = place
    ways = rng.normal(0, 1, (240, 3))
    ways /= np.linalg.norm(ways, axis=1, keepdims=True)
    # ITS SIDES FACE ALL WAYS, none like another, so it is a lump and no spike.
    chosen = [int(rng.integers(240))]
    while len(chosen) < planes:
        chosen.append(int(np.argmin((ways @ ways[chosen].T).max(1) + rng.uniform(0, 0.35, 240))))
    ways, far = ways[chosen], rng.uniform(0.66, 0.92, planes)
    at, faces = struck(ways, far)
    # BROKEN EDGES: a narrow face where two sides meet.
    pairs = [(m, n) for m, n in itertools.combinations(range(len(faces)), 2) if len(set(faces[m][1]) & set(faces[n][1])) == 2]
    for m, n in (pairs[k] for k in rng.permutation(len(pairs))[:broken]):
        edge = list(set(faces[m][1]) & set(faces[n][1]))
        way = faces[m][0] * rng.uniform(0.6, 1.4) + faces[n][0]
        way /= np.linalg.norm(way)
        ways, far = np.vstack((ways, way)), np.append(far, (at[edge] @ way).mean() - rng.uniform(0.04, 0.10))
    at, faces = struck(ways, far)
    shape = turned(at * (1, rng.uniform(0.82, 1.0), rng.uniform(0.72, 0.95)), (0, 0, rng.uniform(0, 6.28))) * r
    middle = np.array((px, py, under(px, py) + 7 * outside + rng.uniform(0.10, 0.42) * r))
    middle[2] = min(middle[2], highest - shape[:, 2].max())
    tone, red, shift = rng.uniform(0.30, 0.62), rng.random() < 0.18, rng.uniform(0, own.picture, 2)
    for _, on in faces:
        q = shape[on] + middle
        out = np.cross(q[1] - q[0], q[2] - q[0])
        if np.linalg.norm(out) < 1e-6:
            continue
        if np.dot(out, q.mean(0) - middle) < 0:
            q, out = q[::-1], -out
        deep_ = q[:, 2] - under(q[:, 0], q[:, 1])
        if deep_.max() < 0.5 or q[:, 2].max() < -1:
            continue
        out = out / np.linalg.norm(out)
        light = np.clip(0.12 + (deep_ + 1) / (0.95 * r), 0.10, 1)
        round_off = (q - middle) / np.linalg.norm(q - middle, axis=1, keepdims=True)
        colour = np.c_[np.full(len(q), 1.0 if red and rng.random() < 0.4 else tone * rng.uniform(0.92, 1.08)), light, np.zeros(len(q))]
        first = own.ring(q, out + 0.22 * round_off, np.delete(q, int(np.argmax(np.abs(out))), 1) + shift, colour)
        own.faces += [(first, first + k, first + k + 1) for k in range(1, len(q) - 1)]


def loose(seed, many=9, wide=230.0, low=11.0, large=29.0, small=9):
    """SINGLE BLOCKS of 20 to 60 cm that lie apart in one loose group, with a few small ones beside them: nothing is under them, so the ground's own rubble is seen between."""
    thing = Thing(seed)
    rng, own, lie = thing.rng, thing["clinker"], []
    for r in (*sorted(rng.uniform(low, large, many), reverse=True), *rng.uniform(5, 9, small)):
        for _ in range(40):
            x, y = rng.normal(0, 0.24, 2) * wide
            if max(abs(x), abs(y)) < wide / 2 and all(np.hypot(x - a, y - b) > 0.8 * (r + c) for a, b, c in lie):
                lie.append((x, y, r))
                lump(own, rng, (x, y, r), int(rng.integers(7, 11)), 6 if r > 14 else 2, lambda x, y: 0 * x, 80)
                break
    return thing


def clinker(seed, deep=430.0, wide=430.0, most=80.0, peak=0.0):
    """BROKEN LAVA, after photographs: lumps of 10 to 60 cm, about as wide as high, each struck flat on six to ten sides, its edges broken, close together, small ones between
    the large. It runs out in single lumps. `peak` raises its middle by so much. WHAT IS SEEN BETWEEN THE LUMPS is the ground's own picture of small rubble: the colour's third
    part says where. Its first is the lump's own tone, 1 is a face with a red-brown tint.
    """
    thing = Thing(seed)
    rng, own = thing.rng, thing["clinker"]
    a, b = rng.uniform(0, 6.28, 2)

    def share(x, y):
        """0 in the middle, 1 at the pile's uneven edge."""
        turn = np.arctan2(y / wide, x / deep)
        return np.hypot(x / deep, y / wide) * 2 / (0.84 + 0.13 * np.sin(2 * turn + b) + 0.11 * np.sin(3 * turn + a) + 0.07 * np.sin(5 * turn + b))

    def under(x, y):
        """How high the pile is there, lumps aside."""
        far = share(x, y)
        return np.clip(1.15 * (0.87 - far), 0, 1) ** 0.75 * peak * (1 + 0.16 * np.sin(x / 55 + a) * np.sin(y / 47 + b)) + 16 * np.clip(1.8 * (0.9 - far), 0, 1) ** 0.7 - 7

    rings, round_, foot = 6 if peak else 4, 14, 0.40
    turn = np.arange(round_) * 2 * np.pi / round_
    x, y = np.zeros(1), np.zeros(1)
    for k in range(1, rings + 1):
        x, y = np.append(x, np.cos(turn + k * 0.2) * deep * foot * k / rings), np.append(y, np.sin(turn + k * 0.2) * wide * foot * k / rings)
    high = under(x, y) + rng.uniform(-3, 3, len(x)) * (3 if peak else 1) * (share(x, y) < 0.8) - 14 * (np.hypot(x / deep, y / wide) > foot * 0.99)
    base = own.ring(np.c_[x, y, high], np.c_[x / deep, y / wide, np.ones(len(x))] * (0.6, 0.6, 1), np.c_[x, y], (0.5, 1.0, 1.0))
    for k in range(round_):
        own.faces.append((base, base + 1 + k, base + 1 + (k + 1) % round_))
        for r in range(rings - 1):
            i, j = base + 1 + r * round_, base + 1 + (r + 1) * round_
            own.faces += [(i + k, j + k, j + (k + 1) % round_), (i + k, j + (k + 1) % round_, i + (k + 1) % round_)]
    lie, limit = np.zeros((0, 3)), 2960
    # THE LARGE ONES FIRST, each at the free place nearest to the others.
    for low, large, many, planes, broken in ((22, 30, 12, 9, 6), (15, 22, 70, 8, 0), (9, 13, 400, 6, 0)) if peak else ((22, 30, 9, 10, 8), (13, 21, 34, 9, 4), (7, 12, 400, 7, 0)):
        for _ in range(many):
            r = rng.uniform(low, large)
            tries = np.c_[rng.uniform(-0.5, 0.5, 60) * deep, rng.uniform(-0.5, 0.5, 60) * wide]
            out = share(*tries.T)
            free = np.min(np.hypot(tries[:, None, 0] - lie[None, :, 0], tries[:, None, 1] - lie[None, :, 1]) - lie[None, :, 2], 1, initial=30.0) - r
            fits = np.flatnonzero((free > -0.28 * r) & (out < (0.88 if peak and r > 13 else 0.74 if r > 13 else 0.92 if rng.random() < 0.88 else 1.15)) & (np.abs(tries[:, 0]) < deep / 2 - r) & (np.abs(tries[:, 1]) < wide / 2 - r))
            if not len(fits) or thing.triangles() > limit - 34:
                continue
            px, py = tries[fits[np.argmin(np.abs(free[fits]) + 14 * out[fits])]]
            lie = np.vstack((lie, (px, py, r)))
            lump(own, rng, (px, py, r), planes, broken, under, most + peak, share(px, py) > 0.8)
    return thing


THINGS = {
    "furnace": (furnace, 3001), "cage_1": (lambda s: cage(s, 1.25), 3011), "cage_2": (cage, 3012), "cage_3": (lambda s: cage(s, 0.55, (0.035, -0.05)), 3013),
    "cage_low": (lambda s: cage(s, broken=True), 3014), "anvil": (anvil, 3021), "spikes_1": (spikes, 3031), "spikes_2": (spikes, 3032),
    "horn_1": (road_horn, 3041), "horn_2": (lambda s: road_horn(s, -1.0), 3042), "house_1": (house, 3051), "house_2": (lambda s: house(s, 700, 1100, 235), 3052),
    "house_low": (lambda s: house(s, low=True), 3053), "well": (well, 3061), "cart": (cart, 3071), "tree_1": (tree, 3081), "tree_2": (lambda s: tree(s, 330, 17), 3082),
    "crag_1": (crag, 3091), "crag_2": (lambda s: crag(s, 330, 330, 300), 3092), "crag_3": (lambda s: crag(s, 330, 700, 400), 3093), "heap_1": (lambda s: clinker(s, 340, 340, 64), 3101), "heap_2": (lambda s: clinker(s, 340, 710, 64), 3102),
    "heap_3": (clinker, 3103), "heap_4": (clinker, 3104), "heap_5": (lambda s: clinker(s, 440, 440, 70, 170), 3105),
    "heap_6": (loose, 3106), "heap_7": (lambda s: loose(s, 7), 3107),
    "heap_8": (lambda s: loose(s, 1, 90, 19, 21, 2), 3108), "heap_9": (lambda s: loose(s, 1, 90, 19, 21, 3), 3109),
}
#: At most so many triangles: what stands more often than four times, up to four times, and the furnace.
MOST = {"furnace": 15000, "house_1": 8000, "house_2": 8000, "house_low": 8000, "well": 8000, "cart": 8000, "crag_3": 8000}
OFTEN = 3000


def mesh_of(name, thing):
    """One Blender mesh with a material for each look, named after it."""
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
        mesh.materials.append(bpy.data.materials.get(f"lava_{which}") or bpy.data.materials.new(f"lava_{which}"))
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
        print("LAVA file", name, "triangles", thing.triangles())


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
        print(f"{name:10} triangles {thing.triangles():6} of {most:6}{'  TOO MANY' if thing.triangles() > most else ''}  wrong {wrong} of {of}  {low.round()} to {high.round()} ", {k: p.triangles() for k, p in thing.items()})


if __name__ == "__main__":
    if "--" in sys.argv:
        folder, *only = sys.argv[sys.argv.index("--") + 1 :]
        export(pathlib.Path(folder), only)
    else:
        numbers()
