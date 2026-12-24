"""Writes the imps, the Corrupted Sentinel and the four Hellhounds with every movement as FBX for Unreal, and reads a file back to see that it says what was worked out.

    python blender_slot.py --geometry --background --factory-startup --python creature_export.py -- <imp|sentinel|hound> <folder> [bodies|clips|check] [<name> ...]

THE SKELETON is the same in a body's file and in a movement's: every bone points straight up at rest, and the bone `root` is the armature itself.
THE IMP'S MOVEMENTS are written twice, for a heavy right arm and a heavy left one: `..._HeavyR`, `..._HeavyL`.
THE HOUNDS have one skeleton by name, but each its own joints: their movements are written once for each body and take their joints' places along.
"""

from __future__ import annotations

import dataclasses
import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import hound_clips  # noqa: E402
import hound_models  # noqa: E402
import hound_rig  # noqa: E402
import hound_shapes  # noqa: E402
import imp_models  # noqa: E402
import imp_rig  # noqa: E402
import imp_shapes  # noqa: E402
import imp_pictures as pictures_of  # noqa: E402
import numpy as np  # noqa: E402
import openings  # noqa: E402
import sentinel_clips  # noqa: E402
import sentinel_models  # noqa: E402
import sentinel_rig  # noqa: E402
import sentinel_shapes  # noqa: E402

bpy = kit.bpy
#: From a bone's own directions (it points along its y, straight up) to the creature's.
UP = np.array(((1.0, 0, 0), (0, 0, -1), (0, 1, 0)))


#: Bones that only mark a place and move nothing: on which bone, and how far from it. The game finds them by name like a socket.
MARKS = {sentinel_shapes: {"Muzzle": ("gun", np.array((0.0, sentinel_shapes.GUN_LONG, 0.0)))}}


class Hound:
    """One of the four as this file takes a creature: its bones, where its joints are, and its body in numbers."""

    BONES, parent = hound_shapes.BONES, staticmethod(hound_shapes.parent)

    def __init__(self, name):
        self.name = name
        self.made, self.JOINTS = hound_models.body(name)
        self.size = hound_clips.size(name, self.JOINTS, self.made[0], self.made[4])

    def clips(self):
        return {f"Hound_{self.name.title()}_{clip}": (lambda t, make=make: make(self.size, t), lambda pose: hound_rig.solve(self.JOINTS, pose), whole, rate) for clip, (make, whole, _, rate) in hound_clips.CLIPS.items()}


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
    for name, (above, away) in MARKS.get(shapes, {}).items():
        bone = data.edit_bones.new(name)
        bone.parent, bone.head, bone.tail = data.edit_bones[above], shapes.JOINTS[above] + away, shapes.JOINTS[above] + away + (0, 0, 5)
    bpy.ops.object.mode_set(mode="OBJECT")
    for bone in data.bones:
        if not np.allclose(np.array(bone.matrix_local.to_3x3()), UP, atol=1e-5):
            raise RuntimeError(f"{bone.name} does not lie as the movements take it")
    for bone in bones.pose.bones:
        bone.rotation_mode = "QUATERNION"
    return bones


def closed(creature, name, shapes, folder):
    """No floor may show through the head of the exported body, nor through the Sentinel's barrel: 300 views each (`openings.py`)."""
    kit.fresh_scene()
    bpy.ops.import_scene.fbx(filepath=str(folder / f"{name}.fbx"))
    thing = next(k for k in bpy.data.objects if k.type == "MESH")
    mesh, names = thing.data, [k.name for k in thing.vertex_groups]
    corners = np.array([thing.matrix_world @ k.co for k in mesh.vertices])
    hangs = np.zeros((len(corners), len(shapes.BONES)))
    for k, corner in enumerate(mesh.vertices):
        for group in corner.groups:
            hangs[k, shapes.BONES.index(names[group.group])] = group.weight
    if creature == "hound":
        return no_floor_through(name, shapes, corners, hangs, [tuple(f.vertices) for f in mesh.polygons])
    # WHAT GREW FROM THE FLESH is left out: its places lie in the strips at the picture's lower edge. The iron has a picture of its own.
    strips, places = pictures_of.STRIPS["horn"][1] + pictures_of.STRIPS["horn"][3], mesh.uv_layers[0].uv
    faces = [tuple(f.vertices) for f in mesh.polygons if mesh.materials[f.material_index].name.startswith("Sentinel_Iron") or places[f.loop_start].vector[1] >= strips]

    def of(bones):
        mine = hangs[:, [shapes.BONES.index(k) for k in bones]].sum(1) > 0.3
        return openings.of_mesh(corners, [f for f in faces if mine[list(f)].any()])

    def asked(what, bones, h, at, back, half, far, most, **more):
        # BY THE BONES AND NOT BY A DISTANCE: a paw beside the chin would enclose floor of its own.
        found = openings.head_windows(None, h, at, back, half, far, meets=of(bones), **more)
        print("SM1 closed", name, what, "views with a window", int((found > 0).sum()), "widest", round(float(found.max()), 1), "square cm", flush=True)
        if found.max() > most:
            raise RuntimeError(f"one sees the floor through the {what} of {name}")

    whole = ("head", "jaw")
    if creature == "imp":
        asked("head", whole, imp_shapes.Head(imp_models.PACK[int(name.rpartition("_")[2]) - 1].head), **imp_shapes.HEAD_LOOKED_AT, most=1.5, trunk=of(("neck", "spine_3", "spine_2", "collar_l", "collar_r")))
    else:
        asked("head", whole, sentinel_shapes.Head(), **sentinel_shapes.HEAD_LOOKED_AT, most=4.0, trunk=of(("neck", "chest", "blade_l", "blade_r")))
        asked("barrel", ["gun", f"tail_{sentinel_shapes.SEGMENTS}"], Barrel(), at=(0, 0, 0), back=0, half=34, far=0, most=5.0, deep=160, within=17, widest=40)  # outside lies the gap under a loose hoop; what is left inside are the splits in the torn iron


