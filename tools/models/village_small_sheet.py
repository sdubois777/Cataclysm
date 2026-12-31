"""Death's silent village after its first run in the game: the small sheet. What a tree, the grass, the ice, a lantern, a board and
the road are to look like from the player's camera, each once large and once from the player's distance, before any of it is built.

    python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --python tools/models/village_small_sheet.py -- <folder> [samples=64] [only=tree,grass]
    python tools/models/village_small_sheet.py <folder> <sheet.jpg>

The first draws the pictures in Blender (`<folder>/<scene>_large.png`, `<scene>_game.png`), the second joins them and says how light
the floor is in each. Lengths are centimetres. Y is up the screen and the moon stands where the game's does. THE PLAYER'S DISTANCE is
the game's camera: 8 m away, sixty degrees down, 90 degrees wide on a screen of 2560 x 1080, of which the part round the thing is
drawn, point for point. What is nearer to that camera than 5.9 m is not drawn, as in the game, and its shadow stays.

WHAT THE GAME CAN GET: every form here is a mesh with a count that is printed, and every surface a formula of place, of the
mesh's own unfolding or of a number in its points. The formulas are Blender's and would become pictures that come again, as
`village_bake.py` makes them; the road's ruts and prints are real depth here and would be a strip of mesh or a picture of slopes.
"""

from __future__ import annotations

import math
import pathlib
import sys

import numpy as np

#: Where each scene stands along X, far enough apart that none throws a shadow on the next.
SCENES = {"tree": 0.0, "grass": 4000.0, "road": 8000.0, "lantern": 12000.0, "board": 16000.0}
#: What each picture is called on the sheet.
WORDS = {
    "tree": "a tree: round, bark cracked along the branch, roots into the ground, frost on what looks up",
    "grass": "dry grass on earth (left) and on frost (right): thin bent blades, three sizes, lit from both sides",
    "road": "the road: ruts with a lit and a shaded side, clods and small stones, prints half filled with frost, ice in a rut",
    "lantern": "a lantern of iron and horn, 40 cm: the flame is the brightest point",
    "board": "boards of the fallen house, and shavings: the grain runs along the board and is not stretched",
}
#: Both lights times this: found by drawing, so that lit frost is about 105 of 255 and lit earth about 60.
LIGHT = 0.34
#: Where the moon's light goes (`ACataclysmVillageGround::MoonGoes`, with the game's X up the screen), its strength and colour.
MOON, MOON_STRENGTH, MOON_COLOUR = (0.362, -0.700, -0.616), 2.85 * LIGHT, (0.90, 0.94, 1.0)
#: The sky that lights the shade: greyer and stronger than the first run's, so that the shade is not blue and not black.
SKY, SKY_STRENGTH = (0.38, 0.42, 0.48), 3.7 * LIGHT
#: The part of the game's screen that is drawn, as left, bottom, right, top, and the picture's size in points.
PART, SCREEN = (0.33, 0.22, 0.67, 0.78), (2560, 1080)
LARGE = (870, 605)
NOT_DRAWN_NEARER = 590.0

EARTH, STRAW_DARK, STRAW_PALE = (0.066, 0.058, 0.050), (0.120, 0.102, 0.075), (0.300, 0.265, 0.200)
FROST = (0.40, 0.41, 0.42)


# numbers ---------------------------------------------------------------------------------------------------------------------


def field(rng, shape, size):
    """Smooth chance round nought, about one wide, with forms of `size` points."""
    coarse = rng.normal(0, 1, (int(shape[0] / size) + 3, int(shape[1] / size) + 3))
    ys, xs = np.arange(shape[0]) / size, np.arange(shape[1]) / size
    y0, x0 = ys.astype(int), xs.astype(int)
    fy, fx = (ys - y0)[:, None], (xs - x0)[None, :]
    fy, fx = fy * fy * (3 - 2 * fy), fx * fx * (3 - 2 * fx)
    return (coarse[y0][:, x0] * (1 - fx) + coarse[y0][:, x0 + 1] * fx) * (1 - fy) + (coarse[y0 + 1][:, x0] * (1 - fx) + coarse[y0 + 1][:, x0 + 1] * fx) * fy


def tube(points, radii, around, begun=0.0):
    """A round branch along `points`: corners, four-sided faces, and its unfolding in metres (round it, along it), so that no bark is
    stretched. The ring is carried from point to point without twisting."""
    points, radii = np.asarray(points, float), np.asarray(radii, float)
    way = np.gradient(points, axis=0)
    way /= np.linalg.norm(way, axis=1)[:, None]
    side = np.cross(way[0], (0.0, 0.0, 1.0))
    if np.linalg.norm(side) < 0.2:
        side = np.cross(way[0], (1.0, 0.0, 0.0))
    along = begun + np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(points, axis=0), axis=1))))
    turn = np.linspace(0, 2 * np.pi, around + 1)
    rings, unfolded = [], []
    for k in range(len(points)):
        side = side - way[k] * (side @ way[k])
        side /= np.linalg.norm(side)
        up = np.cross(way[k], side)
        rings.append(points[k] + radii[k] * (np.cos(turn)[:, None] * side + np.sin(turn)[:, None] * up))
        unfolded.append(np.stack((turn * max(radii[k], radii.mean() / 1.5) / 100.0, np.full(around + 1, along[k] / 100.0)), 1))
    a = np.arange(len(points) - 1)[:, None] * (around + 1) + np.arange(around)[None, :]
    return np.concatenate(rings), np.stack((a, a + 1, a + around + 2, a + around + 1), -1).reshape(-1, 4), np.concatenate(unfolded)


