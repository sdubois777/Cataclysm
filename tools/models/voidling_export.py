"""Puts Voidlings on their own skeleton and writes them and every movement for Unreal; can also show a movement in pictures.

    blender --background --factory-startup --python voidling_export.py -- fbx <folder> <seed> ...
    blender --background --factory-startup --python voidling_export.py -- clips <folder> [<clip> ...]
    blender --background --factory-startup --python voidling_export.py -- show <folder> <seed> <clip>[:<pictures>] ...

`fbx` needs what `voidling_game.py bake` left in the folder. `clips` needs nothing: the movements are worked out in `voidling_rig.py`.
"""

from __future__ import annotations

import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import voidling  # noqa: E402
import voidling_game as game  # noqa: E402
import voidling_rig as rig  # noqa: E402

bpy = kit.bpy


def skeleton():
    """The bones, none of them turned at rest: each points along y, whichever way the limb goes."""
    # THIS NAME ONLY: Unreal leaves out a node called Armature, and makes one more bone out of any other.
    bones = bpy.data.objects.new("Armature", bpy.data.armatures.new("Armature"))
    bpy.context.scene.collection.objects.link(bones)
    bpy.context.view_layer.objects.active = bones
    bpy.ops.object.mode_set(mode="EDIT")
    for name in rig.NAMES:
        bone = bones.data.edit_bones.new(name)
        bone.head, bone.tail, bone.roll = rig.PLACE[name], rig.PLACE[name] + (0, 5, 0), 0
        if rig.PARENT[name]:
            bone.parent = bones.data.edit_bones[rig.PARENT[name]]
    bpy.ops.object.mode_set(mode="OBJECT")
    for bone in bones.pose.bones:
        bone.rotation_mode = "QUATERNION"
    return bones


def hang(thing, bones):
    thing.parent = bones
    thing.modifiers.new("Armature", "ARMATURE").object = bones


def play(bones, name):
    """The movement `name` as the skeleton's action, one key for each bone in each picture; says how many pictures."""
    scene = bpy.context.scene
    scene.render.fps = rig.CLIPS[name][3]
    poses = rig.pictures_of(name)
    scene.frame_start, scene.frame_end = 0, len(poses) - 1
    bones.animation_data_clear()
    before = {}
    for frame, pose in enumerate(poses):
        for bone in bones.pose.bones:
            turn, place = pose[bone.name]
            above = rig.PARENT[bone.name]
            if above:
                over, at = pose[above]
                turn, place = over.T @ turn, over.T @ (place - at) - (rig.PLACE[bone.name] - rig.PLACE[above])
            way = kit.Matrix(turn.tolist()).to_quaternion()
            # THE SAME TURN HAS TWO SIGNS: the nearer one, or the bone goes round the long way between two pictures.
            if bone.name in before and way.dot(before[bone.name]) < 0:
                way.negate()
            before[bone.name] = way.copy()
            bone.rotation_quaternion, bone.location = way, place
            bone.keyframe_insert("rotation_quaternion", frame=frame)
            bone.keyframe_insert("location", frame=frame)
    return len(poses)


def write_fbx(path, moves=False):
    bpy.ops.export_scene.fbx(filepath=str(path), object_types={"ARMATURE"} if moves else {"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=moves,
                             bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False, bake_anim_step=1, bake_anim_simplify_factor=0,
                             mesh_smooth_type="FACE", use_tspace=False, primary_bone_axis="Y", secondary_bone_axis="X",
                             armature_nodetype="NULL", axis_forward="-Z", axis_up="Y", use_mesh_modifiers=False, colors_type="LINEAR")


def show(folder, seed, clips):
    """Each movement as a row of pictures from the front left, and one in the size of the game."""
    kit.fresh_scene()
    kit.use_graphics_card(32)
    f = voidling.skin(voidling.joints())
    thing = game.build(f, voidling.joints(), game.light_parts(folder), int(seed))
    thing.data.materials.append(game.game_material(folder))
    bones = skeleton()
    hang(thing, bones)
    bones.scale = (rig.SIZE_IN_GAME,) * 3
    game.void_light()
    for clip in clips:
        clip, _, count = clip.partition(":")
        last, count = play(bones, clip) - 1, int(count or 6)
        for k in range(count):
            bpy.context.scene.frame_set(round(last * k / (count if rig.CLIPS[clip][2] else max(count - 1, 1))))
            kit.camera((-230, -300, 190), (0, 0, 45), 34)
            kit.picture(folder / f"show_{clip}_{k}.png", (480, 480))


def main():
    what, folder, *rest = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    if what == "show":
        show(folder, *rest[:1], rest[1:])
    elif what == "clips":
        kit.fresh_scene()
        bones = skeleton()
        for name in rest or rig.CLIPS:
            print("OM1 clip", name, "pictures", play(bones, name))
            write_fbx(folder / f"Voidling_{name}.fbx", True)
        (folder / "clips.json").write_text(json.dumps({name: {"seconds": clip[1], "rate": clip[3]} for name, clip in rig.CLIPS.items()}))
    else:
        light, f = game.light_parts(folder), voidling.skin(voidling.joints())
        for seed in map(int, rest):
            kit.fresh_scene()
            thing = game.build(f, voidling.joints(), light, seed)
            thing.data.materials.append(kit.plain("voidling", (0.5, 0.5, 0.5)))
            hang(thing, skeleton())
            write_fbx(folder / f"voidling_{seed}.fbx")


if __name__ == "__main__":
    main()
