"""Shared parts of the simulated effect pictures: scene, camera, lights from four sides, gas box, thrown blobs, rendering.

Runs INSIDE Blender 5.3 (headless), from `tools/models/effect_sequences.py`. It began as the trial of 2026-12-30
(`C:/fx1_shots/kit_trial/scripts/gas_kit.py`), which lit the gas by one sun; here it is lit from four sides.

UNITS: one Blender unit is one metre. Screen right is +X, screen up is +Y, away from the floor is +Z.

HOW TWO PICTURES CARRY SIX THINGS. A sprite's picture may be turned and mirrored, so the sun is not painted in from
one side. The lights are pure colours and the gas (or the stone) is white, and light of one colour never turns into
another in a white thing. So two renders of one frame give, each already multiplied by the coverage:
    SIDES:  R = lit from the picture's right     G = lit from above in the picture     B = lit from its left
    REST:   R = lit from below in the picture    G = lit by the open sky               B = heat (fire glows blue)
and the coverage is the alpha of both. "From a side" is a sun that stands in the picture's own plane at that side and
leans `TOWARD_CAMERA` out of it, which is where the dungeon's sun stands when the camera looks 60 degrees down. The
game weighs the four by where its sun stands in the turned picture (`tools/generate_lit_effect_materials.py`).
"""
import json
import math
import os
import random
import sys
import time

import bpy
from mathutils import Vector

# The game's camera looks 60 degrees down, so it leans 30 degrees away from looking straight down.
CAMERA_LEAN = math.radians(90 - 60)
#: How far a side light leans out of the picture's plane toward the camera. The dungeon's sun (45 degrees above the floor, 30 degrees left of
#: straight up the screen, `tools/dungeon_light.py`) stands 17.8 degrees out of the plane of a camera that looks 60 degrees down.
#: How high the dungeon's sun stands (`tools/dungeon_light.py`, SUN_PITCH).
SUN_HIGH = math.radians(45.0)
TOWARD_CAMERA = math.radians(17.8)
#: The four sides in the order they are stored, as (to the right, up) in the picture.
SIDES = {"right": (1, 0), "up": (0, 1), "left": (-1, 0), "down": (0, -1)}
#: Which light shines in which colour in each of the two renders.
PASSES = {"sides": {"right": (1, 0, 0), "up": (0, 1, 0), "left": (0, 0, 1)}, "rest": {"down": (1, 0, 0), "sky": (0, 1, 0)}}


def settings(defaults: dict) -> dict:
    """The defaults of a script, changed by `-- name=value ...` on the command line."""
    known = dict(defaults)
    for word in sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []:
        name, value = word.split("=", 1)
        if name not in known:
            raise SystemExit(f"unknown setting {name}; known: {', '.join(known)}")
        try:
            known[name] = json.loads(value)
        except ValueError:
            known[name] = value
    return known


def fresh_scene(frames: int, fps: int):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.fps, scene.frame_start, scene.frame_end = fps, 1, frames
    return scene


def key(owner, path: str, pairs, interpolation="LINEAR"):
    """Sets one value at several frames. Blender 5 keeps the curves in layers and strips, hence the walk at the end."""
    for frame, value in pairs:
        setattr(owner, path, value)
        owner.keyframe_insert(path, frame=frame)
    tree = owner.id_data.animation_data.action
    for layer in tree.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                for curve in bag.fcurves:
                    if curve.data_path.endswith(path):
                        for point in curve.keyframe_points:
                            point.interpolation = interpolation


def thrown_blobs(name: str, blobs: list, moves_until: int, curve: list):
    """One mesh of many small balls that fly outward; the gas takes their speed over.

    `blobs`: (start, end, radius at the start, radius at the end) of each ball. A shape key moves all of them at once.
    `curve`: (frame, share of the way) - a fast start and a slow end, because dust is braked by the air at once."""
    import bmesh
    mesh, start, end = bpy.data.meshes.new(name), [], []
    ball = bmesh.new()
    bmesh.ops.create_icosphere(ball, subdivisions=1, radius=1.0)
    ball.verts.ensure_lookup_table()
    corners = [v.co.copy() for v in ball.verts]
    sides = [[v.index for v in f.verts] for f in ball.faces]
    ball.free()
    faces = []
    for a, b, ra, rb in blobs:
        first = len(start)
        start += [Vector(a) + c * ra for c in corners]
        end += [Vector(b) + c * rb for c in corners]
        faces += [[first + i for i in side] for side in sides]
    mesh.from_pydata([tuple(v) for v in start], [], faces)
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(thing)
    thing.shape_key_add(name="start")
    there = thing.shape_key_add(name="end")
    for point, where in zip(there.data, end, strict=True):
        point.co = where
    key(there, "value", curve)
    thing.hide_render = True
    return thing


