"""What the model scripts need from Blender: surfaces out of fields, materials, light, cameras and pictures.

Runs inside Blender 5.3.1 without a window. Lengths are centimetres: one Blender unit is one centimetre.
"""

from __future__ import annotations

import math

import bpy
import numpy as np
import openvdb
from field import noise, ridges, tube_mesh
from mathutils import Matrix, Vector


def fresh_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.scale_length = 0.01
    return scene


def use_graphics_card(samples=48):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    wanted = bpy.context.preferences.addons["cycles"].preferences
    wanted.compute_device_type = "OPTIX"
    wanted.get_devices()
    for device in wanted.devices:
        device.use = device.type == "OPTIX"
    scene.cycles.device = "GPU"
    scene.cycles.samples = samples
    scene.cycles.seed = 1
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 5


def new_mesh(name, corners, faces, smooth=True):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(np.asarray(corners).tolist(), [], [tuple(int(k) for k in f) for f in faces])
    mesh.validate()
    if smooth:
        mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(thing)
    return thing


def quads_of(field):
    """The surface of a field: corner points and four-sided faces turned outward."""
    grid = openvdb.FloatGrid(field.far)
    grid.copyFromArray(field.d.astype(np.float32))
    corners, faces = grid.convertToQuads(0.0)
    corners = corners * field.step + field.low
    a, b, c = (corners[faces[:, k]] for k in range(3))
    middle = corners[faces].mean(1)
    away = np.cross(b - a, c - a)
    if (away * field.slope(middle)).sum() < 0:
        faces = faces[:, ::-1]
    return corners, faces


def unfolded(thing):
    """The skin of a mesh of three-sided faces laid flat in pieces: where each corner of each face lies."""
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=np.radians(66), island_margin=0.002, margin_method="FRACTION", scale_to_bounds=False, correct_aspect=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    mesh = thing.data
    uv = np.empty(len(mesh.loops) * 2, np.float32)
    mesh.uv_layers.active.uv.foreach_get("vector", uv)
    return uv.reshape(-1, 3, 2).astype(float)


def laid(corners, faces, uv, box, fine, size):
    """Every piece of the unfolded skin at its true size, `fine` dots for each centimetre, somewhere in `box` of a picture of `size` dots.

    Pieces may lie on each other: it is the same crust, hide or bone everywhere in the box.
    """
    a, b, c = (corners[faces[:, k]] for k in range(3))
    true = np.linalg.norm(np.cross(b - a, c - a), axis=1)
    p, q = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
    flat = np.abs(p[:, 0] * q[:, 1] - p[:, 1] * q[:, 0])
    uv = uv * np.sqrt(np.median(true[flat > 1e-12] / flat[flat > 1e-12])) * fine / size
    owner = np.arange(len(faces))

    def find(k):
        while owner[k] != k:
            owner[k] = owner[owner[k]]
            k = owner[k]
        return k

    seen = {}
    for f in range(len(faces)):
        for k in range(3):
            n = (k + 1) % 3
            ends = sorted(((int(faces[f, k]), *uv[f, k].round(6)), (int(faces[f, n]), *uv[f, n].round(6))))
            other = seen.setdefault(tuple(ends), f)
            if other != f:
                owner[find(f)] = find(other)
    owner = np.array([find(k) for k in range(len(faces))])
    rng = np.random.default_rng(len(faces))
    x, y, wide, high = box
    edge = 2 / size
    for piece in np.unique(owner):
        mine = uv[owner == piece]
        if np.ptp(mine[..., 1]) > np.ptp(mine[..., 0]):
            mine = np.stack((mine[..., 1], -mine[..., 0]), -1)
        low, across = mine.min((0, 1)), np.ptp(mine.reshape(-1, 2), axis=0)
        room = np.array((wide, high)) - 2 * edge
        shrink = min(1.0, (room / np.maximum(across, 1e-9)).min())
        free = room - across * shrink
        uv[owner == piece] = (mine - low) * shrink + (x + edge, y + edge) + rng.uniform(0, 1, 2) * free
    return uv


