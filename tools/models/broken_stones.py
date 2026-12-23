"""Broken stones that go with the broken ground: six that fly, six pieces of the floor that stand up at a rim, five tall ones for a ridge.

    blender --background --factory-startup --python broken_stones.py -- <folder outside the repository>

Writes each as `<name>.fbx` in centimetres with z up, and ONE set of pictures for all of them:
`stones_N.png`  the normal, Unreal's way round (green turned);
`stones_S.png`  R the stone's own shade, G where the old floor's surface is still on it, B how open to the light, A thin seams that may glow: on the
flying ones and on the lowest 40 cm of the tall ones.
No colour is in them: the game gives the stones the grey of the floor they broke out of.

`flying_1..6`  10 to 40 cm, their middle at nought. `slab_1..6`  0.4 to 1.6 m, lying, the floor's surface on top at nought, their middle
at nought. `tall_1..5`  2 to 4 m, the middle of the foot at nought, and 40 cm of it below the floor.

NOTHING HERE USES AN ART PACK.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import numpy as np  # noqa: E402
import pieces  # noqa: E402
from field import Field, noise, shards  # noqa: E402

bpy = kit.bpy
SIZE = 2048
#: How many faces each may have, and how much larger than its true size it lies in the picture: small ones are seen from just as near.
KINDS = {"flying": (200, 2.6), "slab": (600, 1.3), "tall": (1200, 1.0)}
FLYING = (11.0, 15.0, 20.0, 26.0, 33.0, 40.0)
SLABS = ((42, 34, 9), (60, 38, 10), (78, 62, 12), (100, 58, 13), (128, 92, 15), (158, 104, 17))
#: How high, how wide and how deep, and whether it ends in a point: the others are broken off at a slant.
TALL = ((400, 118, 74, False), (345, 88, 66, True), (300, 128, 62, False), (250, 84, 70, False), (205, 104, 58, False))


class Hull:
    """What is left between flat faces that lean any way. `steps` draws a face in above some height, where a layer of the stone ended."""

    def __init__(self, ways, far, low, high, steps=()):
        ways = np.asarray(ways, float)
        self.ways, self.far = ways / np.linalg.norm(ways, axis=1, keepdims=True), np.asarray(far, float)
        self.low, self.high, self.steps = np.array(low, float), np.array(high, float), steps

    def box(self):
        return self.low, self.high

    def __call__(self, p):
        flat = p @ self.ways.T - self.far
        for face, at, deep, seed in self.steps:
            flat[..., face] += deep * np.clip((p[..., 2] - at - 9 * noise(p.reshape(-1, 3), 40, seed).reshape(p.shape[:-1])) / 1.5, 0, 1)
        return flat.max(-1)


def flying(k):
    rng = np.random.default_rng(100 + k)
    size = FLYING[k] / 2
    stretch = size * np.array((1.0, rng.uniform(0.6, 0.85), rng.uniform(0.45, 0.7)))
    ways = rng.normal(size=(11, 3))
    ways /= np.linalg.norm(ways, axis=1, keepdims=True)
    far = np.linalg.norm(ways * stretch, axis=1) * rng.uniform(0.62, 0.98, 11)
    axes = np.vstack((np.eye(3), -np.eye(3)))
    reach = stretch * 1.05
    return Hull(np.vstack((ways, axes)), np.r_[far, reach, reach], -reach - 1, reach + 1), size / 22


def slab(k):
    rng = np.random.default_rng(200 + k)
    long, wide, thick = SLABS[k]
    count = int(rng.integers(5, 8))
    turn = (np.arange(count) + rng.uniform(-0.32, 0.32, count)) / count * 2 * np.pi
    flat = np.stack((np.cos(turn), np.sin(turn), rng.uniform(-0.45, 0.45, count)), 1)
    flat /= np.linalg.norm(flat, axis=1, keepdims=True)
    far = np.hypot(flat[:, 0] * long / 2, flat[:, 1] * wide / 2) * rng.uniform(0.78, 1.0, count)
    # ITS UNDER SIDE is a break of two or three faces, thinner toward one end; its top is the floor.
    under = [(rng.uniform(-0.16, 0.16), rng.uniform(-0.16, 0.16), -1) for _ in range(3)]
    # FIVE SIDES CAN MEET FAR OUT, so its box is as wide as it is long.
    reach = np.array((long * 0.66, long * 0.66, thick + 14))
    return Hull(np.vstack((flat, [(0, 0, 1)], under)), np.r_[far, 0, thick * rng.uniform(0.75, 1.0, 3)], -reach, (reach[0], reach[1], 3)), min(thick / 24, 0.75)


def tall(k):
    rng = np.random.default_rng(300 + k)
    high, wide, deep, point = TALL[k]
    count = int(rng.integers(5, 8))
    turn = (np.arange(count) + rng.uniform(-0.3, 0.3, count)) / count * 2 * np.pi
    lean = np.radians(rng.uniform(-3, 9, count))
    ways = np.stack((np.cos(turn) * np.cos(lean), np.sin(turn) * np.cos(lean), np.sin(lean)), 1)
    far = np.hypot(np.cos(turn) * wide / 2, np.sin(turn) * deep / 2) * rng.uniform(0.85, 1.05, count) + np.sin(lean) * high * 0.25
    way = rng.uniform(0, 2 * np.pi)
    tops = []
    for part in range(3 if point else 2):
        slant = np.radians(rng.uniform(52, 66) if point else (rng.uniform(28, 44), rng.uniform(8, 18))[part])
        a = way + part * (2.1 if point else 2.6)
        top = np.array((np.sin(slant) * np.cos(a), np.sin(slant) * np.sin(a), np.cos(slant)))
        reach = 0.18 * wide if point else (0.0, 0.25 * wide)[part]
        tops.append((top, top[2] * (high - (0 if point else (0.08, 0.0)[part] * high)) + (0 if point else reach * np.sin(slant))))
    steps = [(int(rng.integers(count)), rng.uniform(0.15, 0.8) * high, rng.uniform(4, 13), 310 + k * 9 + n) for n in range(5)]
    box = np.array((wide * 0.85, deep * 0.95))
    return Hull(np.vstack((ways, [t for t, _ in tops], [(0, 0, -1)])), np.r_[far, [d for _, d in tops], 40], (*-box, -44), (*box, high + 14), steps), 1.0


SHAPES = {"flying": flying, "slab": slab, "tall": tall}
NAMES = [f"{kind}_{k + 1}" for kind, all_ in (("flying", FLYING), ("slab", SLABS), ("tall", TALL)) for k in range(len(all_))]


def shape_of(name):
    kind, number = name.split("_")
    return kind, *SHAPES[kind](int(number) - 1)


def fine_stone(name):
    """The stone with every chip: flat broken faces in two sizes, layers that run across, cracks between some of the large ones."""
    kind, hull, scale = shape_of(name)
    seed = NAMES.index(name) * 13 + 5
    low, high = hull.box()
    f = Field(low - 3, high + 3, max(1.7 * scale, 0.3))
    f.add(hull, 0.3)
    corners, faces = kit.quads_of(f)
    away = f.slope(corners)
    old = np.clip((away[:, 2] - 0.9) / 0.06, 0, 1) * (corners[:, 2] > -1.5) if kind == "slab" else np.zeros(len(corners))
    # THE FLOOR'S SURFACE IS CHIPPED AWAY along its border.
    if kind == "slab":
        border = np.sort(hull.far - corners @ hull.ways.T, axis=1)[:, 1]
        old = old * np.clip((border - 1.0 - 3.5 * np.clip(noise(corners, 9, seed) + 0.25, 0, 1)) / 0.8, 0, 1)
    bent = corners + scale * 3 * np.stack([noise(corners, 24 * scale, seed + n) for n in (1, 2, 3)], 1)
    # A FLYING ONE is one broken piece and not several: only small chips are off it.
    whole = kind != "flying"
    large, from_crack = shards(bent, (36 if whole else 15) * scale, seed)
    small, from_edge = shards(bent, (12 if whole else 6) * scale, seed + 1)
    tiny, _ = shards(corners, 4.5 * scale, seed + 2)
    broken = np.clip(noise(corners, 26 * scale, seed + 4) * 3 + 0.5, 0, 1)
    cracks = np.clip(1.5 - from_crack / (0.9 * scale), 0, 1) * np.clip(noise(corners, 42 * scale, seed + 5) * 4 + 0.5, 0, 1)
    # LAYERS: the stone broke along them, so its sides step in and out; they lean a little.
    across = corners @ np.array((0.13, 0.08, 1.0)) + scale * 5 * noise(corners, 55 * scale, seed + 6)
    thick = 15 * scale * (1 + 0.4 * noise(corners * (0.05, 0.05, 1), 60 * scale, seed + 7))
    layer = np.abs((across / thick) % 1.0 - 0.5) * 2
    side = np.clip(1.25 - np.abs(away[:, 2]) * 1.4, 0, 1)
    ledge = side * np.clip(noise(corners, 48 * scale, seed + 8) * 3 + 0.4, 0, 1)
    lift = scale * ((4.2 if whole else 0.6) * large + (2.2 if whole else 1.1) * small * broken + 0.7 * tiny + 0.35 * noise(corners, 2.4 * scale, seed + 9) - (3.2 if whole else 0.7) * cracks
                    - 1.9 * ledge * np.clip((layer - 0.78) / 0.15, 0, 1) + 1.3 * ledge * np.where((across / thick) % 2 < 1, 1, -1))
    lift = lift * (1 - old) + old * (0.12 * noise(corners, 3, seed + 10) - 0.8 * np.clip(noise(corners, 12, seed + 11) - 0.35, 0, 1) - 1.2 * cracks)
    # ITS CORNERS ARE KNOCKED OFF in flat bits, each to its own depth, or a face would end in one straight line from foot to top.
    nearest = np.sort(corners @ hull.ways.T - hull.far, axis=1)
    bit, _ = shards(bent, 17 * scale, seed + 13)
    wide_bit = (9 if whole else 4) * scale * np.clip(0.55 + 0.9 * bit, 0, 1.4)
    lift -= 0.62 * np.clip(wide_bit - (nearest[:, -1] - nearest[:, -2]), 0, None) * (1 - old)
    shade = f.shade(corners, away, (2 * scale + 1, 5 * scale + 1, 11 * scale + 1))
    corners = corners + away * lift[:, None]
    edge = np.clip(1 - from_crack / (1.4 * scale), 0, 1) * (1 - cracks) + 0.6 * np.clip(1 - from_edge / (0.7 * scale), 0, 1) * broken
    seam = np.clip(1.2 - from_crack / (0.5 * scale), 0, 1) * np.clip(noise(corners, 20 * scale, seed + 12) * 5 + 0.5, 0, 1)
    seam = seam * (0 if kind == "slab" else np.clip((42 - corners[:, 2]) / 12, 0, 1) if kind == "tall" else 1)
    layers = {"open": np.clip(shade - 0.6 * cracks, 0, 1), "old": old, "crack": cracks, "seam": seam, "edge": edge * (1 - old), "tone": 0.5 + 0.35 * large + 0.15 * small,
              "layer": side * (0.5 + 0.5 * np.sin(across / thick * np.pi * 2.0))}
    return pieces.Fine(corners, faces, layers, "stone"), scale


def stone_material():
    """Not a colour but the numbers the game wants: they are sent out as light, red the shade, green the old floor, blue the seams."""
    n = kit.Nodes("fine_stone")
    open_, old, crack, edge, tone, layer = (n.layer(k) for k in ("open", "old", "crack", "edge", "tone", "layer"))
    seam = n.layer("seam")
    fine, wide = n.noise(2.6, 6, 0.68), n.noise(20, 4, 0.55)
    shade = n.math("ADD", n.fit(wide, 0.3, 0.7, 0.30, 0.48), n.math("MULTIPLY", n.math("SUBTRACT", tone, 0.5), 0.30))
    shade = n.math("SUBTRACT", shade, n.fit(fine, 0.50, 0.74, 0.0, 0.22))
    shade = n.math("ADD", shade, n.math("MULTIPLY", layer, 0.07))
    shade = n.math("ADD", shade, n.math("MULTIPLY", edge, n.fit(fine, 0.32, 0.62, 0.05, 0.34)))
    shade = n.math("ADD", shade, n.math("MULTIPLY", n.fit(open_, 0.90, 1.0), n.fit(fine, 0.40, 0.65, 0.0, 0.12)))
    shade = n.math("MULTIPLY", shade, n.fit(crack, 0.0, 0.8, 1.0, 0.35), True)
    joined = n.tree.nodes.new("ShaderNodeCombineColor")
    for k, value in enumerate((shade, old, seam)):
        n.put(joined.inputs[k], value)
    n.set(Base_Color=(0.5, 0.5, 0.5), Emission_Color=joined.outputs[0], Emission_Strength=1.0)
    n.set(Normal=n.bump(n.noise(1.9, 9, 0.80), 0.5))
    return n.material


def lighter(fine: pieces.Fine, most):
    thing = kit.new_mesh("light", fine.corners, fine.faces)
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = thing
    thing.select_set(True)
    change = thing.modifiers.new("DECIMATE", "DECIMATE")
    change.ratio, change.use_collapse_triangulate = most / (2 * len(fine.faces)), True
    bpy.ops.object.modifier_apply(modifier=change.name)
    thing.data.validate()
    return thing


def unfold(lights, grow):
    """All of them into one picture: together for the unfolding, then each with its own part of it again."""
    for thing, times in zip(lights, grow, strict=True):
        thing.scale = (times,) * 3
    bpy.ops.object.select_all(action="DESELECT")
    for thing in lights:
        thing.select_set(True)
    bpy.context.view_layer.objects.active = lights[0]
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=np.radians(58), island_margin=0.003, margin_method="FRACTION", rotate_method="AXIS_ALIGNED")
    bpy.ops.uv.pack_islands(rotate=True, margin=0.003, margin_method="FRACTION", shape_method="CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")
    for thing, times in zip(lights, grow, strict=True):
        thing.data.transform(kit.Matrix.Scale(1 / times, 4))
        # HARD EDGES where two broken faces meet: a rounded edge is what made the old stones look like clay.
        bpy.context.view_layer.objects.active = thing
        thing.data.set_sharp_from_angle(angle=np.radians(38))


def bake(folder, fines, lights, scales):
    kit.use_graphics_card(16)
    look, target = stone_material(), kit.plain("target", (1, 1, 1))
    node = target.node_tree.nodes.new("ShaderNodeTexImage")
    target.node_tree.nodes.active = node
    pairs = []
    for k, (fine, low) in enumerate(zip(fines, lights, strict=True)):
        place = np.array((700.0 * k, 0, 0))
        high = kit.new_mesh("fine", fine.corners + place, fine.faces)
        for name, values in fine.layers.items():
            kit.paint(high, name, values)
        high.data.materials.append(look)
        low.location = place
        low.data.materials.clear()
        low.data.materials.append(target)
        pairs.append((high, low))
    bpy.context.view_layer.update()
    scene = bpy.context.scene
    data = {}
    for what in ("NORMAL", "EMIT", "AO"):
        image = bpy.data.images.new(what, SIZE, SIZE, float_buffer=True, is_data=True)
        node.image = image
        scene.cycles.samples = {"AO": 64, "NORMAL": 8, "EMIT": 4}[what]
        for (high, low), scale in zip(pairs, scales, strict=True):
            for other in pairs:
                other[1].hide_render = other[1] is not low
            bpy.ops.object.select_all(action="DESELECT")
            high.select_set(True)
            low.select_set(True)
            bpy.context.view_layer.objects.active = low
            bpy.ops.object.bake(type=what, use_selected_to_active=True, cage_extrusion=5 * scale + 0.5, max_ray_distance=12 * scale + 1.2, use_clear=False,
                                margin=12, normal_g="NEG_Y", normal_space="TANGENT")
        flat = np.empty(SIZE * SIZE * 4, np.float32)
        image.pixels.foreach_get(flat)
        data[what] = flat.reshape(SIZE, SIZE, 4)
        print("OM1 baked", what)
    normal, numbers, light = data["NORMAL"], data["EMIT"], data["AO"][..., 0]
    empty = np.abs(normal[..., :3]).sum(-1) < 0.05
    normal[empty] = (0.5, 0.5, 1, 1)
    normal[..., 3] = 1
    packed = np.stack((numbers[..., 0], numbers[..., 1], np.where(empty, 1, light), numbers[..., 2]), -1)
    for name, pixels in (("N", normal), ("S", packed)):
        image = bpy.data.images.new(name, SIZE, SIZE, alpha=True, is_data=True)
        # SO THAT THE THREE OTHER NUMBERS stay as they are where the fourth is nought.
        image.alpha_mode = "CHANNEL_PACKED"
        image.pixels.foreach_set(pixels.ravel())
        image.filepath_raw, image.file_format = str(folder / f"stones_{name}.png"), "PNG"
        image.save()
    for high, low in pairs:
        bpy.data.objects.remove(high)
        low.hide_render, low.location = False, (0, 0, 0)


def show_material(folder, floor=(0.085, 0.083, 0.083)):
    """The pictures as the game would use them: the floor's grey, darker where the stone is broken."""
    n = kit.Nodes("stones")
    made = {}
    for name in "NS":
        node = n.tree.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(folder / f"stones_{name}.png"))
        node.image.colorspace_settings.name, node.image.alpha_mode = "Non-Color", "CHANNEL_PACKED"
        made[name] = node.outputs
    numbers, turn, back = (n.tree.nodes.new(f"ShaderNode{kind}Color") for kind in ("Separate", "Separate", "Combine"))
    n.put(numbers.inputs[0], made["S"][0])
    n.put(turn.inputs[0], made["N"][0])
    n.put(back.inputs[0], turn.outputs[0])
    n.put(back.inputs[1], n.math("SUBTRACT", 1.0, turn.outputs[1]))
    n.put(back.inputs[2], turn.outputs[2])
    normal = n.tree.nodes.new("ShaderNodeNormalMap")
    n.put(normal.inputs["Color"], back.outputs[0])
    stone = n.mix((0.004, 0.004, 0.004), tuple(1.45 * c for c in floor), numbers.outputs[0])
    colour = n.mix(stone, floor, numbers.outputs[1])
    n.set(Base_Color=n.mix((0, 0, 0), colour, n.fit(numbers.outputs[2], 0.0, 0.85, 0.12, 1.0)), Roughness=0.88, Normal=normal.outputs[0])
    return n.material


