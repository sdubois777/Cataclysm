"""One set of pictures for all houses of the Void's town: what lies where on it, the stones and slates it is taken from, and the taking.

    blender --background --factory-startup --python void_piece_atlas.py -- <folder> [dry]

The pictures are 2048 x 2048 points, 2.5 to the centimetre, which is what the game's camera shows of a roof at 2560 points. They hold PANELS,
each made of the same stones, slates and beams, by the same makers and with the same formulas, as the approved pictures' own house
(`void_town_parts.py`, `void_town_looks.py`), seen straight on. A panel that comes again does so to the point: what crosses its rim is there a second
time on the other side, and its formulas read a place on a cylinder (`where`), so no seam is drawn.

`house_colour.png`, `house_normal.png` (red right, green up), `house_orm.png` (red: how open to light, green: roughness, blue: metal). Lengths are centimetres.
"""

from __future__ import annotations

import pathlib
import sys
from dataclasses import dataclass

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_town_parts as parts  # noqa: E402
from field import noise  # noqa: E402
from void_town_parts import Heap, turns  # noqa: E402

POINTS, FINE = 2048, 2.5
SIZE, WIDE, RIM = POINTS / FINE, 400.0, 4.0


@dataclass(frozen=True)
class Panel:
    """Where a panel lies on the pictures, in cm from their lower left corner; round it `RIM` cm of itself again."""

    left: float
    low: float
    wide: float
    high: float

    def at(self, u, v):
        return np.stack(np.broadcast_arrays(self.left + np.asarray(u, float), self.low + np.asarray(v, float)), -1)


def _stack(left, names):
    low, out = 4.8, {}
    for name, high in names:
        out[name] = Panel(left, low, WIDE, high)
        low += high + 2 * RIM
    if low > SIZE:
        raise ValueError(f"column at {left} is {low} cm high")
    return out


SLATE_ROWS, SLATE_STEP = 14, 21.0
WALL_HIGH, CELL = 300.0, (50.0, 24.0)
CELLS = (8, 6)
BEAMS, BEAM, PLANKS, PLANK = 6, 14.0, 4, 17.0
#: The right column has about 190 cm left: for the ruins and the plasterless house of step 1.
PANELS = _stack(4.8, (("slate", SLATE_ROWS * SLATE_STEP), ("ridge", 48.0), ("dressed", CELLS[1] * CELL[1]), ("beams", BEAMS * BEAM), ("planks", PLANKS * PLANK), ("crown", 50.0)))
PANELS |= _stack(414.4, (("wall", WALL_HIGH), ("plaster", 200.0)))


# what the house and the pictures both need to know ---------------------------------------------------------------------------


def _cuts(rng, low, high):
    """Widths between two numbers that fill a panel exactly: where each piece begins, and the panel's end."""
    wide = []
    while sum(wide) < WIDE - 0.5 * (low + high):
        wide.append(rng.uniform(low, high))
    return np.r_[0, np.cumsum(wide)] * WIDE / sum(wide)


def _layout():
    rng = np.random.default_rng(2031)
    high = []
    while sum(high) < WALL_HIGH - 8:
        high.append(rng.uniform(11.5, 20))
    return ([_cuts(rng, 19, 31) for _ in range(SLATE_ROWS)], np.r_[0, np.cumsum(high)] * WALL_HIGH / sum(high), [_cuts(rng, 14, 42) for _ in high])


#: The slates' joints row by row, the lines between the wall's courses, and each course's joints.
SLATES, COURSES, STONES = _layout()


# the panels' own stones ------------------------------------------------------------------------------------------------------


def _again(x, half):
    """Each piece's place, and once more a panel's width beside it where it crosses the rim."""
    return [0.0] + [s for s in (-WIDE, WIDE) if x + s + half > -RIM - 4 and x + s - half < WIDE + RIM + 4]


