"""The four servants of Death in Blender: their pictures, a look at them in a pose, and one file each with the player's bones.

    blender --background --factory-startup -t 4 --python death_servant_models.py -- pictures <folder> [<part> ...]
    blender --background --factory-startup -t 4 --python death_servant_models.py -- look|export <folder> <the Mannequin's .fbx> [<servant> ...]

The shapes are in `death_servant_shapes.py`. THE SKELETON COMES OUT OF THE MANNEQUIN'S FILE, with every bone as Unreal wrote it, so that
the bodies fit `SK_Mannequin` and play its clips. That file is the engine's and is not in git. `pictures` writes `servant_colour.png`,
`servant_normal.png` and `servant_rough_shade_cover.png`; the blue of the last says where there is linen or skin at all.
"""

from __future__ import annotations

import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import death_body_shapes as body_shapes  # noqa: E402
import death_models as death  # noqa: E402
import death_servant_shapes as shapes  # noqa: E402
import death_shapes  # noqa: E402
import numpy as np  # noqa: E402
import skill_models as shared  # noqa: E402

bpy = kit.bpy


def grave_stone():
    """Weathered stone, black in what was cut into it, with pale lichen."""
    n = kit.Nodes("fine_grave_stone")
    fine, wide = n.noise(0.6, 6, 0.65), n.noise(9, 5, 0.6)
    colour = n.mix((0.090, 0.086, 0.080), (0.215, 0.207, 0.190), n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.6), n.math("MULTIPLY", fine, 0.4)), 0.36, 0.64))
    colour = n.mix(colour, (0.300, 0.290, 0.265), n.math("MULTIPLY", n.layer("rim"), n.fit(fine, 0.35, 0.65, 0.1, 0.6)))
    colour = n.mix(colour, (0.225, 0.220, 0.165), n.math("MULTIPLY", n.layer("wet"), n.fit(n.noise(1.2, 5), 0.42, 0.58, 0.0, 0.75)))
    n.set(Base_Color=n.mix((0.014, 0.012, 0.010), colour, n.layer("open")), Roughness=n.fit(fine, 0.3, 0.7, 0.82, 0.97), Specular_IOR_Level=0.25, Normal=n.bump(fine, 0.06), **death.THERE)
    return n.material


def old_iron():
    """The scythe's blade: brown-black iron, dull, darker rust than the armour has, and grey where a stone passed over the edge."""
    n = kit.Nodes("fine_old_iron")
    fine = n.noise(0.5, 6, 0.65)
    metal = n.mix((0.017, 0.0145, 0.0130), (0.046, 0.041, 0.037), n.math("MULTIPLY", n.layer("wet"), n.fit(fine, 0.3, 0.7, 0.3, 1.0)))
    metal = n.mix(metal, (0.030, 0.0165, 0.0110), n.fit(n.layer("iron"), 0.0, 0.5))
    metal = n.mix(metal, (0.052, 0.0265, 0.0155), n.math("MULTIPLY", n.fit(n.layer("iron"), 0.4, 1.0), n.fit(fine, 0.36, 0.64)))
    ground = n.mix((0.060, 0.057, 0.054), (0.190, 0.184, 0.174), n.math("MULTIPLY", n.layer("rim"), n.fit(fine, 0.3, 0.7, 0.6, 1.0)))
    n.set(Base_Color=n.mix((0.007, 0.005, 0.004), n.mix(metal, ground, n.layer("edge")), n.layer("open")), Roughness=n.fit(fine, 0.3, 0.7, 0.66, 0.90), Normal=n.bump(fine, 0.04), **death.THERE)
    return n.material


def black_earth():
    n = kit.Nodes("fine_black_earth")
    fine = n.noise(0.4, 6, 0.7)
    colour = n.mix((0.012, 0.009, 0.007), (0.052, 0.040, 0.030), n.fit(fine, 0.32, 0.68))
    colour = n.mix(colour, (0.165, 0.148, 0.120), n.math("MULTIPLY", n.layer("rim"), 0.8))
    n.set(Base_Color=n.mix((0.004, 0.003, 0.003), colour, n.layer("open")), Roughness=0.96, Specular_IOR_Level=0.15, Normal=n.bump(fine, 0.06), **death.THERE)
    return n.material