class Heap:
    """Many forms that become one mesh."""

    def __init__(self):
        self.corners, self.faces, self.unfolded, self.layers, self.count = [], [], [], {}, 0

    def add(self, corners, faces, unfolded=None, **layers):
        corners = np.asarray(corners, float)
        self.corners.append(corners)
        self.faces.append(np.asarray(faces) + self.count)
        self.unfolded.append(np.zeros((len(corners), 2)) if unfolded is None else unfolded)
        for name, values in layers.items():
            self.layers.setdefault(name, []).append(np.broadcast_to(np.asarray(values, float), (len(corners),)))
        self.count += len(corners)

    def mesh(self, name, material, sharp=0.0, place=(0, 0, 0), colour=()):
        import village_looks as looks

        faces = np.concatenate(self.faces)
        thing = looks.fast_mesh(name, np.concatenate(self.corners), faces, material, sharp, **{k: np.concatenate(v) for k, v in self.layers.items()})
        seen = np.empty(len(thing.data.loops), np.int32)
        thing.data.loops.foreach_get("vertex_index", seen)
        thing.data.uv_layers.new(name="unfolded").data.foreach_set("uv", np.concatenate(self.unfolded)[seen].ravel())
        if colour:
            # FOR THE GAME: red and green of a point's colour are two of its layers.
            both = [np.concatenate(self.layers[k]) if k in self.layers else np.zeros(self.count) for k in (*colour, None, None)[:2]]
            # AT EVERY CORNER OF A FACE, as the village's own pieces carry theirs (`village_export.mesh_of`).
            thing.data.color_attributes.new("Col", "FLOAT_COLOR", "CORNER").data.foreach_set("color", np.stack((both[0], both[1], np.zeros(self.count), np.ones(self.count)), 1)[seen].astype(np.float32).ravel())
        thing.location = place
        print(f"MESH {name}: {len(faces) * (faces.shape[1] - 2):,} triangles")
        return thing


# forms -----------------------------------------------------------------------------------------------------------------------


def tree(rng):
    """A dead grown tree of about 7 m and under 3,000 triangles: the trunk of 12 sides, boughs of 8 (down to 12 cm thick), 6 and 3, and the last twigs as flat strips. No
    two rings break by more than about 20 degrees."""
    bark, twigs = Heap(), Heap()
    sides, rings = (12, 8, 8, 6, 3), (9, 7, 6, 4, 3)

    def grow(at, way, long, r, depth):
        n = rings[min(depth, 4)] if depth < 5 else 3
        points, d = [np.asarray(at, float)], np.asarray(way, float) / np.linalg.norm(way)
        for _ in range(n - 1):
            d = d + rng.normal(0, 0.10 + 0.012 * depth, 3) + (0, 0, 0.05 if 0 < depth < 4 else 0.0)
            d /= np.linalg.norm(d)
            points.append(points[-1] + d * long / (n - 1))
        points = np.array(points)
        t = np.linspace(0, 1, n)
        if depth >= 5:
            wide = np.cross(d, (0, 0, 1.0))
            wide = wide / max(np.linalg.norm(wide), 1e-6) * r * (1 - 0.9 * t)[:, None]
            corners = np.concatenate((points - wide, points + wide))
            a = np.arange(n - 1)
            twigs.add(corners, np.stack((a, a + 1, a + n + 1, a + n), 1), tone=0.5)
            return
        radii = r * (1 - 0.30 * t)
        if not depth:
            radii = radii * (1 + 0.55 * np.exp(-t * 8))
        bark.add(*tube(points, radii, sides[depth], rng.uniform(0, 300)), tone=rng.uniform(0.3, 0.7))
        for k in range(3 if depth == 0 else 2):
            turn = 2 * np.pi * (k + rng.uniform(-0.2, 0.2)) / (3 if depth == 0 else 2) + depth
            out = np.cross(d, (math.cos(turn), math.sin(turn), 0.3))
            out /= np.linalg.norm(out)
            grow(points[-1] - d * radii[-1], d + out * rng.uniform(0.55, 0.9), long * rng.uniform(0.66, 0.8), radii[-1] * 0.72, depth + 1)
        if depth:
            # ONE SHOOT FROM ITS SIDE, thinner.
            where = int(n * rng.uniform(0.4, 0.7))
            out = np.cross(way, rng.normal(0, 1, 3))
            grow(points[where], d + out / np.linalg.norm(out) * 0.9, long * 0.55, radii[where] * 0.5, depth + 2 if depth < 3 else 5)

    grow((0, 0, -12), (0.04, 0.02, 1), 250.0, 27.0, 0)
    # ROOTS THAT RUN INTO THE GROUND: out of the foot, along the ground and under it.
    for k in range(6):
        turn = 2 * np.pi * (k + rng.uniform(-0.25, 0.25)) / 6
        out, reach = np.array((math.cos(turn), math.sin(turn), 0.0)), rng.uniform(75, 135)
        t = np.linspace(0, 1, 5)
        bend = rng.uniform(-0.35, 0.35)
        side = np.array((-out[1], out[0], 0.0))
        points = out * (14 + reach * t)[:, None] + side * (bend * reach * t * t)[:, None] + np.array((0, 0, 1.0)) * (34 * (1 - t) ** 2.2 - 9 * t)[:, None]
        bark.add(*tube(points, 15 * (1 - 0.78 * t), 6, rng.uniform(0, 300)), tone=rng.uniform(0.3, 0.6))
    return bark, twigs


def tufts(rng, places, sizes, white):
    """Tufts of dry grass: 14 to 24 blades each, 0.4 to 1 cm wide, bent over at the tip. `sizes` is each tuft's height in cm, `white` how
    much frost its tips carry."""
    heap = Heap()
    for place, high, frost in zip(places, sizes, white, strict=True):
        blades = int(np.clip(round(14 + (high - 15) / 2), 14, 24))
        for _ in range(blades):
            turn, lean = rng.uniform(0, 2 * np.pi), rng.uniform(0.10, 0.75)
            out = np.array((math.cos(turn), math.sin(turn), 0.0))
            foot = np.asarray(place, float) + out * rng.uniform(0, 0.11 * high) + (0, 0, -0.5)
            long, wide = high * rng.uniform(0.55, 1.0), rng.uniform(0.4, 1.0) / 2
            angles = lean + np.array((0.0, 0.15, 0.5, 1.15)) * rng.uniform(0.7, 1.5)
            steps = np.array((0.42, 0.33, 0.25)) * long
            points = [foot]
            for k in range(3):
                points.append(points[-1] + (out * math.sin(angles[k + 1]) + np.array((0, 0, 1.0)) * math.cos(angles[k + 1])) * steps[k])
            points = np.array(points)
            across = np.array((-out[1], out[0], 0.0)) * (wide * np.array((1.0, 0.85, 0.6, 0.12)))[:, None]
            a = np.arange(3)
            heap.add(np.concatenate((points - across, points + across)), np.stack((a, a + 1, a + 5, a + 4), 1), tone=np.tile((0.0, 0.42, 0.75, 1.0), 2),
                     white=np.tile((0.0, 0.15, 0.6, 1.0), 2) * frost)
    return heap