def paint(thing, name, values):
    layer = thing.data.attributes.new(name, "FLOAT", "POINT")
    layer.data.foreach_set("value", np.asarray(values, np.float32))


# materials -----------------------------------------------------------------------------------------------------------


class Nodes:
    """A short way to write a material: `n.mix(a, b, t)` and the like return sockets."""

    def __init__(self, name):
        self.material = bpy.data.materials.new(name)
        self.material.use_nodes = True
        self.tree = self.material.node_tree
        self.tree.nodes.clear()
        self.end = self.tree.nodes.new("ShaderNodeOutputMaterial")
        self.skin = self.tree.nodes.new("ShaderNodeBsdfPrincipled")
        self.tree.links.new(self.skin.outputs[0], self.end.inputs["Surface"])

    def put(self, socket, value):
        if isinstance(value, bpy.types.NodeSocket):
            self.tree.links.new(value, socket)
        elif value is not None:
            if hasattr(socket.default_value, "__len__") and not hasattr(value, "__len__"):
                value = (value,) * len(socket.default_value)
            if hasattr(value, "__len__") and len(value) == 3 and len(socket.default_value) == 4:
                value = (*value, 1.0)
            socket.default_value = value

    def set(self, **inputs):
        for name, value in inputs.items():
            self.put(self.skin.inputs[name.replace("_", " ")], value)

    def math(self, kind, a, b=None, clamp=False):
        node = self.tree.nodes.new("ShaderNodeMath")
        node.operation, node.use_clamp = kind, clamp
        self.put(node.inputs[0], a)
        self.put(node.inputs[1], b)
        return node.outputs[0]

    def fit(self, value, low, high, to_low=0.0, to_high=1.0):
        node = self.tree.nodes.new("ShaderNodeMapRange")
        node.interpolation_type = "SMOOTHSTEP"
        for k, v in enumerate((value, low, high, to_low, to_high)):
            self.put(node.inputs[k], v)
        return node.outputs[0]

    def mix(self, a, b, share):
        node = self.tree.nodes.new("ShaderNodeMix")
        node.data_type = "RGBA"
        self.put(node.inputs[0], share)
        self.put(node.inputs[6], a)
        self.put(node.inputs[7], b)
        return node.outputs[2]

    def layer(self, name):
        node = self.tree.nodes.new("ShaderNodeAttribute")
        node.attribute_name = name
        return node.outputs["Fac"]

    def place(self, scale=(1, 1, 1)):
        where = self.tree.nodes.new("ShaderNodeTexCoord").outputs["Object"]
        node = self.tree.nodes.new("ShaderNodeMapping")
        self.put(node.inputs["Vector"], where)
        self.put(node.inputs["Scale"], scale)
        return node.outputs[0]

    def noise(self, size, detail=5, rough=0.6, stretch=(1, 1, 1), twist=0.0):
        node = self.tree.nodes.new("ShaderNodeTexNoise")
        self.put(node.inputs["Vector"], self.place(stretch))
        self.put(node.inputs["Scale"], 1.0 / size)
        self.put(node.inputs["Detail"], detail)
        self.put(node.inputs["Roughness"], rough)
        self.put(node.inputs["Distortion"], twist)
        return node.outputs[0]

    def cells(self, size, feature="DISTANCE_TO_EDGE", stretch=(1, 1, 1)):
        node = self.tree.nodes.new("ShaderNodeTexVoronoi")
        node.feature = feature
        self.put(node.inputs["Vector"], self.place(stretch))
        self.put(node.inputs["Scale"], 1.0 / size)
        return node.outputs["Distance"]

    def bump(self, height, depth, before=None):
        node = self.tree.nodes.new("ShaderNodeBump")
        self.put(node.inputs["Height"], height)
        self.put(node.inputs["Distance"], depth)
        self.put(node.inputs["Strength"], 1.0)
        if before is not None:
            self.put(node.inputs["Normal"], before)
        return node.outputs[0]


def plain(name, colour, rough=0.7, metal=0.0):
    n = Nodes(name)
    n.set(Base_Color=colour, Roughness=rough, Metallic=metal)
    return n.material


# light, cameras, pictures --------------------------------------------------------------------------------------------