def pairs():
    """What the servants share with Death's other models, moved to its place here, and five parts of their own."""
    for name, fine, material, light, reach in death.pairs():
        if name in shapes.BOXES:
            yield name, fine, material, shapes.moved(light), reach
    yield "hide", shapes.fine_hide(), death.dead_skin(True), shapes.flat_skin("hide", 60, 60), 2.6
    yield "plate", shapes.fine_plate(), death.rusted(), shapes.flat_skin("plate", 40, 40), 1.2
    half = shapes.BLADE_HALF
    yield "blade", shapes.fine_blade(), old_iron(), shapes.flat_skin("blade", half, half), 0.9
    yield "stone", shapes.fine_stone(), grave_stone(), shapes.flat_skin("stone", 60, 60), 2.6
    yield "earth", shapes.fine_earth(), black_earth(), shapes.flat_skin("earth", 40, 20), 1.6


def mannequin(path):
    """The Mannequin's bones without its body, and where each joint is, in centimetres."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(path), automatic_bone_orientation=False, ignore_leaf_bones=False)
    new = [k for k in bpy.data.objects if k not in before]
    bones = next(k for k in new if k.type == "ARMATURE")
    # THE ROOT BONE is the armature itself and has to keep that name. `fresh_scene` measures in centimetres, so its size is 1 there.
    place = bones.matrix_world.copy()
    bones.parent = None
    bones.matrix_world = place
    for thing in new:
        if thing is not bones:
            bpy.data.objects.remove(thing)
    bones.animation_data_clear()
    joints = {bone.name: np.array(bone.matrix_local.translation) for bone in bones.data.bones}
    if bones.name != "root" or abs(place.to_scale().x - 1) > 1e-6 or not 90 < joints["pelvis"][2] < 100:
        raise RuntimeError(f"this is not the Mannequin as Unreal writes it: {bones.name}, {place.to_scale()}, pelvis at {joints['pelvis']}")
    return bones, joints


def dress(name, bones, joints):
    """The servant as one mesh on those bones, with all that the game's material reads."""
    one = shapes.MODELS[name](joints)
    thing = shared.light_thing(f"SK_{name}", one)
    if len(thing.data.polygons) != len(one.faces):
        raise RuntimeError(f"{name}: Blender dropped a face, so its picture places no longer fit")
    for number, bone in enumerate(body_shapes.BONES):
        for whose, share in ((one.part, 1 - one.sway), (one.late, one.sway)):
            mine = np.flatnonzero((whose == number) & (share > 0))
            if len(mine):
                group = thing.vertex_groups.get(bone) or thing.vertex_groups.new(name=bone)
                for k in mine:
                    group.add([int(k)], float(share[k]), "ADD")
    which = np.empty(len(thing.data.loops), int)
    thing.data.loops.foreach_get("vertex_index", which)
    for k, pair in enumerate(death_shapes.further_places(one), 1):
        layer = thing.data.uv_layers.new(name=f"More{k}")
        # UNREAL TURNS THE SECOND NUMBER of a picture place round as it reads the file: it keeps 1 minus it.
        layer.uv.foreach_set("vector", np.stack((pair[which, 0], 1 - pair[which, 1]), 1).astype(np.float32).ravel())
    colour = thing.data.color_attributes.new("Col", "FLOAT_COLOR", "CORNER")
    colour.data.foreach_set("color", death_shapes.corner_colours(one)[which].astype(np.float32).ravel())
    thing.parent = bones
    thing.modifiers.new("Armature", "ARMATURE").object = bones
    return thing, one


def turn(bones, name, axis, degrees):
    """Turn a bone about a direction of the room, on top of what the bones above it did."""
    bpy.context.view_layer.update()
    bone = bones.pose.bones[name]
    where = bone.matrix.translation.copy()
    move = kit.Matrix.Translation(where)
    bone.matrix = move @ kit.Matrix.Rotation(np.radians(degrees), 4, kit.Vector(axis)) @ move.inverted() @ bone.matrix