def tuft_cards(rng, places, sizes, white):
    """The same tufts for the game: five to seven bent cards each, tilted outward by 25 to 60 degrees so that none is seen flat from
    above, at most 28 triangles a tuft. A card carries the picture of five to nine thin blades (`village_small_bake.straw_card`)."""
    heap = Heap()
    for place, high, frost in zip(places, sizes, white, strict=True):
        cards = int(rng.integers(5, 8))
        for card in range(cards):
            turn = 2 * np.pi * (card + rng.uniform(-0.3, 0.3)) / cards
            out, tilt = np.array((math.cos(turn), math.sin(turn), 0.0)), np.radians(rng.uniform(25, 60))
            long, across = high * rng.uniform(0.85, 1.15), np.array((-math.sin(turn), math.cos(turn), 0.0)) * high * rng.uniform(0.22, 0.30)
            over = tilt + np.radians(rng.uniform(10, 25))
            spine = [np.asarray(place, float) + out * 0.04 * high + (0, 0, -0.5)]
            spine.append(spine[0] + (out * math.sin(tilt) + np.array((0, 0, 1.0)) * math.cos(tilt)) * 0.55 * long)
            spine.append(spine[1] + (out * math.sin(over) + np.array((0, 0, 1.0)) * math.cos(over)) * 0.45 * long)
            spine = np.array(spine)
            v = np.array((0.0, 0.55, 1.0))
            heap.add(np.concatenate((spine - across, spine + across)), [(0, 1, 4, 3), (1, 2, 5, 4)], np.concatenate((np.stack((np.zeros(3), v), 1), np.stack((np.ones(3), v), 1))),
                     tone=rng.uniform(0.75, 1.0), white=frost)
    return heap


def scattered(rng, n, low, high, keep=lambda x, y: True):
    out = []
    while len(out) < n:
        x, y = rng.uniform(low[0], high[0]), rng.uniform(low[1], high[1])
        if keep(x, y):
            out.append((x, y, 0.0))
    return np.array(out)


def road(rng):
    """Four metres of road, a point every 1.5 cm: heights, and in every point how much of it is road, how dark and how white."""
    step = 1.5
    xs, ys = np.arange(-210, 210 + step, step), np.arange(-450, 450 + step, step)
    x, y = np.meshgrid(xs, ys)
    shape = x.shape

    def chance(size):
        return field(rng, shape, size / step)

    high = 0.6 * chance(45) + 0.25 * chance(9)
    is_road = np.clip((150 - np.abs(x + 8 * np.sin(y / 170))) / 45, 0, 1)
    wobble = 6 * np.sin(y / 90 + 1) + 3 * np.sin(y / 37)
    clod = np.clip(chance(5) + 0.5 * chance(2.2) - 0.45, 0, None)
    nearest, dark = np.full(shape, 1e9), np.zeros(shape)
    for middle, deep, wide in ((-66, 5.0, 8.5), (64, 5.6, 9.0), (-47, 2.4, 7.0), (84, 2.2, 7.0)):
        d = np.abs(x - middle - wobble * (1.0 if deep > 3 else 0.55))
        bottom = np.clip(1 - (d / wide) ** 3, 0, 1)
        high -= deep * (0.8 + 0.2 * chance(60)) * bottom
        high += 1.7 * np.exp(-(((d - wide - 3.5) / 3.2) ** 2)) * (0.5 + 1.3 * clod)
        nearest, dark = np.minimum(nearest, d), np.maximum(dark, bottom * (0.75 if deep > 3 else 0.4))
    high += is_road * np.exp(-(((nearest - 17) / 13) ** 2)) * 3.4 * clod + is_road * 1.2 * clod
    # PRINTS OF BARE FEET, up the road between the ruts: the heel deepest, five toes. Only every second or third is whole.
    white = np.zeros(shape)
    for k in range(13):
        middle, turn = np.array((-14.0 + 22 * (k % 2) + rng.normal(0, 3), -440.0 + 68 * k + rng.normal(0, 5))), rng.normal(0.0, 0.12) + (0.22 if k % 2 else -0.22)
        u, v = x - middle[0], y - middle[1]
        u, v = u * math.cos(turn) - v * math.sin(turn), u * math.sin(turn) + v * math.cos(turn)
        u = u * (1 if k % 2 else -1)
        ball = np.clip(1 - (u / 5.0) ** 2 - ((v - 6.0) / 7.5) ** 2, 0, 1) ** 0.5
        heel = np.clip(1 - (u / 3.8) ** 2 - ((v + 9.0) / 4.6) ** 2, 0, 1) ** 0.5
        arch = np.clip(1 - ((u - 1.2) / 2.8) ** 2 - ((v + 2.0) / 6.0) ** 2, 0, 1) ** 0.5
        toes = np.zeros(shape)
        for toe, (tu, tv, tr) in enumerate(((-3.6, 15.6, 2.0), (-0.6, 16.6, 1.45), (1.7, 16.0, 1.3), (3.6, 14.8, 1.2), (5.2, 13.2, 1.1))):
            toes = np.maximum(toes, np.clip(1 - ((u - tu) / tr) ** 2 - ((v - tv) / (tr * (1.25 if toe else 1.4))) ** 2, 0, 1) ** 0.5)
        pressed = np.maximum.reduce((2.8 * ball, 3.6 * heel, 1.5 * arch, 2.2 * toes))
        whole = 1.0 if k % 3 == 1 else np.clip(chance(14) * 0.9 + 0.35, 0, 1)
        high -= pressed * whole
        white = np.maximum(white, np.clip(pressed, 0, 1) * whole * np.clip(chance(4) + 0.75, 0, 1))
    return xs, ys, high, is_road, dark, white, wobble[:, 0]


def road_mesh(xs, ys, high, **layers):
    heap = Heap()
    x, y = np.meshgrid(xs, ys)
    n, m = x.shape
    a = (np.arange(n - 1)[:, None] * m + np.arange(m - 1)[None, :]).ravel()
    heap.add(np.stack((x, y, high), -1).reshape(-1, 3), np.stack((a, a + 1, a + m + 1, a + m), 1), **{k: v.ravel() for k, v in layers.items()})
    return heap