def gas_from(thing, kind: str, until: int, **values):
    """Makes the object a source of gas (SMOKE, FIRE or BOTH) up to and with frame `until`."""
    flow = thing.modifiers.new("Fluid", "FLUID")
    flow.fluid_type = "FLOW"
    flow = flow.flow_settings
    flow.flow_type, flow.flow_behavior = kind, "INFLOW"
    flow.use_initial_velocity = True
    for name, value in values.items():
        setattr(flow, name, value)
    key(flow, "use_inflow", [(1, True), (until, True), (until + 1, False)], "CONSTANT")
    return flow


def gas_box(size, cache: str, frames: int, cells: int, noise: int, floor: bool = True, **values):
    """The box in which the gas is simulated. Its bottom is the floor, or open like the other sides; it stands on z = 0."""
    bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, size[2] / 2))
    box = bpy.context.object
    box.name, box.scale = "GasBox", size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    fluid = box.modifiers.new("Fluid", "FLUID")
    fluid.fluid_type = "DOMAIN"
    gas = fluid.domain_settings
    gas.domain_type = "GAS"
    gas.resolution_max = cells
    gas.use_collision_border_bottom = floor
    for side in ("top", "front", "back", "left", "right"):
        setattr(gas, f"use_collision_border_{side}", False)
    gas.cache_directory = cache
    gas.cache_type = "ALL"
    gas.cache_data_format = "OPENVDB"
    gas.cache_frame_start, gas.cache_frame_end = 1, frames
    gas.use_noise = noise > 1
    if noise > 1:
        gas.noise_scale = noise
    for name, value in values.items():
        setattr(gas, name, value)
    return box, gas


def bake(box, kind="bake_all") -> float:
    """Simulates every frame and returns the seconds it took. In a headless Blender the call returns when it is done."""
    began = time.monotonic()
    bpy.context.view_layer.objects.active = box
    box.select_set(True)
    print("bake:", getattr(bpy.ops.fluid, kind)())
    seconds = time.monotonic() - began
    # Whether a box is baked is noted in the scene and not in the cache folder, so the scene is kept beside the cache:
    # with it the same gas can be drawn again with another material (`bake=false`) without simulating it again.
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(box.modifiers["Fluid"].domain_settings.cache_directory, "baked.blend"))
    return seconds


def reopen(cache: str):
    """The box of an earlier run with its gas."""
    bpy.ops.wm.open_mainfile(filepath=os.path.join(cache, "baked.blend"))
    box = bpy.data.objects["GasBox"]
    return box, box.modifiers["Fluid"].domain_settings


def camera(width: float, look_at, above: bool = False):
    """The game's camera, without perspective: a sprite is used anywhere on the screen. `above`: from straight over it, for a picture whose sprite
    lies on the floor and is leaned over by the game's own camera."""
    scene = bpy.context.scene
    eye = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
    scene.collection.objects.link(eye)
    eye.data.type, eye.data.ortho_scale = "ORTHO", width
    eye.rotation_euler = (0.0 if above else CAMERA_LEAN, 0, 0)
    eye.location = Vector(look_at) + eye.rotation_euler.to_matrix() @ Vector((0, 0, 10))
    eye.data.clip_end = 30
    scene.camera = eye
    return eye


