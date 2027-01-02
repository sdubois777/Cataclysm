"""Writes the Nexus's light body with its two lighter levels, and its movements, for Unreal.

    blender --background --factory-startup --python nexus_export.py -- <folder> body
    blender --background --factory-startup --python nexus_export.py -- <folder> clips [<clip> ...]

`body` reads `nexus.npz`, which `nexus_light.py` wrote into the folder, and writes `VoidNexus.fbx` (at most 60,000 triangles),
`VoidNexus_Second.fbx` (25,000) and `VoidNexus_Third.fbx` (10,000). All three hang on the same bones, none of them turned at rest, and have
one place for a material for each set of pictures: `nexus_skin` and `nexus_mouth`. `clips` writes `VoidNexus_<clip>.fbx` for each movement of
`nexus_moves.py` and their lengths into `VoidNexus_clips.json`.
"""

from __future__ import annotations

import json
import pathlib
import sys

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent), str(pathlib.Path(__file__).resolve().parents[1])]
import blender_kit as kit  # noqa: E402
import numpy as np  # noqa: E402
from voidling_export import hang, write_fbx  # noqa: E402

bpy = kit.bpy
NAME = "VoidNexus"
#: The most triangles of each level, and what its file is called after the name.
LEVELS = (("", 60_000), ("_Second", 25_000), ("_Third", 10_000))
#: The most bones one corner hangs on.
MOST_BONES = 4


def armature(names, parents, places):
    # THIS NAME ONLY: Unreal leaves out a node called Armature, and makes one more bone out of any other.
    bones = bpy.data.objects.new("Armature", bpy.data.armatures.new("Armature"))
    bpy.context.scene.collection.objects.link(bones)
    bpy.context.view_layer.objects.active = bones
    bpy.ops.object.mode_set(mode="EDIT")
    for name, over, at in zip(names, parents, places, strict=True):
        bone = bones.data.edit_bones.new(name)
        bone.head, bone.tail, bone.roll = at, np.asarray(at) + (0, 5, 0), 0
        if over:
            bone.parent = bones.data.edit_bones[over]
    bpy.ops.object.mode_set(mode="OBJECT")
    for bone in bones.pose.bones:
        bone.rotation_mode = "QUATERNION"
    return bones


def load(folder):
    """The light body as one mesh with a place for each set of pictures; not yet on its bones."""
    q = np.load(folder / "nexus.npz")
    names, parents = [str(b) for b in q["bones"]], [str(b) for b in q["parents"]]
    for k, over in enumerate(parents):
        assert not over or names.index(over) < k, f"{names[k]} comes before the bone it hangs from"
    thing = kit.new_mesh(NAME, q["corners"], [tuple(f) for f in q["faces"].tolist()])
    assert len(thing.data.polygons) == len(q["faces"]), "Blender left faces out, their places in the picture would slip"
    thing.data.uv_layers.new(name="UVMap").uv.foreach_set("vector", q["uv"].astype(np.float32).ravel())
    shares = q["weights"]                                            # read once: every reading of a packed file unpacks the whole table
    for k, name in enumerate(names):
        group = thing.vertex_groups.new(name=name)
        for i in np.flatnonzero(shares[:, k] > 0):
            group.add([int(i)], float(shares[i, k]), "REPLACE")
    for sheet in q["sheets"]:
        thing.data.materials.append(kit.plain(f"nexus_{sheet}", (0.5, 0.5, 0.5)))
    thing.data.polygons.foreach_set("material_index", q["sheet_of"].astype(np.int32))
    return thing, names, parents, q["at"]


def lightened(thing, most):
    """The same body with at most `most` triangles: corners that lie in the same place become one, then edges are taken out where it
    shows least. The places in the pictures and the shares of the bones go along."""
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = thing
    thing.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.remove_doubles(threshold=1e-4)
    bpy.ops.object.mode_set(mode="OBJECT")
    count = len(thing.data.polygons)
    if count > most:
        change = thing.modifiers.new("DECIMATE", "DECIMATE")
        change.ratio, change.use_collapse_triangulate = most / count * 0.995, True
        bpy.ops.object.modifier_apply(modifier=change.name)
    # Also where nothing was taken out: corners of two parts that became one carry the bones of both.
    bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=MOST_BONES)
    bpy.ops.object.vertex_group_normalize_all(group_select_mode="ALL", lock_active=False)
    for p in thing.data.polygons:
        p.use_smooth = True
    return len(thing.data.polygons)


def body(folder):
    for called, most in LEVELS:
        kit.fresh_scene()
        thing, names, parents, places = load(folder)
        triangles = lightened(thing, most)
        assert triangles <= most, f"{triangles} triangles and not at most {most}"
        bones = armature(names, parents, places)
        hang(thing, bones)
        path = folder / f"{NAME}{called}.fbx"
        write_fbx(path)
        most_on = max(len(v.groups) for v in thing.data.vertices)
        print(f"VN1 written {path}: {triangles} triangles (at most {most}), {len(thing.data.vertices)} corners, {len(names)} bones, at most {most_on} bones on one corner, {path.stat().st_size} bytes", flush=True)


def play(bones, poses, rate, places, parents):
    """One key for each bone in each picture."""
    scene = bpy.context.scene
    scene.render.fps = rate
    scene.frame_start, scene.frame_end = 0, len(poses) - 1
    bones.animation_data_clear()
    before = {}
    for frame, pose in enumerate(poses):
        for bone in bones.pose.bones:
            turn, place = pose[bone.name]
            above = parents.get(bone.name)
            if above:
                over, at = pose[above]
                turn, place = over.T @ turn, over.T @ (place - at) - (places[bone.name] - places[above])
            way = kit.Matrix(np.asarray(turn).tolist()).to_quaternion()
            # THE SAME TURN HAS TWO SIGNS: the nearer one, or the bone goes round the long way between two pictures.
            if bone.name in before and way.dot(before[bone.name]) < 0:
                way.negate()
            before[bone.name] = way.copy()
            bone.rotation_quaternion, bone.location = way, place
            bone.keyframe_insert("rotation_quaternion", frame=frame)
            bone.keyframe_insert("location", frame=frame)
    return len(poses)


def clips(folder, wanted):
    import nexus_moves as moves

    of = moves.Moves(folder)
    kit.fresh_scene()
    bones = armature(of.names, [of.parent[n] or "" for n in of.names], [of.place[n] for n in of.names])
    rows = {}
    for clip in wanted or moves.CLIPS:
        poses = of.pictures(clip)
        count = play(bones, poses, moves.CLIPS[clip].rate, of.place, of.parent)
        write_fbx(folder / f"{NAME}_{clip}.fbx", True)
        print(f"VN1 clip {clip}: {count} pictures, {(count - 1) / moves.CLIPS[clip].rate:.3f} s", flush=True)
    for clip, row in moves.CLIPS.items():
        rows[clip] = {"seconds": row.seconds, "loops": row.loops, "rate": row.rate, "hit": row.hit}
    (folder / f"{NAME}_clips.json").write_text(json.dumps(rows, indent=1))


if __name__ == "__main__":
    folder, what, *more = sys.argv[sys.argv.index("--") + 1:]
    body(pathlib.Path(folder)) if what == "body" else clips(pathlib.Path(folder), more)