def _blocks(heaps, name, seed, middle, half, turn, round_, chips, tone, k=4):
    """`parts.blocks`, and what crosses a panel's rim once more on the other side, the very same stone."""
    middle, half = np.asarray(middle, float), np.asarray(half, float)
    for shift in (-WIDE, 0.0, WIDE):
        # THE SAME DICE for each of the three, so that the stone cut at the left rim goes on at the right one.
        made = Heap(grain=name in ("beams", "planks"))
        parts.blocks(made, name, np.random.default_rng(seed), middle, half, turn, round_, chips, k, tone)
        corners, faces, tones = made.all()
        each = len(corners) // len(middle)
        there = np.repeat([shift == 0 or shift in _again(m[0], h[0]) for m, h in zip(middle, half, strict=True)], each)
        number = np.cumsum(there) - 1
        where = corners.copy()
        corners = corners + (shift, 0, 0)
        faces = number[faces[there[faces].all(1)]]
        grain = np.vstack(made.grain)[there] if made.grain is not None else None
        heaps.append((name, corners[there], faces, tones[there], where[there], grain))


def _sheet(heaps, name, panel, depth, bulge=None, step=4.0):
    """A level ground behind or under the stones."""
    u, v = np.meshgrid(np.arange(-8, panel.wide + 8 + step, step), np.arange(-8, panel.high + 8 + step, step), indexing="ij")
    flat = np.stack((u, v, 0 * u), -1).reshape(-1, 3)
    z = depth if bulge is None else depth + bulge(round_the(flat))
    n, m = u.shape
    i = np.arange((n - 1) * m).reshape(n - 1, m)[:, :-1].ravel()
    corners = np.c_[flat[:, :2], np.broadcast_to(z, len(flat))]
    heaps.append((name, corners, np.stack((i, i + m, i + m + 1, i + 1), 1), np.full(len(flat), 0.5), corners.copy(), None))


def round_the(p, shift=0.0):
    """A panel's place on a cylinder: the same a panel's width on, and true to length."""
    r = WIDE / (2 * np.pi)
    a = p[:, 0] / r
    return np.c_[(r + p[:, 2]) * np.cos(a), (r + p[:, 2]) * np.sin(a), p[:, 1] + shift]


def slate():
    rng, out = np.random.default_rng(1), []
    middle, half, tilt = [], [], []
    for row in range(-2, SLATE_ROWS + 2):
        cuts = SLATES[row % SLATE_ROWS]
        own = np.random.default_rng(50 + row % SLATE_ROWS)
        n = len(cuts) - 1
        middle.append(np.c_[(cuts[:-1] + cuts[1:]) / 2, row * SLATE_STEP + 17 + own.normal(0, 0.5, n), 1.2 * own.random(n)])
        half.append(np.c_[np.diff(cuts) / 2 - 0.35, np.full(n, 17.0), own.uniform(0.75, 1.15, n)])
        tilt.append(np.c_[-0.055 + own.normal(0, 0.012, n), own.normal(0, 0.012, n), own.normal(0, 0.010, n), own.random(n)])
    middle, half, tilt = np.vstack(middle), np.vstack(half), np.vstack(tilt)
    _sheet(out, "slate", PANELS["slate"], -3)
    _blocks(out, "slate", 2, middle, half, turns(*tilt[:, :3].T), 0.5, 0.55, tilt[:, 3])
    return out, rng


def ridge():
    out, n = [], 11
    rng = np.random.default_rng(3)
    _sheet(out, "slate", PANELS["ridge"], -3)
    for row in (0, 1):
        u = (np.arange(n) + 0.5) * WIDE / n
        _blocks(out, "slate", 4 + row, np.c_[u, np.full(n, 12 + 24.0 * row), 0.4 * (np.arange(n) % 2)], np.c_[np.full(n, WIDE / n / 2 + 0.6), np.full(n, 11.6), np.full(n, 1.7)],
                turns(rng.normal(0, 0.01, n), rng.normal(0, 0.02, n), np.zeros(n)), 1.0, 0.7, rng.uniform(0.5, 1, n))
    return out, rng