def no_floor_through(name, shapes, corners, hangs, faces):
    """A hound is open between its legs and between its teeth. So this asks only of its rib cage and of its skull above the mouth: every line through them meets something."""
    ribs = corners[hangs[:, [hound_shapes.BONES.index(k) for k in ("chest", "waist", "loin")]].sum(1) > 0.6]
    joints, skull = shapes.JOINTS, hound_models.HOUNDS[shapes.name]().skull
    # behind the last rib the flank draws in before the thigh, and between the two one sees the floor beside every dog
    back = joints["chest"][1] - 5, joints["waist"][1] + 0.42 * (joints["loin"][1] - joints["waist"][1])
    parts = {"rib cage": openings.inside(ribs, back[0] + 3, back[1] - 3, joints["chest"][2] + 3), "skull": np.array([skull(side, ahead, up) for side in (-3, 0, 3) for ahead in (0, 4, 8, 12, 16) for up in (2, 4, 6)])}
    for what, points in parts.items():
        lost = [int(openings.missed(corners, faces, points, look).sum()) for look in openings.views((0, -0.2, 1.0), (0, 1, 0), 100, 80)]
        print("SM1 closed", name, what, "views with a gap", sum(k > 0 for k in lost), "of 100, most lines through", max(lost), "of", len(points), flush=True)
        if max(lost):
            raise RuntimeError(f"one sees the floor through the {what} of {name}")


class Barrel:
    """The barrel's directions, as a head has them: from the middle of its mouth, ahead is out of it."""

    ways = np.array(((-1.0, 0, 0), (0, 1.0, 0), (0, 0, 1.0)))

    def __call__(self, side, ahead, up):
        return np.array((-side, sentinel_shapes.GUN + sentinel_shapes.GUN_LONG + ahead, sentinel_shapes.ROOT[2] + up), float)


