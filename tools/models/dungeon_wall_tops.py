"""The broken tops of the dungeon's walls: six pieces of 4 x 2 m and two of 2 x 2 m for the corners, one for each block of a wall.

    blender --background --factory-startup --python tools/models/dungeon_wall_tops.py -- <folder>
    python tools/models/dungeon_wall_tops.py              # only the numbers of each piece, no Blender

Each piece is earth with stones of three sizes in it, their edges broken, a few of them gone and small rubble in the gaps. Its middle lies in
the origin and its underside at the height of the wall's top; up is up, in centimetres. NO PIECE IS EVER MIRRORED, only turned.

EVERY CORNER HOLDS A COLOUR: red is how bright its stone is (a half is as bright as the picture), green how much light reaches it, blue how
much earth lies on it. The picture is laid by the place in the piece, 200 cm to a picture.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

#: The name of each piece, how long and how wide it is, and the seed of its chances.
CAPS = {f"cap_{k}": (400, 200, 40 + k) for k in range(1, 7)} | {f"corner_{k}": (200, 200, 60 + k) for k in (1, 2)}
#: Stones of three sizes: the least and the greatest length and width in centimetres, and how often each is laid.
SIZES = (((60, 80), (40, 50), 0.34), ((40, 50), (30, 40), 0.40), ((20, 30), (20, 30), 0.26))
#: One stone in eight is gone, and one in seven stands out.
GONE, STANDS_OUT = 0.13, 0.15
STEP = 10
PICTURE_CM = 200.0


class Piece:
    """Corners, the way each looks, its place in the picture, its colour; and triangles."""

    def __init__(self):
        self.at, self.way, self.place, self.colour, self.faces = [], [], [], [], []

    def ring(self, points, ways, places, colours):
        first = len(self.at)
        self.at += [tuple(p) for p in points]
        self.way += [tuple(np.asarray(w, float) / np.linalg.norm(w)) for w in ways]
        self.place += [tuple(np.asarray(p, float) / PICTURE_CM) for p in places]
        self.colour += [tuple(c) for c in colours]
        return first


def laid_out(rng, long, wide):
    """Where the stones lie, on a grid of 10 cm: the first empty place takes a stone of one of three sizes, or a smaller one where none fits."""
    cells = np.zeros((long // STEP, wide // STEP), bool)
    out = []
    for i in range(cells.shape[0]):
        for j in range(cells.shape[1]):
            if cells[i, j]:
                continue
            kind = SIZES[rng.choice(3, p=[one[2] for one in SIZES])]
            a, b = (int(round(rng.uniform(*one) / STEP)) for one in kind[:2])
            if rng.random() < 0.5:
                a, b = b, a
            while b > 1 and (j + b > cells.shape[1] or cells[i, j : j + b].any()):
                b -= 1
            while a > 1 and (i + a > cells.shape[0] or cells[i : i + a, j : j + b].any()):
                a -= 1
            # NO SLIVERS: a stone is at most twice as long as wide, and a gap of 10 cm stays earth with rubble in it.
            a, b = min(a, 2 * b), min(b, 2 * a)
            cells[i : i + a, j : j + b] = True
            out.append((i * STEP, j * STEP, a * STEP, b * STEP))
    return out


def outline(rng, a, b, joint):
    """A stone's edge seen from above, round its middle: a rectangle whose corners are cut, one of them deep, and whose sides are rough."""
    half = np.array((a, b)) / 2 - joint
    small = min(a, b)
    cuts = rng.uniform(0.05, 0.14, 4) * small
    if rng.random() < 0.45:
        cuts[rng.integers(4)] = rng.uniform(0.25, 0.42) * small
    corners = []
    for k, (sx, sy) in enumerate(((-1, -1), (1, -1), (1, 1), (-1, 1))):
        pair = [np.array((sx * half[0], sy * (half[1] - cuts[k]))), np.array((sx * (half[0] - cuts[k]), sy * half[1]))]
        corners += pair if k % 2 == 0 else pair[::-1]
    corners = np.array(corners) + rng.uniform(-0.03, 0.03, (8, 2)) * small
    out = []
    for p, q in zip(corners, np.roll(corners, -1, 0), strict=True):
        parts = max(1, int(np.linalg.norm(q - p) // 13))
        for t in np.arange(parts) / parts:
            out.append(p + (q - p) * t + (rng.normal(0, 1.3, 2) if t else 0))
    out = np.clip(np.array(out), -half - joint + 0.3, half + joint - 0.3)
    # ONCE ROUND, and no two corners nearer than 2.5 cm, or the broken edge would fold over itself.
    out = out[np.argsort(np.arctan2(out[:, 1], out[:, 0]))]
    kept = [out[0]]
    for one in out[1:]:
        if np.linalg.norm(one - kept[-1]) > 2.5 and np.linalg.norm(one - out[0]) > 2.5:
            kept.append(one)
    return np.array(kept)


def stone(piece, rng, middle, edge, top, light, lean=(0.0, 0.0), soft=1.3):
    """One stone: a rough side, a broken edge and a top that leans a little. It goes 3 cm into the earth."""
    n = len(edge)
    turn = np.arange(n)
    along = np.roll(edge, -1, 0) - np.roll(edge, 1, 0)
    out = np.stack((along[:, 1], -along[:, 0]), 1)
    out /= np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-6)
    edge_soft = soft * rng.uniform(0.5, 1.7, n)
    # TOWARDS THE MIDDLE and not along each side's own way, so that the rings never cross.
    inner = edge * (1 - np.minimum(edge_soft / np.maximum(np.linalg.norm(edge, axis=1), 1e-6), 0.45))[:, None]
    high = lambda p: top + p[:, 0] * lean[0] + p[:, 1] * lean[1]  # noqa: E731
    side_top = np.maximum(high(edge) - edge_soft * rng.uniform(0.6, 1.2, n), 0.4)
    shift = rng.uniform(0, PICTURE_CM, 2)
    rings = []
    for flat, z, ways, down, colour in (
        (edge, np.full(n, -3.0), np.c_[out, np.full(n, 0.15)], side_top + 3, (light * 0.80, 0.35, 0.75)),
        (edge, side_top, np.c_[out, np.full(n, 0.30)], np.zeros(n), (light * 1.05, 0.92, 0.10)),
        (inner, high(inner) + rng.uniform(-0.35, 0.35, n), np.c_[out * 0.35 - np.array(lean) + rng.normal(0, 0.12, (n, 2)), np.ones(n)], np.zeros(n), (light, 1.0, 0.0)),
    ):
        rings.append(piece.ring(np.c_[middle + flat, z], ways, shift + middle + flat + out * down[:, None], [colour] * n))
    centre = piece.ring([(*(middle + inner.mean(0)), high(inner.mean(0)[None])[0] + rng.uniform(-0.4, 0.4))], [(-lean[0], -lean[1], 1)], [shift + middle + inner.mean(0)], [(light, 1.0, 0.0)])
    after = np.roll(turn, -1)
    for low, up in zip(rings[:-1], rings[1:], strict=True):
        for a, b in zip(turn, after, strict=True):
            piece.faces += [(low + a, low + b, up + b), (low + a, up + b, up + a)]
    piece.faces += [(rings[2] + a, rings[2] + b, centre) for a, b in zip(turn, after, strict=True)]


def cap(long, wide, seed):
    rng = np.random.default_rng(seed)
    piece = Piece()
    # THE EARTH, uneven, a little lower at the edges so that no line of it shows on the wall's face.
    x, y = np.meshgrid(np.linspace(-long / 2, long / 2, long // 20 + 1), np.linspace(-wide / 2, wide / 2, wide // 20 + 1), indexing="ij")
    edge = np.minimum(long / 2 - abs(x), wide / 2 - abs(y))
    z = np.where(edge < 1, 0.3, 1.6 + rng.uniform(-0.9, 1.3, x.shape))
    slope = np.gradient(z, 20)
    points = np.c_[x.ravel(), y.ravel(), z.ravel()]
    ways = np.c_[-slope[0].ravel(), -slope[1].ravel(), np.ones(x.size)]
    piece.ring(points, ways, points[:, :2], [(0.5 * rng.uniform(0.8, 1.2), 0.75, 1.0) for _ in range(x.size)])
    rows = x.shape[1]
    for i in range(x.shape[0] - 1):
        for j in range(rows - 1):
            a, b, c, d = i * rows + j, (i + 1) * rows + j, (i + 1) * rows + j + 1, i * rows + j + 1
            piece.faces += [(a, b, c), (a, c, d)]
    stones, gone, standing = 0, 0, 0
    for i, j, a, b in laid_out(rng, long, wide):
        middle = np.array((i + a / 2 - long / 2, j + b / 2 - wide / 2))
        if rng.random() < GONE or min(a, b) <= STEP:
            gone += 1
            for _ in range(max(1, a * b // 450)):
                size = rng.uniform(4, 11)
                pebble(piece, rng, middle + rng.uniform(-0.5, 0.5, 2) * (a - 11, b - 11), size)
            continue
        high = rng.random() < STANDS_OUT
        standing += high
        stones += 1
        top = rng.uniform(9, 15) if high else rng.uniform(2.8, 6.0)
        stone(piece, rng, middle, outline(rng, a, b, rng.uniform(1.0, 2.6)), top, 0.5 * rng.uniform(0.74, 1.22), rng.normal(0, 0.03, 2).clip(-0.06, 0.06))
    return piece, stones, gone, standing


def pebble(piece, rng, middle, size):
    """A piece of rubble: five or six corners, sharp."""
    n = int(rng.integers(5, 7))
    turn = np.sort(rng.uniform(0, 2 * np.pi, n) * 0.35 + np.arange(n) / n * 2 * np.pi * 0.9)
    edge = np.stack((np.cos(turn), np.sin(turn)), 1) * size / 2 * rng.uniform(0.7, 1.1, (n, 1))
    stone(piece, rng, middle, edge, 1.6 + size * rng.uniform(0.25, 0.5), 0.5 * rng.uniform(0.75, 1.15), rng.normal(0, 0.12, 2), soft=size * 0.12)


def export(folder):
    import bpy

    folder.mkdir(parents=True, exist_ok=True)
    for name, (long, wide, seed) in CAPS.items():
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.context.scene.unit_settings.scale_length = 0.01
        piece = cap(long, wide, seed)[0]
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(piece.at, [], piece.faces)
        if len(mesh.polygons) != len(piece.faces) or mesh.validate():
            raise RuntimeError(f"{name}: Blender dropped or changed a face")
        which = np.empty(len(mesh.loops), int)
        mesh.loops.foreach_get("vertex_index", which)
        mesh.uv_layers.new(name="UVMap").uv.foreach_set("vector", np.array(piece.place, np.float32)[which].ravel())
        colour = mesh.color_attributes.new("Col", "FLOAT_COLOR", "CORNER")
        colour.data.foreach_set("color", np.c_[np.array(piece.colour), np.ones(len(piece.colour))][which].astype(np.float32).ravel())
        mesh.polygons.foreach_set("use_smooth", np.ones(len(mesh.polygons), bool))
        mesh.normals_split_custom_set_from_vertices(piece.way)
        mesh.materials.append(bpy.data.materials.new("wall_cap"))
        thing = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(thing)
        thing.select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="FACE",
                                 axis_forward="-Z", axis_up="Y", colors_type="LINEAR")
        print("SM1 file", name, "triangles", len(mesh.polygons))


if __name__ == "__main__":
    if "--" in sys.argv:
        export(pathlib.Path(sys.argv[sys.argv.index("--") + 1]))
    else:
        for name, (long, wide, seed) in CAPS.items():
            piece, stones, gone, standing = cap(long, wide, seed)
            at = np.array(piece.at)
            print(name, "stones", stones, "gone", gone, "standing out", standing, "triangles", len(piece.faces), "from", at.min(0).round(1), "to", at.max(0).round(1))