def ice(rng, ys, wobble, middle, low, high_y, level, half):
    """A sheet of ice in a rut: long, narrow, flat, with a broken edge of straight pieces. `rim` is 1 at its edge."""
    heap = Heap()
    rows = np.arange(low, high_y + 0.1, 3.5)
    t = (rows - low) / (high_y - low)
    wide = half * np.clip(np.minimum(t, 1 - t) * 9, 0.0, 1.0) ** 0.6 * rng.uniform(0.62, 1.0, len(rows))
    # A PIECE BROKEN OUT of one side.
    gone = (t > 0.52) & (t < 0.64)
    centre = middle + np.interp(rows, ys, wobble)
    across = np.array((-1.0, -0.55, 0.0, 0.55, 1.0))
    corners = np.stack((centre[:, None] + wide[:, None] * across[None, :] + rng.normal(0, 0.5, (len(rows), 5)), np.repeat(rows[:, None], 5, 1) + rng.normal(0, 0.7, (len(rows), 5)),
                        np.full((len(rows), 5), level)), -1)
    corners[gone, 3:, 0] = corners[gone, 2:3, 0] + rng.uniform(0.4, 2.0, (gone.sum(), 2)).cumsum(1)
    a = (np.arange(len(rows) - 1)[:, None] * 5 + np.arange(4)[None, :]).ravel()
    rim = np.repeat(np.array((1.0, 0.2, 0.0, 0.2, 1.0))[None, :], len(rows), 0)
    rim[gone, 3:] = 1.0
    rim = np.maximum(rim, np.clip(1 - np.minimum(t, 1 - t) * 14, 0, 1)[:, None])
    heap.add(corners.reshape(-1, 3), np.stack((a, a + 1, a + 6, a + 5), 1), corners.reshape(-1, 3)[:, :2] / 100.0, rim=rim.ravel())
    return heap


def stones(rng, places, sizes):
    """Small stones and clods: a ball of 80 faces each, pressed flat and knocked out of round."""
    import bmesh

    ball = bmesh.new()
    bmesh.ops.create_icosphere(ball, subdivisions=2, radius=1.0)
    corners = np.array([v.co[:] for v in ball.verts])
    faces = np.array([[v.index for v in f.verts] for f in ball.faces])
    ball.free()
    heap = Heap()
    for place, size in zip(places, sizes, strict=True):
        knocked = corners * rng.uniform(0.75, 1.25, (len(corners), 1)) * (rng.uniform(0.8, 1.3), rng.uniform(0.7, 1.1), rng.uniform(0.45, 0.8)) * size
        turn = rng.uniform(0, 2 * np.pi)
        turned = knocked @ np.array(((math.cos(turn), math.sin(turn), 0), (-math.sin(turn), math.cos(turn), 0), (0, 0, 1)))
        heap.add(turned + np.asarray(place) + (0, 0, 0.25 * size), faces, tone=rng.uniform(0.2, 0.9))
    return heap


def board(rng, long, wide, thick):
    """One board with broken ends: corners and faces, its length along Y."""
    rows = np.linspace(-long / 2, long / 2, 14)
    ring = np.array(((-wide / 2, -thick / 2), (wide / 2, -thick / 2), (wide / 2, thick / 2), (-wide / 2, thick / 2)))
    corners = np.zeros((len(rows), 4, 3))
    corners[:, :, 0], corners[:, :, 2], corners[:, :, 1] = ring[None, :, 0], ring[None, :, 1], rows[:, None]
    corners[:, :, 2] += (np.sin(rows / long * 3.0 + rng.uniform(0, 3)) * 0.9)[:, None] + (rows / long)[:, None] * ring[None, :, 0] * rng.uniform(-0.12, 0.12)
    for end in (0, -1):
        corners[end, :, 1] += rng.uniform(-5.5, 5.5, 4)[[0, 1, 1, 0]]
        corners[end, :, 0] *= rng.uniform(0.85, 1.0)
    row, k = np.arange(len(rows) - 1)[:, None] * 4, np.arange(4)[None, :]
    faces = np.stack((row + k, row + (k + 1) % 4, row + 4 + (k + 1) % 4, row + 4 + k), -1).reshape(-1, 4)
    last = (len(rows) - 1) * 4
    # EVERY FACE LOOKS OUTWARD: the game draws a face from its front only, and a board whose faces look inward shows its underside.
    return corners.reshape(-1, 3), np.concatenate((faces, [[3, 2, 1, 0], [last, last + 1, last + 2, last + 3]]))[:, ::-1]


def shavings(rng, places):
    """Curled shavings of 3 to 8 cm: a thin band wound once or twice."""
    heap = Heap()
    for place in places:
        long, wide, r = rng.uniform(3, 8), rng.uniform(0.5, 1.1), rng.uniform(0.5, 1.2)
        t = np.linspace(0, 1, 12)
        wound = t * long / r * rng.uniform(0.6, 1.0)
        turn = rng.uniform(0, 2 * np.pi)
        ahead, aside = np.array((math.cos(turn), math.sin(turn), 0)), np.array((-math.sin(turn), math.cos(turn), 0))
        spine = np.asarray(place)[None, :] + ahead[None, :] * (r * (1 + 0.6 * t) * np.sin(wound) + t * long * 0.35)[:, None] + np.array((0, 0, 1.0))[None, :] * (r * (1 + 0.6 * t) * (1 - np.cos(wound)) + 0.1)[:, None]
        slide = aside[None, :] * (t * rng.uniform(-1.5, 1.5))[:, None]
        a = np.arange(len(t) - 1)
        heap.add(np.concatenate((spine + slide - aside * wide / 2, spine + slide + aside * wide / 2)), np.stack((a, a + 1, a + 13, a + 12), 1), tone=rng.uniform(0.4, 1.0))
    return heap


# looks -----------------------------------------------------------------------------------------------------------------------


def at(n, kit_scale=(1, 1, 1), turn=0.0, unfolded=False):
    """A point's place, turned about Z and then stretched: so a form can lie in any direction."""
    where = n.tree.nodes.new("ShaderNodeTexCoord").outputs["UV" if unfolded else "Object"]
    first, second = n.tree.nodes.new("ShaderNodeMapping"), n.tree.nodes.new("ShaderNodeMapping")
    n.put(first.inputs["Vector"], where)
    first.inputs["Rotation"].default_value = (0, 0, math.radians(turn))
    n.put(second.inputs["Vector"], first.outputs[0])
    n.put(second.inputs["Scale"], kit_scale)
    return second.outputs[0]