def write(path, moves=False):
    bpy.ops.export_scene.fbx(filepath=str(path), object_types={"ARMATURE"} if moves else {"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=moves, bake_anim_use_all_bones=True,
                             bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False, bake_anim_step=1, bake_anim_simplify_factor=0, mesh_smooth_type="FACE", use_mesh_modifiers=False,
                             primary_bone_axis="Y", secondary_bone_axis="X", armature_nodetype="NULL", axis_forward="-Z", axis_up="Y", colors_type="LINEAR")


def body(shapes, name, parts, path):
    """`parts`: name of the material and the numbers of each piece. They become one mesh with one place for each material.

    After the five numbers of `put` a piece may bring how its corners look outward, and two numbers for each corner that go into a second set of places."""
    kit.fresh_scene()
    bones, things = skeleton(shapes), []
    for stuff, numbers in parts:
        thing = imp_models.put(name, numbers[:5], kit.plain(stuff, (0.1, 0.1, 0.1)))
        for n, bone in enumerate(shapes.BONES):
            mine = numbers[4][:, n]
            group = thing.vertex_groups.new(name=bone) if bone != "root" else None
            for corner in np.flatnonzero(mine > 0) if group else ():
                group.add([int(corner)], float(mine[corner]), "REPLACE")
        if len(numbers) > 5:
            thing.data.normals_split_custom_set_from_vertices(numbers[5].tolist())
        if len(numbers) > 6:
            which = np.empty(len(thing.data.loops), int)
            thing.data.loops.foreach_get("vertex_index", which)
            thing.data.uv_layers.new(name="Later").uv.foreach_set("vector", numbers[6][which].astype(np.float32).ravel())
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
            if bone.name in MARKS.get(shapes, {}):
                continue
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


def all_clips(creature, shapes=None):
    """Name of the file, and how to work the movement out."""
    if creature == "hound":
        return shapes.clips()
    if creature == "sentinel":
        return {f"Sentinel_{name}": (make, sentinel_rig.solve, whole, rate) for name, (make, whole, _, rate) in sentinel_clips.CLIPS.items()}
    out = {}
    for name, (make, whole, _, rate) in imp_rig.CLIPS.items():
        out[f"Imp_{name}_HeavyR"] = make, imp_rig.solve, whole, rate
        out[f"Imp_{name}_HeavyL"] = make, lambda pose: imp_rig.turned_over(imp_rig.solve(pose)), whole, rate
    return out


def sentinels_parts():
    """Flesh and iron as they are at rest, and for each corner how hot the mortar's warning makes it and when it does."""
    out = []
    for stuff, cold, lit, when in zip(("Sentinel_Flesh", "Sentinel_Iron"), *sentinel_models.with_warning(), strict=True):
        ways = cold[5] if len(cold) > 5 else np.array([k.vector[:] for k in kit.new_mesh("ways", cold[0], cold[1]).data.vertex_normals])
        out.append((stuff, (*cold[:5], ways, np.stack((lit[3][:, 1], when), 1))))
    return out


def all_bodies(creature, shapes=None):
    if creature == "hound":
        return {f"Hound_{shapes.name.title()}": lambda: [("hound", shapes.made)]}
    if creature == "sentinel":
        return {"Sentinel": sentinels_parts}
    return {f"Imp_{k}": lambda one=one: [("imp", imp_models.body(one))] for k, one in enumerate(imp_models.PACK, 1)}


def check(shapes, creature, folder, names):
    """Reads each file as a stranger would and compares where its bones are with what was worked out."""
    worst = 0.0
    for name, (make, solve, whole, rate) in all_clips(creature, shapes).items():
        if names and name not in names:
            continue
        kit.fresh_scene()
        bpy.context.scene.render.fps = rate
        bpy.ops.import_scene.fbx(filepath=str(folder / f"{name}.fbx"))
        bones = next(k for k in bpy.data.objects if k.type == "ARMATURE")
        poses = pictures(make, solve, whole, rate)
        first, last = bones.animation_data.action.frame_range
        off, turned, start = abs((last - first) - (len(poses) - 1)), 0.0, {}
        for k in range(0, len(poses), 7):
            bpy.context.scene.frame_set(int(first) + k)
            for bone in bones.pose.bones:
                there = np.array(bones.matrix_world @ bone.head)
                on, away = MARKS.get(shapes, {}).get(bone.name, (bone.name, np.zeros(3)))
                turn, place = poses[k][on]
                off = max(off, np.linalg.norm(there - place - turn @ away))
                # HOW IT IS TURNED, against the first picture: a reader gives bones directions of its own, but keeps them through the movement.
                way = np.array((bones.matrix_world @ bone.matrix).to_3x3().normalized())
                one, other = start.setdefault(bone.name, (way, turn))
                turned = max(turned, float(np.abs(way @ one.T - turn @ other.T).max()))
        print("SM1 check", name, "pictures", len(poses), "worst", round(float(off), 3), "cm, turned wrong by", round(float(np.degrees(turned)), 3), flush=True)
        worst = max(worst, off, 10 * turned)
    if worst > 0.1:
        raise RuntimeError(f"a bone is {worst:.2f} cm from where it should be, or turned wrong")


def main():
    creature, folder, *rest = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    what = {"bodies", "clips", "check"} & set(rest) or {"bodies", "clips", "check"}
    names = [k for k in rest if k not in what]
    if creature != "hound":
        return one(creature, {"imp": imp_shapes, "sentinel": sentinel_shapes}[creature], folder, what, names)
    for name in hound_models.HOUNDS:
        if not names or any(k.startswith(f"Hound_{name.title()}") for k in names):
            one(creature, Hound(name), folder, what, names)


def one(creature, shapes, folder, what, names):
    if "bodies" in what:
        for name, parts in all_bodies(creature, shapes).items():
            if not names or name in names:
                body(shapes, name, parts(), folder / f"{name}.fbx")
                closed(creature, name, shapes, folder)
        if creature == "imp":
            (folder / "imp_pack.json").write_text(json.dumps({k: dataclasses.asdict(one) for k, one in enumerate(imp_models.PACK, 1)}, indent=1), encoding="utf-8")
    if "clips" in what:
        kit.fresh_scene()
        bones, known = skeleton(shapes), {}
        for name, (make, solve, whole, rate) in all_clips(creature, shapes).items():
            known[name] = {"seconds": whole, "rate": rate}
            if not names or name in names:
                clip(shapes, bones, pictures(make, solve, whole, rate), rate, folder / f"{name}.fbx")
        (folder / f"{creature}{'_' + shapes.name if creature == 'hound' else ''}_clips.json").write_text(json.dumps(known, indent=1), encoding="utf-8")
    if "check" in what:
        check(shapes, creature, folder, names)


if __name__ == "__main__":
    main()