X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)
#: A stand for each, only to look at: bone, direction and degrees. The front is -Y; plus about X leans back.
STANDS = {
    "BarrowGuard": (("spine_03", X, 8), ("upperarm_l", Y, 18), ("upperarm_l", X, -30), ("lowerarm_l", X, -62), ("lowerarm_l", Z, -35), ("upperarm_r", Y, -14), ("lowerarm_r", X, -40), ("thigh_l", X, -16), ("calf_l", X, 18), ("thigh_r", X, 12), ("calf_r", X, 8)),
    "Husk": (("spine_01", X, 14), ("spine_03", X, 18), ("spine_05", X, 14), ("neck_01", X, 8), ("head", X, -24), ("head", Y, 14), ("upperarm_l", Y, 22), ("upperarm_r", Y, -26), ("lowerarm_l", X, -50), ("lowerarm_r", X, -14), ("thigh_l", X, -20), ("calf_l", X, 30), ("thigh_r", X, 8), ("calf_r", X, 14)),
    "BoneReaper": (("spine_03", X, 12), ("spine_05", X, 10), ("head", X, -10), ("upperarm_r", Y, -6), ("upperarm_r", X, -20), ("lowerarm_r", X, -48), ("upperarm_l", Y, 14), ("lowerarm_l", X, -44), ("thigh_l", X, -12), ("calf_l", X, 14)),
    "SkeletalMage": (("head", X, -16), ("upperarm_l", X, -40), ("upperarm_r", X, -40), ("lowerarm_l", X, -46), ("lowerarm_r", X, -46), ("thigh_l", X, -8), ("calf_l", X, 10)),
}
PLACES = {"BarrowGuard": (-250, 20), "Husk": (-120, -40), "BoneReaper": (20, 60), "SkeletalMage": (170, 0)}


def look(folder, path, names):
    names = names or list(shapes.MODELS)
    for floor in ("dark", "light"):
        shared.stage(floor == "light")
        material = death.worn(folder, "servant")
        for name in names:
            bones, joints = mannequin(path)
            thing, _ = dress(name, bones, joints)
            thing.data.materials.append(material)
            for step_ in STANDS[name]:
                turn(bones, *step_)
            size = shapes.HEIGHTS[name] / 180
            bones.scale = (size,) * 3  # what this file measures in is the centimetre, and so is the stage
            bones.location, bones.rotation_euler = (*PLACES[name], 0), (0, 0, np.radians(-12))
            bones.name = f"bones_{name}"
        kit.person(place=(290, 40, 0))
        kit.game_camera(800, (0, 0, 60))
        kit.picture(folder / f"servants_game_{floor}.png", (2560, 1440))
        for name in names:
            x, y = PLACES[name]
            tall = shapes.HEIGHTS[name]
            kit.camera((x - 0.8 * tall, y - 2.0 * tall, tall * 0.95), (x, y, tall * 0.50), 36)
            kit.picture(folder / f"{name}_front_{floor}.png", (1100, 1300))
            if floor == "dark":
                kit.camera((x + 0.25 * tall, y - 0.75 * tall, tall * 1.02), (x, y, tall * 0.80), 38)
                kit.picture(folder / f"{name}_near_{floor}.png", (1100, 1100))
                kit.camera((x + 1.2 * tall, y + 1.7 * tall, tall * 1.1), (x, y, tall * 0.50), 36)
                kit.picture(folder / f"{name}_back_{floor}.png", (1100, 1300))


def export(folder, path, names):
    for name in names or shapes.MODELS:
        kit.fresh_scene()
        bones, joints = mannequin(path)
        thing, one = dress(name, bones, joints)
        thing.data.materials.append(kit.plain("death_servants", (0.4, 0.4, 0.4)))
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{name}.fbx"), object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, mesh_smooth_type="FACE",
                                 use_mesh_modifiers=False, primary_bone_axis="Y", secondary_bone_axis="X", armature_nodetype="NULL", axis_forward="-Z", axis_up="Y", colors_type="LINEAR")
        print("SM1 file", name, "triangles", one.triangles(), "bones", len(bones.data.bones), "size", np.ptp(one.open, 0).round(1))
    hinge = body_shapes.jaw_hinge(joints) * (1, -1, 1)
    known = {"tall": shapes.HEIGHTS, "sockets": shapes.sockets(joints), "jaw_hinge": [round(float(k), 3) for k in hinge], "scythe": shapes.scythe_places(joints)}
    (folder / "servant_places.json").write_text(json.dumps(known, indent=1), encoding="utf-8")


def main():
    what, folder, *rest = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    if what == "pictures":
        shared.pictures(folder, rest, pairs, shapes.BOXES, "servant", "rough_shade_cover")
    else:
        {"look": look, "export": export}[what](folder, *rest[:1], rest[1:])


if __name__ == "__main__":
    main()