def main():
    folder = pathlib.Path(sys.argv[-1])
    folder.mkdir(parents=True, exist_ok=True)
    kit.fresh_scene()
    fines, scales = zip(*(fine_stone(name) for name in NAMES), strict=True)
    kinds = [KINDS[name.split("_")[0]] for name in NAMES]
    lights = [lighter(fine, most) for fine, (most, _) in zip(fines, kinds, strict=True)]
    unfold(lights, [grow for _, grow in kinds])
    bake(folder, fines, lights, scales)
    look = show_material(folder)
    for name, thing in zip(NAMES, lights, strict=True):
        thing.name = thing.data.name = name
        thing.data.materials.clear()
        thing.data.materials.append(look)
        bpy.ops.object.select_all(action="DESELECT")
        thing.select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False,
                                 mesh_smooth_type="FACE", axis_forward="-Z", axis_up="Y")
        print("OM1", name, "triangles", len(thing.data.polygons), "size", [round(x) for x in thing.dimensions])
    bpy.ops.wm.save_as_mainfile(filepath=str(folder / "stones.blend"))
    for k, thing in enumerate(lights):
        kind, number = NAMES[k].split("_")
        x = int(number) - 1
        thing.location = {"flying": (x * 55 - 300, -250, 14), "slab": (x * 150 - 420, -90, 20), "tall": (x * 170 - 340, 160, 0)}[kind]
        if kind == "slab":
            thing.rotation_euler = (np.radians(28), np.radians(-8), 0)
    kit.void_light()
    sun = bpy.data.lights.new("sun", "SUN")
    sun.energy, sun.angle = 5.0, 0.03
    lamp = bpy.data.objects.new("sun", sun)
    lamp.rotation_euler = (np.radians(42), 0, np.radians(-50))
    bpy.context.scene.collection.objects.link(lamp)
    kit.use_graphics_card(64)
    kit.person(place=(-430, 60, 0))
    kit.camera((0, -1050, 640), (0, 20, 110), 44)
    kit.picture(folder / "stones_all.png", (1920, 1080))
    kit.camera((-140, -560, 210), (-60, -100, 25), 40)
    kit.picture(folder / "stones_near.png", (1920, 1080))


if __name__ == "__main__":
    main()
