"""Puts Voidlings on the skeleton of today's body and writes them for Unreal; can also show them in a clip's pose.

    blender --background --factory-startup --python voidling_export.py -- fbx <joints.json> <folder> <today.fbx> <seed> ...
    blender --background --factory-startup --python voidling_export.py -- pose <joints.json> <folder> <today.fbx> <seed> <clip.fbx> ...

`today.fbx` is the skeleton as Unreal exports it. It and everything made here stays outside git: the skeleton is a pack's.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import voidling  # noqa: E402
import voidling_game as game  # noqa: E402

bpy = kit.bpy


def skeleton(path, keep=None):
    """The skeleton alone, with only the bones named in `keep` and those above them."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(path), automatic_bone_orientation=False, ignore_leaf_bones=False)
    new = [thing for thing in bpy.data.objects if thing not in before]
    bones = next(thing for thing in new if thing.type == "ARMATURE")
    for thing in new:
        if thing is not bones:
            bpy.data.objects.remove(thing)
    if keep:
        wanted = set()
        for name in keep:
            bone = bones.data.bones[name]
            while bone:
                wanted.add(bone.name)
                bone = bone.parent
        bpy.context.view_layer.objects.active = bones
        bpy.ops.object.mode_set(mode="EDIT")
        for bone in list(bones.data.edit_bones):
            if bone.name not in wanted:
                bones.data.edit_bones.remove(bone)
        bpy.ops.object.mode_set(mode="OBJECT")
        print("OM1 bones kept", len(bones.data.bones))
    return bones


def hang(thing, bones):
    """Tie a body to the skeleton. The body is in centimetres; the skeleton's own scale is taken out of it."""
    thing.parent = bones
    thing.matrix_parent_inverse = bones.matrix_world.inverted()
    change = thing.modifiers.new("Armature", "ARMATURE")
    change.object = bones


def write_fbx(path):
    bpy.ops.export_scene.fbx(filepath=str(path), object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False,
                             mesh_smooth_type="FACE", use_tspace=False, primary_bone_axis="Y", secondary_bone_axis="X",
                             armature_nodetype="NULL", axis_forward="-Z", axis_up="Y", use_mesh_modifiers=False, colors_type="LINEAR")


def main():
    what, where, folder, today, *rest = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    joints = voidling.joints_from(where)
    light, f = game.light_parts(folder), voidling.skin(joints)
    if what == "fbx":
        for seed in map(int, rest):
            kit.fresh_scene()
            thing = game.build(f, joints, light, seed)
            thing.data.materials.append(kit.plain("voidling", (0.5, 0.5, 0.5)))
            hang(thing, skeleton(today, [group.name for group in thing.vertex_groups]))
            write_fbx(folder / f"voidling_{seed}.fbx")
        return
    seed, *clips = rest
    kit.fresh_scene()
    kit.use_graphics_card(40)
    thing = game.build(f, joints, light, int(seed))
    thing.data.materials.append(game.game_material(folder))
    bones = skeleton(today)
    hang(thing, bones)
    game.void_light()
    scale = bones.scale.copy()
    bones.scale = scale * 0.7
    for clip in clips:
        clip = pathlib.Path(clip)
        moved = skeleton(clip)
        action = moved.animation_data.action
        first, last = action.frame_range
        bones.animation_data_create()
        bones.animation_data.action = action
        if hasattr(moved.animation_data, "action_slot"):
            bones.animation_data.action_slot = moved.animation_data.action_slot
        bpy.data.objects.remove(moved)
        print("OM1", clip.stem, "frames", first, last)
        for k, share in enumerate((0.0, 0.25, 0.5, 0.75)):
            bpy.context.scene.frame_set(round(first + (last - first) * share))
            bones.scale = scale * 0.7
            bones.location = (0, 0, 0)
            kit.camera((-170, -330, 210), (0, 0, 55), 32)
            kit.picture(folder / f"pose_{clip.stem}_{k}.png", (420, 420))


if __name__ == "__main__":
    main()