def chance(n, where, size, detail=4, rough=0.6, twist=0.0):
    node = n.tree.nodes.new("ShaderNodeTexNoise")
    n.put(node.inputs["Vector"], where)
    for name, value in (("Scale", 1.0 / size), ("Detail", detail), ("Roughness", rough), ("Distortion", twist)):
        n.put(node.inputs[name], value)
    return node.outputs[0]


def cells(n, where, size):
    node = n.tree.nodes.new("ShaderNodeTexVoronoi")
    node.feature = "DISTANCE_TO_EDGE"
    n.put(node.inputs["Vector"], where)
    n.put(node.inputs["Scale"], 1.0 / size)
    return node.outputs["Distance"]


def looks_up(n):
    part = n.tree.nodes.new("ShaderNodeSeparateXYZ")
    n.put(part.inputs[0], n.tree.nodes.new("ShaderNodeNewGeometry").outputs["Normal"])
    return part.outputs["Z"]


def ground_look(name, frost, bare=False):
    """The floor: matted dry grass that lies in three directions over dark earth, frost on its blades first and with a torn rim, and
    the road's bare earth where the mesh says so. `frost` is how much of it is white, or "x": none on the left, all on the right."""
    import blender_kit as kit

    n = kit.Nodes(name)
    blades = None
    for turn in (11.0, 47.0, 83.0, 121.0, 158.0):
        one = n.fit(chance(n, at(n, (1, 0.13, 1), turn), 0.42, 2, 0.5), 0.52, 0.70)
        blades = one if blades is None else n.math("MAXIMUM", blades, one)
    lay = n.fit(chance(n, at(n, (1, 0.3, 1), 40.0), 9.0, 3), 0.25, 0.75)
    cover = n.fit(chance(n, at(n), 60.0, 4), 0.30, 0.52, 0.25, 1.0)
    straw = n.mix(STRAW_DARK, STRAW_PALE, n.math("MULTIPLY", n.fit(lay, 0, 1, 0.35, 1.0), n.fit(blades, 0, 1, 0.4, 1.0)))
    is_road = 1.0 if bare else n.layer("road")
    grass = n.math("MULTIPLY", n.math("MULTIPLY", cover, n.fit(blades, 0, 1, 0.5, 1.0)), n.math("SUBTRACT", 1.0, is_road))
    clods = n.fit(chance(n, at(n), 4.0, 5, 0.7), 0.3, 0.75)
    earth = n.mix(n.mix(EARTH, (0.105, 0.090, 0.074), clods), (0.026, 0.022, 0.019), n.layer("dark"))
    colour = n.mix(earth, straw, grass)
    if frost == "x":
        part = n.tree.nodes.new("ShaderNodeSeparateXYZ")
        n.put(part.inputs[0], at(n))
        amount = n.fit(part.outputs["X"], -170.0, 170.0, 0.0, 1.0)
    else:
        amount = frost
    torn = n.math("ADD", n.math("ADD", n.math("MULTIPLY", chance(n, at(n), 110.0, 5, 0.62), 1.3), n.math("MULTIPLY", chance(n, at(n), 13.0, 4), 0.35)), n.math("MULTIPLY", blades, 0.22))
    lies = n.math("MULTIPLY", n.fit(n.math("ADD", torn, n.math("MULTIPLY", amount, 1.5)), 1.50, 1.68), n.math("SUBTRACT", 1.0, n.math("MULTIPLY", is_road, 0.6)))
    lies = n.math("MAXIMUM", n.math("MULTIPLY", lies, n.fit(blades, 0, 1, 0.55, 1.0)), n.layer("white"))
    colour = n.mix(colour, FROST, n.math("MULTIPLY", lies, 0.88))
    height = n.math("ADD", n.math("MULTIPLY", n.math("MULTIPLY", blades, cover), 0.7), n.math("MULTIPLY", chance(n, at(n), 2.5, 3), 0.5))
    n.set(Base_Color=colour, Roughness=n.fit(lies, 0, 1, 0.92, 0.62), Specular_IOR_Level=0.25, Normal=n.bump(height, 1.1))
    return n.material


def grass_look():
    """A blade is lit from both sides: half of the light that falls on its back comes through."""
    import blender_kit as kit

    n = kit.Nodes("blades")
    colour = n.mix(n.mix((0.105, 0.085, 0.055), (0.275, 0.238, 0.160), n.layer("tone")), (0.50, 0.51, 0.52), n.layer("white"))
    front, back, both = (n.tree.nodes.new(f"ShaderNode{k}") for k in ("BsdfDiffuse", "BsdfTranslucent", "MixShader"))
    for node in (front, back):
        n.put(node.inputs["Color"], colour)
    both.inputs[0].default_value = 0.5
    n.tree.links.new(front.outputs[0], both.inputs[1])
    n.tree.links.new(back.outputs[0], both.inputs[2])
    n.tree.links.new(both.outputs[0], n.end.inputs["Surface"])
    return n.material


def bark_look(unfolded=True, frost=True):
    """Plates of bark 3 to 6 cm wide with dark cracks between them that run along the branch; frost only on what looks up."""
    import blender_kit as kit

    n = kit.Nodes("bark")
    wide = 100.0 if unfolded else 1.0
    plate = cells(n, at(n, (wide, wide * 0.17, 1), unfolded=unfolded), 1.5)
    crack = n.fit(plate, 0.02, 0.11)
    fibre = chance(n, at(n, (wide, wide * 0.05, 1), unfolded=unfolded), 0.9, 3, 0.6)
    colour = n.mix((0.030, 0.026, 0.023), (0.092, 0.082, 0.072), n.math("MULTIPLY", n.fit(fibre, 0.3, 0.7, 0.4, 1.0), n.fit(n.layer("tone"), 0, 1, 0.75, 1.1)))
    colour = n.mix((0.012, 0.010, 0.009), colour, n.fit(crack, 0, 1, 0.35, 1.0))
    white = n.math("MULTIPLY", n.fit(n.math("ADD", looks_up(n), n.math("MULTIPLY", chance(n, at(n), 9.0, 4), 0.7)), 1.05, 1.32), n.fit(crack, 0, 1, 0.25, 1.0))
    if frost:
        colour = n.mix(colour, FROST, n.math("MULTIPLY", white, 0.8))
    n.set(Base_Color=colour, Roughness=0.9, Specular_IOR_Level=0.2, Normal=n.bump(n.math("ADD", crack, n.math("MULTIPLY", fibre, 0.25)), 1.6))
    return n.material