def lamp(place, at, size, watts, colour=(1, 1, 1)):
    data = bpy.data.lights.new("lamp", "AREA")
    data.size, data.energy, data.color = size, watts * 1e4, colour
    thing = bpy.data.objects.new("lamp", data)
    thing.location = place
    thing.rotation_euler = (Vector(at) - Vector(place)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(thing)
    return thing


def background(colour, strength):
    world = bpy.data.worlds.new("world")
    world.use_nodes = True
    node = world.node_tree.nodes["Background"]
    node.inputs[0].default_value = (*colour, 1)
    node.inputs[1].default_value = strength
    bpy.context.scene.world = world


def camera(place, at, wide_degrees=90.0):
    data = bpy.data.cameras.new("camera")
    data.sensor_fit = "HORIZONTAL"
    data.angle = math.radians(wide_degrees)
    data.clip_start, data.clip_end = 5, 20000
    thing = bpy.data.objects.new("camera", data)
    thing.location = place
    thing.rotation_euler = (Vector(at) - Vector(place)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(thing)
    bpy.context.scene.camera = thing
    return thing


def game_camera(distance, at=(0, 0, 90)):
    """The game's own: sixty degrees down, 90 degrees wide (`CataclysmPlayerCharacter.cpp`)."""
    back = Vector((0, -math.cos(math.radians(60)), math.sin(math.radians(60)))) * distance
    return camera(Vector(at) + back, at)


def picture(path, size, part=None, look="AgX - Medium High Contrast"):
    """Render; `part` is a piece of the screen as left, bottom, right, top between 0 and 1."""
    scene = bpy.context.scene
    render = scene.render
    render.resolution_x, render.resolution_y, render.resolution_percentage = *size, 100
    render.use_border = render.use_crop_to_border = part is not None
    if part:
        render.border_min_x, render.border_min_y, render.border_max_x, render.border_max_y = part
    render.image_settings.file_format = "PNG"
    render.filepath = str(path)
    scene.view_settings.look = look if scene.view_settings.view_transform == "AgX" or not look.startswith("AgX") else "None"      # an AgX look belongs to the AgX view alone
    bpy.ops.render.render(write_still=True)


def void_light():
    """A floor and light like the Void's in the game: plain dark grey, even light from above."""
    floor = new_mesh("floor", [(-3000, -3000, 0), (3000, -3000, 0), (3000, 3000, 0), (-3000, 3000, 0)], [(0, 1, 2, 3)], False)
    floor.data.materials.append(plain("floor", (0.036, 0.033, 0.034), 0.85))
    lamp((-260, -160, 620), (0, 0, 40), 260, 300, (1.0, 0.95, 0.9))
    lamp((330, 380, 420), (0, 0, 60), 200, 160, (0.72, 0.74, 1.0))
    background((0.45, 0.45, 0.52), 0.22)


def person(height=180.0, place=(0, 0, 0), colour=(0.23, 0.2, 0.17)):
    """A plain figure of the player's size, for comparison."""
    k = height / 180.0
    parts = [((-9, 0, 90), (-11, 0, 8), 8, 5), ((9, 0, 90), (11, 0, 8), 8, 5), ((0, 0, 95), (0, 0, 140), 14, 17),
             ((-20, 0, 142), (-28, 0, 85), 6, 4), ((20, 0, 142), (28, 0, 85), 6, 4), ((0, 0, 160), (0, 0, 170), 10, 10)]
    material = plain("person", colour, 0.8)
    made = []
    for a, b, ra, rb in parts:
        t = np.linspace(0, 1, 8)[:, None]
        corners, faces, _ = tube_mesh((np.array(a) * (1 - t) + np.array(b) * t) * k, np.linspace(ra, rb, 8) * k, 16)
        thing = new_mesh("person", corners, faces)
        thing.data.materials.append(material)
        thing.location = place
        made.append(thing)
    return made


__all__ = ["Matrix", "Nodes", "background", "camera", "fresh_scene", "game_camera", "lamp", "new_mesh", "noise", "paint",
           "person", "picture", "plain", "quads_of", "ridges", "tube_mesh", "use_graphics_card"]
