"""Writes the imps and the Corrupted Sentinel with every movement as FBX for Unreal, and reads a file back to see that it says what was worked out.

    python blender_slot.py --geometry --background --factory-startup --python creature_export.py -- <imp|sentinel> <folder> [bodies|clips|check] [<name> ...]

THE SKELETON is the same in a body's file and in a movement's: every bone points straight up at rest, and the bone `root` is the armature itself.
THE IMP'S MOVEMENTS are written twice, for a heavy right arm and a heavy left one: `..._HeavyR`, `..._HeavyL`.
"""

from __future__ import annotations

import dataclasses
import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import imp_models  # noqa: E402
import imp_rig  # noqa: E402
import imp_shapes  # noqa: E402
import numpy as np  # noqa: E402
import sentinel_clips  # noqa: E402
import sentinel_models  # noqa: E402
import sentinel_rig  # noqa: E402
import sentinel_shapes  # noqa: E402

bpy = kit.bpy
#: From a bone's own directions (it points along its y, straight up) to the creature's.
UP = np.array(((1.0, 0, 0), (0, 0, -1), (0, 1, 0)))


def skeleton(shapes):
    data = bpy.data.armatures.new("root")
    bones = bpy.data.objects.new("root", data)
    bpy.context.scene.collection.objects.link(bones)
    bpy.context.view_layer.objects.active = bones
    bpy.ops.object.mode_set(mode="EDIT")
    for name in shapes.BONES[1:]:
        bone = data.edit_bones.new(name)
        bone.head, bone.tail = shapes.JOINTS[name], shapes.JOINTS[name] + (0, 0, 5)
        above = shapes.parent(name)
        if above != "root":
            bone.parent = data.edit_bones[above]
    bpy.ops.object.mode_set(mode="OBJECT")
    for bone in data.bones:
        if not np.allclose(np.array(bone.matrix_local.to_3x3()), UP, atol=1e-5):
            raise RuntimeError(f"{bone.name} does not lie as the movements take it")
    for bone in bones.pose.bones:
        bone.rotation_mode = "QUATERNION"
    return bones