def lights(sun: float = 10.0, sky: float = 1.0, floor: bool = True, lies: bool = False):
    """Four suns at the picture's sides and the open sky, all dark until `light_pass` gives some of them a colour.

    A sun of strength 3 (about pi) shows a white SHEET that faces it as 1.0. Gas throws light to all sides and not only back,
    so thick gas needs about three times as much to reach 1.0 where it is brightest. THE SKY IS ABOVE ONLY: the lower half
    of the world is black, so the unseen floor need not hold the sky's light off, and it does not hold a side light off
    either, which may stand below it when the picture is turned.

    `lies`: the picture is for a sprite that LIES ON THE FLOOR and is turned there, about the upright and not about the
    camera's line of sight. Its four suns stand round it at the height of the dungeon's sun: to the right, behind it (the
    picture's top), to the left and before it."""
    scene = bpy.context.scene
    turn = scene.camera.rotation_euler.to_matrix()
    for name, (right, up) in SIDES.items():
        lamp = bpy.data.lights.new(name, "SUN")
        lamp.energy, lamp.angle = 0.0, math.radians(3)
        lamp["strength"] = sun
        light = bpy.data.objects.new(name, lamp)
        from_there = turn @ Vector((right * math.cos(TOWARD_CAMERA), up * math.cos(TOWARD_CAMERA), math.sin(TOWARD_CAMERA)))
        if lies:
            from_there = Vector((right * math.cos(SUN_HIGH), up * math.cos(SUN_HIGH), math.sin(SUN_HIGH)))
        light.rotation_euler = from_there.to_track_quat("Z", "Y").to_euler()
        scene.collection.objects.link(light)
    world = bpy.data.worlds.new("Sky")
    scene.world = world
    world["strength"] = sky
    tree = world.node_tree
    way, apart, above, colour = (tree.nodes.new(kind) for kind in ("ShaderNodeTexCoord", "ShaderNodeSeparateXYZ", "ShaderNodeMath", "ShaderNodeMixRGB"))
    above.operation = "GREATER_THAN"
    above.inputs[1].default_value = 0.0
    colour.name = "SkyColour"
    colour.inputs[1].default_value, colour.inputs[2].default_value = (0, 0, 0, 1), (0, 0, 0, 1)
    tree.links.new(way.outputs["Generated"], apart.inputs[0])
    tree.links.new(apart.outputs["Z"], above.inputs[0])
    tree.links.new(above.outputs[0], colour.inputs[0])
    tree.links.new(colour.outputs[0], tree.nodes["Background"].inputs["Color"])
    tree.nodes["Background"].inputs["Strength"].default_value = sky
    if floor:
        # The floor throws a little light back up, but is not in the picture itself and holds no light off.
        bpy.ops.mesh.primitive_plane_add(size=30, location=(0, 0, -0.01))
        ground = bpy.context.object
        ground.name = "UnseenFloor"
        grey = bpy.data.materials.new("Floor")
        grey.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.2, 0.2, 0.2, 1)
        ground.data.materials.append(grey)
        ground.visible_camera = ground.visible_shadow = False


def light_pass(which: str):
    """Lights the lamps of one render (`PASSES`) in their colours and puts the others out."""
    colours = PASSES[which]
    for name in SIDES:
        lamp = bpy.data.lights[name]
        lamp.energy = lamp["strength"] if name in colours else 0.0
        lamp.color = colours.get(name, (0, 0, 0))
    world = bpy.context.scene.world
    world.node_tree.nodes["SkyColour"].inputs[2].default_value = (*colours.get("sky", (0, 0, 0)), 1)


class Volume:
    """A volume material written as sums: scatter, absorb and glow, each a number per cell of the gas."""

    def __init__(self, name: str):
        self.material = bpy.data.materials.new(name)
        self.tree = self.material.node_tree
        self.tree.nodes.clear()
        self.out = self.tree.nodes.new("ShaderNodeOutputMaterial")
        self.gas = self.tree.nodes.new("ShaderNodeVolumeCoefficients")
        self.tree.links.new(self.gas.outputs["Volume"], self.out.inputs["Volume"])

    def grid(self, name: str, output="Fac"):
        node = self.tree.nodes.new("ShaderNodeAttribute")
        node.attribute_name = name
        return node.outputs[output]

    def number(self, value: float, keys=None):
        node = self.tree.nodes.new("ShaderNodeValue")
        node.outputs[0].default_value = value
        if keys:
            key(node.outputs[0], "default_value", keys)
        return node.outputs[0]

    def math(self, what: str, *values):
        node = self.tree.nodes.new("ShaderNodeMath")
        node.operation = what
        for place, value in zip(node.inputs, values, strict=False):
            if isinstance(value, (int, float)):
                place.default_value = value
            else:
                self.tree.links.new(value, place)
        return node.outputs[0]

    def vector(self, *three):
        node = self.tree.nodes.new("ShaderNodeCombineXYZ")
        for place, value in zip(node.inputs, three, strict=True):
            if isinstance(value, (int, float)):
                place.default_value = value
            else:
                self.tree.links.new(value, place)
        return node.outputs[0]

    def along(self, vector, direction):
        node = self.tree.nodes.new("ShaderNodeVectorMath")
        node.operation = "DOT_PRODUCT"
        self.tree.links.new(vector, node.inputs[0])
        node.inputs[1].default_value = direction
        return node.outputs["Value"]

    def set(self, scatter=None, absorb=None, glow=None):
        for name, value in (("Scatter Coefficients", scatter), ("Absorption Coefficients", absorb), ("Emission Coefficients", glow)):
            if value is None:
                self.gas.inputs[name].default_value = (0, 0, 0)
            else:
                self.tree.links.new(value, self.gas.inputs[name])