def wood_look(frost=True):
    """Old grey boards: the grain along the board at its own size, thin dark splits, a knot here and there, frost on the upper side."""
    import blender_kit as kit

    n = kit.Nodes("old_wood")
    grain = chance(n, at(n, (1, 0.03, 1)), 1.1, 3, 0.55, 0.5)
    wide = chance(n, at(n, (1, 0.05, 1)), 3.2, 2)
    split = n.fit(chance(n, at(n, (1, 0.012, 1)), 1.7, 1), 0.70, 0.76)
    knot = n.fit(cells(n, at(n, (1, 0.5, 1)), 23.0), 0.40, 0.46)
    colour = n.mix((0.090, 0.080, 0.071), (0.400, 0.372, 0.335), n.math("MULTIPLY", n.fit(grain, 0.32, 0.68, 0.25, 1.0), n.fit(wide, 0.3, 0.7, 0.65, 1.0)))
    colour = n.mix(n.mix(colour, (0.017, 0.014, 0.012), split), (0.035, 0.027, 0.021), knot)
    white = n.fit(n.math("ADD", looks_up(n), n.math("ADD", n.math("MULTIPLY", chance(n, at(n, (1, 0.25, 1)), 6.0, 5, 0.7), 0.8), n.math("MULTIPLY", grain, 0.25))), 1.62, 1.86)
    if frost:
        colour = n.mix(colour, FROST, n.math("MULTIPLY", white, 0.5))
    n.set(Base_Color=colour, Roughness=0.85, Specular_IOR_Level=0.25, Normal=n.bump(n.math("SUBTRACT", n.math("MULTIPLY", grain, 0.5), split), 0.5))
    return n.material


def ice_look():
    """Dark and a little see-through in the middle, white only at its rim and along thin cracks, and it gleams dully."""
    import blender_kit as kit

    n = kit.Nodes("ice")
    crack = n.fit(cells(n, at(n, (1, 0.45, 1)), 24.0), 0.005, 0.0)
    milky = n.math("MULTIPLY", n.fit(chance(n, at(n), 19.0, 4, 0.6), 0.56, 0.70), n.fit(chance(n, at(n), 1.1, 3), 0.25, 0.75, 0.55, 1.0))
    rim = n.math("MULTIPLY", n.layer("rim"), n.fit(chance(n, at(n), 2.6, 3), 0.2, 0.8, 0.45, 1.25))
    white = n.math("MAXIMUM", n.math("MAXIMUM", n.fit(rim, 0.30, 1.0), n.math("MULTIPLY", crack, 0.25)), n.math("MULTIPLY", milky, 0.42))
    n.set(Base_Color=n.mix((0.030, 0.027, 0.024), (0.50, 0.52, 0.53), white), Roughness=n.fit(white, 0, 1, 0.20, 0.7), Specular_IOR_Level=0.6,
          Alpha=n.fit(white, 0, 1, 0.72, 1.0), Normal=n.bump(chance(n, at(n), 22.0, 2), 0.25))
    return n.material


def simple(name, low, high, size, rough=0.85, metal=0.0, frost=0.0, glow=None):
    import blender_kit as kit

    n = kit.Nodes(name)
    colour = n.mix(low, high, n.math("MULTIPLY", n.fit(chance(n, at(n), size, 4), 0.3, 0.7), n.fit(n.layer("tone"), 0, 1, 0.6, 1.0)))
    if frost:
        colour = n.mix(colour, FROST, n.math("MULTIPLY", n.fit(n.math("ADD", looks_up(n), n.math("MULTIPLY", chance(n, at(n), 5.0, 3), 0.6)), 0.9, 1.2), frost))
    n.set(Base_Color=colour, Roughness=rough, Metallic=metal, Specular_IOR_Level=0.3)
    if glow:
        n.set(Emission_Color=glow[0], Emission_Strength=glow[1], Alpha=glow[2])
    return n.material


# scenes ----------------------------------------------------------------------------------------------------------------------


def floor(x, material, hole=None):
    """Sixteen metres of flat floor round a scene, with a hole where a finer mesh lies."""
    heap = Heap()
    if hole is None:
        heap.add([(-800, -800, 0), (800, -800, 0), (800, 800, 0), (-800, 800, 0)], [(0, 1, 2, 3)])
    else:
        (x0, y0), (x1, y1) = hole
        for box in (((-800, -800), (800, y0)), ((-800, y1), (800, 800)), ((-800, y0), (x0, y1)), ((x1, y0), (800, y1))):
            (a, b), (c, d) = box
            heap.add([(a, b, 0), (c, b, 0), (c, d, 0), (a, d, 0)], [(0, 1, 2, 3)])
    return heap.mesh("floor", material, place=(x, 0, 0))


#: The lantern's bars: how many, and the angle of the first from the drawing's right towards up the screen. The game paints their
#: shades into the lamp's light from these two numbers.
BARS = (6, 0.0)


