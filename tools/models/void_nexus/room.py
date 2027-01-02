"""The dungeon's light in Blender, for every sheet: a copy of dungeon-looks' room. Bodies stay in centimetres and are scaled when they stand in it."""
import sys
import os, pathlib
sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent), str(pathlib.Path(__file__).resolve().parents[1])]
import blender_kit as kit, numpy as np
from mathutils import Matrix, Vector
bpy = kit.bpy


def enter(samples=96, wall=True):
    bpy.ops.wm.open_mainfile(filepath=os.environ.get("CATACLYSM_NEXUS_WORK", "C:/vn1_shots") + "/work/blender_room.blend", load_ui=False, use_scripts=False)
    for o in list(bpy.data.objects):
        if o.name.startswith("Grey ball") or (not wall and o.name.startswith("Wall")): bpy.data.objects.remove(o)
    floor = max((o for o in bpy.data.objects if o.type == "MESH"), key=lambda o: o.dimensions.x * o.dimensions.y if o.dimensions.x < 30 else 0); wide, deep = floor.dimensions.x, floor.dimensions.y; mid = floor.matrix_world @ (sum((Vector(c) for c in floor.bound_box), Vector()) / 8)
    for i in (-1, 0, 1):
        for k in (-1, 0, 1):                                              # the same stones all round, each piece mirrored so that the seams fit
            if (i, k) == (0, 0): continue
            t = floor.copy(); t.name = f"Floor {i} {k}"; bpy.context.scene.collection.objects.link(t); a, b = (-1 if i else 1), (-1 if k else 1); t.matrix_world = Matrix.Translation(Vector((mid.x + i * wide, mid.y + k * deep, 0))) @ Matrix.Diagonal((a, b, 1, 1)) @ Matrix.Translation(Vector((-mid.x, -mid.y, 0))) @ floor.matrix_world
    print("OM1 floor", floor.name, round(wide, 2), round(deep, 2), tuple(round(q, 2) for q in mid), flush=True)
    enter.own = set(bpy.data.objects); enter.view = (bpy.context.scene.view_settings.view_transform, bpy.context.scene.view_settings.look, bpy.context.scene.view_settings.exposure); kit.use_graphics_card(samples); s = bpy.context.scene; s.view_settings.view_transform, s.view_settings.look, s.view_settings.exposure = enter.view; print("OM1 room", enter.view, [(o.name, tuple(round(q, 1) for q in o.dimensions)) for o in enter.own if o.type == "MESH"], flush=True)


def stand(turn=0.0, at=(0, 0, 0)):
    """Everything that was added since: scale it to metres, turned by `turn` degrees round nought, moved to `at` (centimetres). May be called again for another picture."""
    m = Matrix.Translation(Vector(at) * .01) @ Matrix.Rotation(np.radians(turn), 4, "Z") @ Matrix.Scale(.01, 4); bpy.context.view_layer.update()
    for o in bpy.data.objects:
        if o in enter.own or o.type not in ("MESH", "LIGHT", "ARMATURE", "CURVE") or o.parent is not None: continue
        if "first" not in o: o["first"] = [q for row in o.matrix_world for q in row]
        for slot in o.material_slots:                                 # Blender measures the depth of a bump in metres of the world, our materials name it in centimetres
            if slot.material and slot.material.use_nodes and "in_metres" not in slot.material:
                slot.material["in_metres"] = 1
                for node in slot.material.node_tree.nodes:
                    if node.type == "BUMP": node.inputs["Distance"].default_value *= .01
        a = list(o["first"]); o.matrix_world = m @ Matrix([a[k:k + 4] for k in range(0, 16, 4)])
    stand.m = m


def shot(path, size, place=None, at=None, wide=50.0, high=None):
    """`place` and `at` in the body's own centimetres; without them the game's camera, `high` times as far away."""
    s = bpy.context.scene; data = bpy.data.cameras.new("shot"); cam = bpy.data.objects.new("shot", data); s.collection.objects.link(cam); game = bpy.data.objects["Game camera"]; data.clip_end = 500
    if place is None: cam.matrix_world = game.matrix_world.copy(); cam.location = Vector(game.location) * (high or 1) + Vector(at or (0, 0, 0)) * .01; data.lens, data.sensor_width, data.sensor_fit = game.data.lens, game.data.sensor_width, game.data.sensor_fit
    else: a, b = stand.m @ Vector(place), stand.m @ Vector(at); cam.location = a; cam.rotation_euler = (b - a).to_track_quat("-Z", "Y").to_euler(); data.sensor_fit = "HORIZONTAL"; data.angle = np.radians(wide)
    s.camera = cam; s.render.resolution_x, s.render.resolution_y = size; s.render.resolution_percentage = 100; s.render.filepath = path; bpy.ops.render.render(write_still=True); print("OM1 written", path, flush=True)