def write(path, moves=False):
    bpy.ops.export_scene.fbx(filepath=str(path), object_types={"ARMATURE"} if moves else {"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=moves, bake_anim_use_all_bones=True,
                             bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False, bake_anim_step=1, bake_anim_simplify_factor=0, mesh_smooth_type="FACE", use_mesh_modifiers=False,
                             primary_bone_axis="Y", secondary_bone_axis="X", armature_nodetype="NULL", axis_forward="-Z", axis_up="Y", colors_type="LINEAR")


def body(shapes, name, parts, path):
    """`parts`: name of the material and the numbers of each piece. They become one mesh with one place for each material."""
    kit.fresh_scene()
    bones, things = skeleton(shapes), []
    for stuff, numbers in parts:
        thing = imp_models.put(name, numbers[:5], kit.plain(stuff, (0.1, 0.1, 0.1)))
        for n, bone in enumerate(shapes.BONES):
            mine = numbers[4][:, n]
            group = thing.vertex_groups.new(name=bone) if bone != "root" else None
            for corner in np.flatnonzero(mine > 0) if group else ():
                group.add([int(corner)], float(mine[corner]), "REPLACE")
        things.append(thing)
    if len(things) > 1:
        with bpy.context.temp_override(active_object=things[0], object=things[0], selected_objects=things, selected_editable_objects=things):
            bpy.ops.object.join()
    things[0].name = name
    things[0].parent = bones
    things[0].modifiers.new("Armature", "ARMATURE").object = bones
    write(path)


def clip(shapes, bones, poses, rate, path):
    """One key for each bone in each picture. `poses`: for each picture the turn and the place of every bone."""
    scene = bpy.context.scene
    scene.render.fps, scene.frame_start, scene.frame_end = rate, 0, len(poses) - 1
    bones.animation_data_clear()
    before = {}
    for frame, pose in enumerate(poses):
        for bone in bones.pose.bones:
            (turn, place), above = pose[bone.name], shapes.parent(bone.name)
            over, at = pose[above]
            turn, place = UP.T @ over.T @ turn @ UP, UP.T @ (over.T @ (place - at) - (shapes.JOINTS[bone.name] - shapes.JOINTS[above]))
            way = kit.Matrix(turn.tolist()).to_quaternion()
            if bone.name in before and way.dot(before[bone.name]) < 0:  # the same turn has two signs: the nearer one
                way.negate()
            before[bone.name] = way.copy()
            bone.rotation_quaternion, bone.location = way, place
            bone.keyframe_insert("rotation_quaternion", frame=frame)
            bone.keyframe_insert("location", frame=frame)
    write(path, True)


def pictures(make, solve, whole, rate):
    """Every picture of a movement. A length that is no whole number of pictures is met exactly at the end: the file is that much shorter or longer."""
    count = round(whole * rate)
    return [solve(make(whole * k / count)) for k in range(count + 1)]


def all_clips(creature):
    """Name of the file, and how to work the movement out."""
    if creature == "sentinel":
        return {f"Sentinel_{name}": (make, sentinel_rig.solve, whole, rate) for name, (make, whole, _, rate) in sentinel_clips.CLIPS.items()}
    out = {}
    for name, (make, whole, _, rate) in imp_rig.CLIPS.items():
        out[f"Imp_{name}_HeavyR"] = make, imp_rig.solve, whole, rate
        out[f"Imp_{name}_HeavyL"] = make, lambda pose: imp_rig.turned_over(imp_rig.solve(pose)), whole, rate
    return out


def all_bodies(creature):
    if creature == "sentinel":
        return {"Sentinel": lambda: list(zip(("Sentinel_Flesh", "Sentinel_Iron"), sentinel_models.body(0.0), strict=True))}
    return {f"Imp_{k}": lambda one=one: [("imp", imp_models.body(one))] for k, one in enumerate(imp_models.PACK, 1)}


def check(shapes, creature, folder, names):
    """Reads each file as a stranger would and compares where its bones are with what was worked out."""
    worst = 0.0
    for name, (make, solve, whole, rate) in all_clips(creature).items():
        if names and name not in names:
            continue
        kit.fresh_scene()
        bpy.context.scene.render.fps = rate
        bpy.ops.import_scene.fbx(filepath=str(folder / f"{name}.fbx"))
        bones = next(k for k in bpy.data.objects if k.type == "ARMATURE")
        poses = pictures(make, solve, whole, rate)
        first, last = bones.animation_data.action.frame_range
        off = abs((last - first) - (len(poses) - 1))
        for k in range(0, len(poses), 7):
            bpy.context.scene.frame_set(int(first) + k)
            for bone in bones.pose.bones:
                there = np.array(bones.matrix_world @ bone.head)
                off = max(off, np.linalg.norm(there - poses[k][bone.name][1]))
        print("SM1 check", name, "pictures", len(poses), "worst", round(float(off), 3), flush=True)
        worst = max(worst, off)
    if worst > 0.1:
        raise RuntimeError(f"a bone is {worst:.2f} cm from where it should be")


def main():
    creature, folder, *rest = sys.argv[sys.argv.index("--") + 1 :]
    folder, shapes = pathlib.Path(folder), {"imp": imp_shapes, "sentinel": sentinel_shapes}[creature]
    what = {"bodies", "clips", "check"} & set(rest) or {"bodies", "clips", "check"}
    names = [k for k in rest if k not in what]
    if "bodies" in what:
        for name, parts in all_bodies(creature).items():
            if not names or name in names:
                body(shapes, name, parts(), folder / f"{name}.fbx")
        if creature == "imp":
            (folder / "imp_pack.json").write_text(json.dumps({k: dataclasses.asdict(one) for k, one in enumerate(imp_models.PACK, 1)}, indent=1), encoding="utf-8")
    if "clips" in what:
        kit.fresh_scene()
        bones, known = skeleton(shapes), {}
        for name, (make, solve, whole, rate) in all_clips(creature).items():
            known[name] = {"seconds": whole, "rate": rate}
            if not names or name in names:
                clip(shapes, bones, pictures(make, solve, whole, rate), rate, folder / f"{name}.fbx")
        (folder / f"{creature}_clips.json").write_text(json.dumps(known, indent=1), encoding="utf-8")
    if "check" in what:
        check(shapes, creature, folder, names)


if __name__ == "__main__":
    main()