def lantern(x, iron, horn, wax, flame):
    """A standing lantern of iron and horn, 40 cm: a foot, six bars, panes of horn between them, a roof with a ring, a candle inside."""
    import bmesh
    import bpy
    from mathutils import Matrix

    def made(name, material, parts):
        mesh, forms = bpy.data.meshes.new(name), bmesh.new()
        for kind, values in parts:
            if kind == "round":
                r1, r2, z0, z1, around = values
                bmesh.ops.create_cone(forms, cap_ends=True, segments=around, radius1=r1, radius2=r2, depth=z1 - z0, matrix=Matrix.Translation((0, 0, (z0 + z1) / 2)))
            else:
                (px, py, pz), (sx, sy, sz) = values
                bmesh.ops.create_cube(forms, size=1.0, matrix=Matrix.Translation((px, py, pz)) @ Matrix.Diagonal((sx, sy, sz, 1)))
        forms.to_mesh(mesh)
        forms.free()
        mesh.materials.append(material)
        thing = bpy.data.objects.new(name, mesh)
        thing.location = (x, 0, 0)
        bpy.context.scene.collection.objects.link(thing)
        return thing

    bars = [("box", ((8.3 * math.cos(a), 8.3 * math.sin(a), 15.5), (1.3, 1.3, 23.0))) for a in np.arange(BARS[0]) * 2 * np.pi / BARS[0] + BARS[1]]
    made("lantern_iron", iron, [("round", (10.5, 9.5, 0.0, 2.2, 12)), ("round", (9.2, 9.2, 2.2, 4.2, 12)), ("round", (9.4, 9.4, 26.0, 27.6, 12)), ("round", (11.0, 3.2, 27.6, 34.0, 12)),
                                ("round", (3.2, 2.4, 34.0, 36.0, 8)), *bars])
    made("lantern_horn", horn, [("round", (7.9, 7.9, 4.2, 26.0, 12))])
    made("lantern_wax", wax, [("round", (1.7, 1.6, 4.2, 12.5, 8))])
    made("lantern_flame", flame, [("round", (0.9, 0.15, 12.9, 16.2, 6))])
    ring = Heap()
    turn = np.linspace(0, 2 * np.pi, 13)
    ring.add(*tube(np.stack((3.4 * np.cos(turn), np.zeros(13), 38.6 + 3.4 * np.sin(turn)), 1), np.full(13, 0.55), 5)[:2])
    ring.mesh("lantern_ring", iron, place=(x, 0, 0))
    light = bpy.data.lights.new("flame", "POINT")
    light.energy, light.color, light.shadow_soft_size = 2.0e6, (1.0, 0.56, 0.22), 1.2
    thing = bpy.data.objects.new("flame", light)
    thing.location = (x, 0, 14.5)
    bpy.context.scene.collection.objects.link(thing)


def build(only, samples, folder):
    import blender_kit as kit
    import bpy
    from mathutils import Vector

    kit.fresh_scene()
    kit.use_graphics_card(samples)
    bpy.context.scene.cycles.transparent_max_bounces = 24
    sun = bpy.data.lights.new("moon", "SUN")
    sun.angle, sun.energy, sun.color = np.radians(0.7), MOON_STRENGTH, MOON_COLOUR
    moon = bpy.data.objects.new("moon", sun)
    moon.rotation_euler = Vector(MOON).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(moon)
    kit.background(SKY, SKY_STRENGTH)
    rng = np.random.default_rng(41)
    blades, stone = grass_look(), simple("stone", (0.045, 0.042, 0.040), (0.150, 0.142, 0.132), 3.0, frost=0.7)
    views = {}

    if "tree" in only:
        x = SCENES["tree"]
        floor(x, ground_look("floor_tree", 0.5))
        bark, twigs = tree(np.random.default_rng(7))
        bark.mesh("tree", bark_look(), place=(x, 0, 0))
        twigs.mesh("twigs", simple("twig", (0.030, 0.026, 0.023), (0.075, 0.066, 0.058), 4.0), place=(x, 0, 0))
        places = scattered(rng, 70, (-330, -330), (330, 330), lambda a, b: 45 < math.hypot(a, b))
        tufts(rng, places, rng.choice((16.0, 24.0, 33.0), len(places), p=(0.45, 0.35, 0.2)), np.full(len(places), 0.6)).mesh("tufts", blades, place=(x, 0, 0))
        kit.person(180.0, (x + 150, -60, 0))
        views["tree"] = ((x - 240, -520, 300), (x + 10, 0, 135), 62.0)
    if "grass" in only:
        x = SCENES["grass"]
        floor(x, ground_look("floor_grass", "x"))
        places = scattered(rng, 260, (-330, -260), (330, 260))
        # THICKER ROUND A FIELD STONE, as they are at walls and graves.
        places = np.concatenate((places, np.array((70.0, 35.0, 0.0)) + np.concatenate((rng.normal(0, 1, (46, 2)) * 26, np.zeros((46, 1))), 1)))
        places = places[np.hypot(places[:, 0] - 70, places[:, 1] - 35) > 15]
        heap = tufts(rng, places, rng.choice((16.0, 24.0, 33.0), len(places), p=(0.45, 0.35, 0.2)), np.clip((places[:, 0] + 45) / 90, 0, 1) * 0.95)
        heap.mesh("tufts", blades, place=(x, 0, 0))
        stones(rng, [(70.0, 35.0, 3.0)], [17.0]).mesh("field_stone", stone, place=(x, 0, 0))
        kit.person(180.0, (x - 190, 40, 0))
        views["grass"] = ((x, -215, 185), (x, 5, 5), 58.0)
    if "road" in only:
        x = SCENES["road"]
        xs, ys, high, is_road, dark, white, wobble = road(np.random.default_rng(3))
        look = ground_look("floor_road", 0.42)
        floor(x, look, ((-210, -450), (210, 450)))
        road_mesh(xs, ys, high, road=is_road, dark=dark, white=white).mesh("road", look, place=(x, 0, 0))
        cold = ice_look()
        for low, top in ((-205.0, -95.0), (40.0, 100.0)):
            rows = (ys >= low) & (ys <= top)
            level = high[rows][:, np.abs(xs - 64).argmin()].min() + 2.1
            ice(rng, ys, wobble, 64.0, low, top, level, 7.6).mesh("ice", cold, place=(x, 0, 0))

        def beside_a_rut(a, b):
            return min(abs(abs(a - 64) - 15), abs(abs(a + 66) - 15)) < 7 or 140 < abs(a) < 165

        places = scattered(rng, 110, (-205, -440), (205, 440), beside_a_rut)
        places[:, 2] = high[np.abs(ys[:, None] - places[None, :, 1]).argmin(0), np.abs(xs[:, None] - places[None, :, 0]).argmin(0)]
        stones(rng, places, rng.uniform(1.0, 4.0, len(places)) ** 1.0).mesh("stones", stone, place=(x, 0, 0))
        places = scattered(rng, 60, (-205, -440), (205, 440), lambda a, b: abs(a) > 150)
        tufts(rng, places, rng.choice((16.0, 24.0, 33.0), len(places), p=(0.6, 0.3, 0.1)), np.full(len(places), 0.4)).mesh("tufts", blades, place=(x, 0, 0))
        kit.person(180.0, (x - 5, 150, 0))
        views["road"] = ((x - 25, -235, 200), (x + 10, -40, 0), 62.0)
    if "lantern" in only:
        x = SCENES["lantern"]
        floor(x, ground_look("floor_lantern", 0.3))
        lantern(x, simple("iron", (0.016, 0.014, 0.013), (0.060, 0.045, 0.036), 2.2, rough=0.6, metal=0.7),
                simple("horn", (0.42, 0.25, 0.10), (0.66, 0.44, 0.20), 3.0, rough=0.45, glow=((1.0, 0.50, 0.17), 5.0, 0.42)),
                simple("wax", (0.42, 0.38, 0.28), (0.52, 0.47, 0.36), 2.0, rough=0.5, glow=((1.0, 0.6, 0.3), 1.2, 1.0)),
                simple("flame", (1.0, 0.7, 0.3), (1.0, 0.8, 0.45), 1.0, glow=((1.0, 0.72, 0.36), 420.0, 1.0)))
        places = scattered(rng, 90, (-320, -320), (320, 320), lambda a, b: math.hypot(a, b) > 22)
        tufts(rng, places, rng.choice((16.0, 24.0, 33.0), len(places), p=(0.45, 0.35, 0.2)), np.full(len(places), 0.3)).mesh("tufts", blades, place=(x, 0, 0))
        kit.person(180.0, (x + 150, 30, 0))
        views["lantern"] = ((x + 35, -150, 105), (x, 0, 17), 52.0)
    if "board" in only:
        x = SCENES["board"]
        floor(x, ground_look("floor_board", 0.45))
        wood = wood_look()
        for k, (place, turn, tilt) in enumerate((((-25, 0, 2.0), 0.20, 0.0), ((2, 14, 2.2), 0.05, 0.0), ((26, -8, 5.5), -0.16, 0.05), ((70, 30, 14.0), 1.15, 0.13), ((-70, 60, 1.6), -0.6, 0.0))):
            heap = Heap()
            heap.add(*board(rng, rng.uniform(170, 240), rng.uniform(15, 21), 2.6))
            thing = heap.mesh(f"board_{k}", wood, sharp=40.0, place=(x + place[0], place[1], place[2]))
            thing.rotation_euler = (tilt, tilt * 0.4, turn)
        places = np.array((-70.0, -60.0, 0.0)) + np.concatenate((rng.normal(0, 1, (90, 2)) * (30, 20), np.zeros((90, 1))), 1)
        shavings(rng, places).mesh("shavings", simple("shaving", (0.46, 0.34, 0.20), (0.74, 0.60, 0.40), 1.5, rough=0.7), place=(x, 0, 0))
        places = scattered(rng, 70, (-320, -320), (320, 320), lambda a, b: abs(a) > 95 or abs(b) > 135)
        tufts(rng, places, rng.choice((16.0, 24.0, 33.0), len(places), p=(0.45, 0.35, 0.2)), np.full(len(places), 0.45)).mesh("tufts", blades, place=(x, 0, 0))
        kit.person(180.0, (x + 165, -30, 0))
        views["board"] = ((x - 20, -225, 180), (x - 15, -10, 4), 60.0)

    for name, (place, to, wide) in views.items():
        kit.camera(place, to, wide)
        kit.picture(folder / f"{name}_large.png", LARGE)
        seen = kit.game_camera(800.0, (SCENES[name], -230.0 if name == "tree" else 0.0, 90))
        seen.data.clip_start = NOT_DRAWN_NEARER
        kit.picture(folder / f"{name}_game.png", SCREEN, PART)
        print("DRAWN", name)