def wall():
    rng, out = np.random.default_rng(6), []
    middle, half = [], []
    for k in range(-1, len(COURSES)):
        row = k % (len(COURSES) - 1)
        low, high = COURSES[row], COURSES[row + 1]
        by = WALL_HIGH * (k // (len(COURSES) - 1))
        own, cuts = np.random.default_rng(300 + row), STONES[row]
        n = len(cuts) - 1
        middle.append(np.c_[(cuts[:-1] + cuts[1:]) / 2, np.full(n, (low + high) / 2 + by), own.normal(0, 0.9, n) - 11, own.random(n), own.normal(0, 0.016, (n, 3)), own.uniform(1.2, 3.4, n)])
        half.append(np.c_[np.diff(cuts) / 2 - 0.9, np.full(n, (high - low) / 2 - 0.8), np.full(n, 11.0)])
    middle, half = np.vstack(middle), np.vstack(half)
    _sheet(out, "core", PANELS["wall"], -3.4, lambda p: 0.9 * noise(p, 9, 3))
    _blocks(out, "wall", 7, middle[:, :3], half, turns(*middle[:, 4:7].T), middle[:, 7], 2.3, middle[:, 3])
    return out, rng


def plaster():
    out = []
    _sheet(out, "plaster", PANELS["plaster"], 0, lambda p: 1.3 * noise(p, 46, 64) + 0.5 * noise(p, 11, 65) + 0.25 * noise(p, 4, 66), 2.0)
    return out, None


def dressed():
    """Single stones for what stands out of a wall: corners, frames, sills, and what has fallen."""
    rng, out = np.random.default_rng(8), []
    i, j = (a.ravel() for a in np.meshgrid(np.arange(CELLS[0]), np.arange(CELLS[1]), indexing="ij"))
    n = len(i)
    _sheet(out, "wall", PANELS["dressed"], -5)
    _blocks(out, "wall", 9, np.c_[(i + 0.5) * CELL[0], (j + 0.5) * CELL[1], np.full(n, -12.0)], np.tile((CELL[0] / 2 - 0.1, CELL[1] / 2 - 0.1, 12), (n, 1)), None, 2.2, 1.9, rng.uniform(0.55, 1, n))
    return out, rng


def _timber(name, seed, many, high, round_):
    rng, out = np.random.default_rng(seed), []
    _sheet(out, name, PANELS[name], -6)
    _blocks(out, name, seed + 1, np.c_[np.full(many, WIDE / 2), (np.arange(many) + 0.5) * high, np.full(many, -5.0)], np.tile((WIDE / 2 + 7, high / 2 - 0.15, 5.0), (many, 1)),
            None, round_, 1.1, rng.uniform(0.15, 0.95, many), 12)
    return out, rng


def beams():
    return _timber("beams", 10, BEAMS, BEAM, 1.6)


def planks():
    return _timber("planks", 12, PLANKS, PLANK, 0.7)


def crown():
    """A broken wall from above: the heads of its two faces, and rubble in mortar between them."""
    rng, out = np.random.default_rng(14), []
    _sheet(out, "core", PANELS["crown"], -7, lambda p: 2.2 * noise(p, 11, 5))
    for k, v in enumerate((8.0, 42.0)):
        cuts = _cuts(rng, 14, 42)
        n = len(cuts) - 1
        _blocks(out, "wall", 15 + k, np.c_[(cuts[:-1] + cuts[1:]) / 2, v + rng.normal(0, 1, n), rng.normal(-9, 1.6, n)], np.c_[np.diff(cuts) / 2 - 0.9, rng.uniform(8, 11.5, n), np.full(n, 9.0)],
                turns(*rng.normal(0, 0.05, (3, n))), 2.5, 2.4, rng.random(n))
    n = 150
    made = Heap()
    size = np.clip(3.0 * (rng.random(n) + 0.02) ** (-1 / 2.6), 3.0, 9)
    parts.rocks(made, "rubble", rng, np.c_[rng.uniform(0, WIDE, n), np.clip(rng.normal(25, 7, n), 9, 41), size * 0.1 - 5.5], size, 4, 0.8, 9)
    corners, faces, tone = made.all()
    for shift in (-WIDE, 0.0, WIDE):
        out.append(("rubble", corners + (shift, 0, 0), faces, tone, corners, None))
    return out, rng


MAKERS = {"slate": slate, "ridge": ridge, "dressed": dressed, "beams": beams, "planks": planks, "crown": crown, "wall": wall, "plaster": plaster}


# taking the pictures ---------------------------------------------------------------------------------------------------------


def take(folder, dry=False):
    import blender_kit as kit
    import void_town as town
    import void_town_looks as looks

    bpy = kit.bpy
    kit.fresh_scene()
    scene = bpy.context.scene

    def place(self, scale=(1, 1, 1)):
        """A formula's place is read from the corner's own number, not from where the corner lies."""
        where, node = self.tree.nodes.new("ShaderNodeAttribute"), self.tree.nodes.new("ShaderNodeMapping")
        where.attribute_name = "where"
        self.put(node.inputs["Vector"], where.outputs["Vector"])
        self.put(node.inputs["Scale"], scale)
        return node.outputs[0]

    before, kit.Nodes.place = kit.Nodes.place, place
    try:
        made = {
            "wall": looks.stone("wall", (0.220, 0.203, 0.180), (0.470, 0.438, 0.385), dirty=0.85, spots=0.7),
            "core": looks.stone("core", (0.075, 0.064, 0.053), (0.135, 0.116, 0.096), grain=1.8, reach=20),
            "rubble": looks.stone("rubble", (0.170, 0.158, 0.142), (0.400, 0.375, 0.335), dirty=0.8),
            "plaster": looks.stone("plaster", (0.330, 0.305, 0.262), (0.480, 0.448, 0.392), dirty=0.95, grain=0.5, spots=0.9),
            "slate": looks.stone("slate", (0.028, 0.030, 0.035), (0.078, 0.082, 0.090), dirt=(0.011, 0.010, 0.009), grain=0.7, spots=0.9, reach=7),
            "beams": looks.wood("beams"), "planks": looks.wood("planks"),
        }
    finally:
        kit.Nodes.place = before

    def shown(material, what):
        """The material gives out one of its own numbers as light: its colour, where its skin looks, its roughness, or how open it lies."""
        tree = material.node_tree
        skin = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
        end = next(n for n in tree.nodes if n.type == "OUTPUT_MATERIAL")
        light = tree.nodes.get("shown") or tree.nodes.new("ShaderNodeEmission")
        light.name = "shown"
        for link in list(light.inputs[0].links):
            tree.links.remove(link)
        if what == "normal":
            bend = tree.nodes.new("ShaderNodeVectorMath")
            bend.operation = "MULTIPLY_ADD"
            bend.inputs[1].default_value = bend.inputs[2].default_value = (0.5, 0.5, 0.5)
            tree.links.new(skin.inputs["Normal"].links[0].from_socket, bend.inputs[0])
            source = bend.outputs[0]
        elif what == "open":
            node = tree.nodes.new("ShaderNodeAmbientOcclusion")
            node.samples = 16
            node.inputs["Distance"].default_value = 14
            source = node.outputs["AO"]
        else:
            socket = skin.inputs["Base Color" if what == "colour" else "Roughness"]
            source = socket.links[0].from_socket if socket.links else None
            if source is None:
                light.inputs[0].default_value = (socket.default_value,) * 3 + (1,)
        if source is not None:
            tree.links.new(source, light.inputs[0])
        tree.links.new(light.outputs[0], end.inputs["Surface"])

    full = {what: np.zeros((POINTS, POINTS, 3), np.float32) for what in ("colour", "normal", "rough", "open")}
    full["normal"][:] = (0.5, 0.5, 1)
    full["rough"][:], full["open"][:] = 0.85, 1
    if not dry:
        kit.use_graphics_card(48)
        scene.cycles.use_denoising = False
    scene.cycles.filter_width = 1.1
    scene.view_settings.view_transform = "Raw"
    scene.render.image_settings.file_format, scene.render.image_settings.color_depth = "OPEN_EXR", "32"
    for number, (name, make) in enumerate(MAKERS.items()):
        panel, things, count = PANELS[name], [], 0
        for look, corners, faces, tone, where, grain in make()[0]:
            thing = town.fast_mesh(f"{name}_{look}", corners, faces, made[look], 48, tone=tone, void=np.zeros(len(corners)))
            layer = thing.data.attributes.new("where", "FLOAT_VECTOR", "POINT")
            layer.data.foreach_set("vector", round_the(where, 1000.0 * number).astype(np.float32).ravel())
            if grain is not None:
                thing.data.attributes.new("grain", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", grain.astype(np.float32).ravel())
            things.append(thing)
            count += 2 * len(faces)
        print(f"PANEL {name}: {count:,} triangles of stones, {panel.wide:.0f} x {panel.high:.0f} cm", flush=True)
        eye = bpy.data.cameras.new("eye")
        eye.type, eye.sensor_fit, eye.ortho_scale = "ORTHO", "HORIZONTAL", panel.wide + 2 * RIM
        eye.clip_start, eye.clip_end = 1, 1000
        over = bpy.data.objects.new("eye", eye)
        over.location = (panel.wide / 2, panel.high / 2, 300)
        scene.collection.objects.link(over)
        scene.camera = over
        wide, high = round((panel.wide + 2 * RIM) * FINE), round((panel.high + 2 * RIM) * FINE)
        scene.render.resolution_x, scene.render.resolution_y, scene.render.resolution_percentage = wide, high, 100
        x, y = round((panel.left - RIM) * FINE), round((panel.low - RIM) * FINE)
        for what in full:
            for look in {t.data.materials[0].name for t in things}:
                shown(bpy.data.materials[look], what)
            if dry:
                continue
            scene.render.filepath = str(folder / f"panel_{name}_{what}.exr")
            bpy.ops.render.render(write_still=True)
            image = bpy.data.images.load(scene.render.filepath)
            got = np.empty(wide * high * 4, np.float32)
            image.pixels.foreach_get(got)
            bpy.data.images.remove(image)
            pathlib.Path(scene.render.filepath).unlink()
            full[what][y : y + high, x : x + wide] = got.reshape(high, wide, 4)[..., :3]
        for thing in things:
            bpy.data.objects.remove(thing)
    if dry:
        return
    way = full["normal"] * 2 - 1
    full["normal"] = way / np.maximum(np.linalg.norm(way, axis=-1, keepdims=True), 1e-6) / 2 + 0.5
    import village_bake as bake

    bake.write(folder / "house_colour.png", full["colour"], colour=True)
    bake.write(folder / "house_normal.png", full["normal"])
    bake.write(folder / "house_orm.png", np.stack((full["open"][..., 0], full["rough"][..., 0], 0 * full["open"][..., 0]), -1))
    for name, p in PANELS.items():
        part = tuple(slice(round(a * FINE), round((a + b) * FINE)) for a, b in ((p.low, p.high), (p.left, p.wide)))
        print(f"TAKEN {name}: colour {full['colour'][part].mean((0, 1)).round(3)}, open {full['open'][part].mean():.2f}, rough {full['rough'][part].mean():.2f}")


if __name__ == "__main__":
    given = sys.argv[sys.argv.index("--") + 1 :]
    target = pathlib.Path(given[0])
    target.mkdir(parents=True, exist_ok=True)
    take(target, "dry" in given[1:])