def movement_material(coverage_of):
    """Shows how fast the gas moves on the SCREEN: R = to the right, G = up, 0.5 = still; multiplied by the coverage.

    Cycles has a pass of its own for movement ("Vector"), but only for surfaces. The gas file however holds its speed in
    each cell, so the gas is made to shine with that speed. `coverage_of(volume)` returns how dense the cell is, the same
    as in the material that is seen, so that the front of the cloud counts and not what is hidden behind it."""
    v = Volume("Movement")
    dense = coverage_of(v)
    speed = v.grid("velocity", "Vector")
    up = (0, math.cos(CAMERA_LEAN), math.sin(CAMERA_LEAN))   # the screen's up, seen in the world
    shine = [v.math("MULTIPLY", dense, v.math("MAXIMUM", 0, v.math("MULTIPLY_ADD", v.along(speed, way), MOVEMENT_SCALE, 0.5)))
             for way in ((1, 0, 0), up)]
    v.set(absorb=v.vector(dense, dense, dense), glow=v.vector(*shine, 0))
    return v.material


def coverage_material(coverage_of):
    """Gas that shines as much as it hides, with every light off: the picture is then how much of what lies behind is covered.

    CYCLES NEVER DENOISES THE ALPHA OF GAS (the Blender trial of 2026-12-30), and a coverage that is noisy makes every light noisy that is
    taken out of it. This is a colour like any other, and the denoiser cleans it."""
    v = Volume("Coverage")
    dense = coverage_of(v)
    v.set(absorb=v.vector(dense, dense, dense), glow=v.vector(dense, dense, dense))
    return v.material


MOVEMENT_SCALE = 0.05   # so that a speed of 10 fills the range 0..1; the picture is half float and may go beyond it


def render(box, material, folder: str, size: int, samples: int, bounces: int, step=1, denoise=True, first=None, last=None, blur=0.0) -> float:
    """Renders every `step`th frame from `first` to `last` as a half float EXR with alpha. Returns the seconds.

    `box` wears `material`; None leaves every material as it is. `blur` is how much of a frame's time the shutter stays open."""
    scene = bpy.context.scene
    if box is not None:
        box.data.materials.clear()
        box.data.materials.append(material)
    scene.render.engine = "CYCLES"
    card = bpy.context.preferences.addons["cycles"].preferences
    card.compute_device_type = "OPTIX"
    card.get_devices()
    for device in card.devices:
        device.use = device.type == "OPTIX"
    c = scene.cycles
    c.device, c.samples, c.seed, c.use_animated_seed = "GPU", samples, 1, True
    c.use_denoising, c.denoising_input_passes = denoise, "RGB"
    c.use_adaptive_sampling = False
    c.max_bounces = c.volume_bounces = bounces   # light that is thrown on inside the gas: without it thick dust is black
    c.sample_clamp_indirect = 0
    scene.render.film_transparent = True
    scene.render.resolution_x = scene.render.resolution_y = size
    scene.render.resolution_percentage = 100
    scene.render.use_persistent_data = True
    picture = scene.render.image_settings
    picture.file_format, picture.color_mode, picture.color_depth, picture.exr_codec = "OPEN_EXR", "RGBA", "16", "ZIP"
    scene.view_settings.view_transform = "Raw"
    os.makedirs(folder, exist_ok=True)
    scene.render.filepath = os.path.join(folder, "f_")
    scene.frame_step = step
    scene.frame_start, scene.frame_end = first or scene.frame_start, last or scene.frame_end
    scene.render.use_motion_blur, scene.render.motion_blur_shutter = blur > 0, max(blur, 0.01)
    began = time.monotonic()
    bpy.ops.render.render(animation=True)
    return time.monotonic() - began


def lights_off():
    for name in SIDES:
        bpy.data.lights[name].energy = 0
    bpy.context.scene.world.node_tree.nodes["SkyColour"].inputs[2].default_value = (0, 0, 0, 1)


def frames_of(folder: str):
    """The rendered pictures of a folder as one array of frames x height x width x 4, top row first."""
    import numpy as np
    import OpenImageIO as oiio
    frames = []
    for name in sorted(f for f in os.listdir(folder) if f.endswith(".exr")):
        picture = oiio.ImageInput.open(os.path.join(folder, name))
        frames.append(np.asarray(picture.read_image(0, 0, 0, 4, "float"))[..., :4])
        picture.close()
    return np.stack(frames)


def folder_size_mb(folder: str) -> float:
    return sum(os.path.getsize(os.path.join(at, f)) for at, _, files in os.walk(folder) for f in files) / 1e6


def report(folder: str, name: str, values: dict, **measured):
    with open(os.path.join(folder, f"{name}.json"), "w", encoding="utf-8") as out:
        json.dump({"settings": values, "measured": measured}, out, indent=1)
    print("MEASURED", name, json.dumps(measured))


def rng(seed: int) -> random.Random:
    return random.Random(seed)