def sheet(folder, out):
    """The pictures joined, two a scene, and how light each is: the floor where the moon falls and in the shade, with its colour."""
    from PIL import Image, ImageDraw, ImageFont

    rows = []
    font = ImageFont.load_default(size=17)
    for name, words in WORDS.items():
        both = [folder / f"{name}_large.png", folder / f"{name}_game.png"]
        if not all(path.is_file() for path in both):
            continue
        pictures = [Image.open(path).convert("RGB") for path in both]
        seen = np.asarray(pictures[1], float)
        light = seen.mean(2).ravel()
        order = np.argsort(light)
        lit, shade = seen.reshape(-1, 3)[order[int(0.70 * len(order)) : int(0.80 * len(order))]].mean(0), seen.reshape(-1, 3)[order[int(0.03 * len(order)) : int(0.08 * len(order))]].mean(0)
        print(f"{name}: three points in four are darker than ({lit[0]:.0f}, {lit[1]:.0f}, {lit[2]:.0f}); the darkest twentieth is ({shade[0]:.0f}, {shade[1]:.0f}, {shade[2]:.0f}), "
              f"blue {shade[2] / max(shade[0], 1):.2f} times its red; the lightest point {seen.max():.0f}")
        row = Image.new("RGB", (LARGE[0] * 2 + 4, LARGE[1] + 26), (16, 18, 20))
        for k, picture in enumerate(pictures):
            row.paste(picture.resize(LARGE, Image.LANCZOS), (k * (LARGE[0] + 4), 26))
        draw = ImageDraw.Draw(row)
        draw.text((7, 4), f"{words}. LEFT large, RIGHT from the player's distance, point for point", (225, 225, 225), font)
        rows.append(row)
    whole = Image.new("RGB", (rows[0].width, sum(row.height + 4 for row in rows)), (16, 18, 20))
    y = 0
    for row in rows:
        whole.paste(row, (0, y))
        y += row.height + 4
    whole.save(out, quality=92)
    print("sheet", out, whole.size)


def main():
    if "--" in sys.argv:
        sys.path.insert(0, str(pathlib.Path(__file__).parent))
        given = sys.argv[sys.argv.index("--") + 1 :]
        options = dict(x.split("=", 1) for x in given[1:])
        folder = pathlib.Path(given[0])
        folder.mkdir(parents=True, exist_ok=True)
        return build(options.get("only", ",".join(SCENES)).split(","), int(options.get("samples", 64)), folder)
    return sheet(pathlib.Path(sys.argv[1]), sys.argv[2])


if __name__ == "__main__":
    main()
