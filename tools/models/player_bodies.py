"""What the Blender scripts of the player's bodies share: reading a mesh of Epic's with its bones, the mannequin's rest pose, and
writing a mesh on the game's own skeleton as the engine wants it.

A LIBRARY ONLY: it reads and writes nothing by itself, and run as a script it says so and fails. `tools/models/player_slider_bodies.py`
(the two bodies with sliders and every face's head) and `tools/models/player_hair.py` (the hair, beards and brows) import it inside
Blender. What they read and write lies outside every repository: these are Epic's MetaHuman files and never go into git.

HOW A BODY GETS ONTO THE GAME'S SKELETON is in `player_body_sums.py`. THE MANNEQUIN'S REST POSE comes from `bodies.json`
(`mannequin.rest`, which `metahuman_bodies.py` writes since 2026-12-30, 18:00). The files of the first run have only the places of
81 joints: then each bone keeps the direction the MetaHuman's has, and `theirs_of` answers that it is NOT EXACT. Such files are for
looking at, not for the game.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import player_body_sums as sums  # noqa: E402

try:
    import bpy
    from mathutils import Matrix
except ImportError:         # outside Blender only the numbers below are of use
    bpy = None

#: The levels: which of the body's and which of the head's own levels make one, and how many bones may hold one point.
LEVELS = ((1, 1, 8), (1, 3, 8), (2, 5, 4), (3, 7, 4))
SLOTS = ("PlayerBodySkin", "PlayerHeadSkin", "PlayerEyeLeft", "PlayerEyeRight", "PlayerTeeth", "PlayerLashes")
HEAD_SLOTS = {"head": 1, "eyeLeft": 2, "eyeRight": 3, "teeth": 4, "eyelashes": 5}   # what a part IS (sums.head_parts): its place in SLOTS
#: HOW FAR A HAIR'S POINTS MAY LIE FROM THE HEAD IT WAS MADE ON, in cm: the middle one of them, each measured to the head's nearest point.
#: Measured on 2026-12-30, each on its own head: short hair and a beard 0.3 to 0.8, the bob 1.25 (it hangs free under the ears). The
#: three women's hair carried from a head it was NOT made on measured 1.6 (braids), 2.0 (updo) and 2.1 (bob), and hung at the chin.
#: The order's 1.2 was set before the bob had been measured on its own head, and stopped it.
HAIR_OFF_ITS_HEAD_CM = 1.4
AT_CORNERS = ("normals", "normals_was", "uv")      # what a mesh holds for each corner of each triangle


def say(*words) -> None:
    print("BODIES:", *words, flush=True)


# ------------------------------------------------------------------------------------------------ reading


def mesh_of(thing) -> dict:
    """A mesh as tables: points in cm, triangles, and at every corner its direction and its place in the picture."""
    mesh = thing.data
    world = np.array(thing.matrix_world)
    size = float(np.linalg.norm(world[:3, 0]))        # the file's centimetres may come as metres with a scale: taken out again
    turn = world[:3, :3] / np.linalg.norm(world[:3, :3], axis=0)
    places = np.empty(len(mesh.vertices) * 3, np.float32)
    mesh.vertices.foreach_get("co", places)
    points = (places.reshape(-1, 3).astype(float) @ world[:3, :3].T + world[:3, 3]) / size
    mesh.calc_loop_triangles()
    count = len(mesh.loop_triangles)
    corners, loops, slot = np.empty(count * 3, np.int32), np.empty(count * 3, np.int32), np.empty(count, np.int32)
    mesh.loop_triangles.foreach_get("vertices", corners)
    mesh.loop_triangles.foreach_get("loops", loops)
    mesh.loop_triangles.foreach_get("material_index", slot)
    stands = np.empty(len(mesh.loops) * 3, np.float32)
    mesh.corner_normals.foreach_get("vector", stands)
    pictures = []
    for layer in list(mesh.uv_layers)[:2]:
        uv = np.empty(len(mesh.loops) * 2, np.float32)
        layer.data.foreach_get("uv", uv)
        pictures.append(uv.reshape(-1, 2)[loops].reshape(-1, 3, 2).astype(float))
    names = [group.name for group in thing.vertex_groups]
    bones, shares = np.zeros((len(points), 12), np.int32), np.zeros((len(points), 12))
    for number, point in enumerate(mesh.vertices):
        held = sorted(((entry.weight, entry.group) for entry in point.groups), reverse=True)[:12]
        for place, (share, bone) in enumerate(held):
            bones[number, place], shares[number, place] = bone, share
    return {"points": points, "was": points.copy(), "corners": corners.reshape(-1, 3).astype(np.int64),
            "normals": (stands.reshape(-1, 3)[loops].astype(float) @ turn.T).reshape(-1, 3, 3), "uv": pictures[0], "uv2": pictures[1] if len(pictures) > 1 else None,
            "slot": slot.astype(np.int64), "slots": [entry.name for entry in thing.material_slots], "names": names, "bones": bones, "shares": shares}


def read(path, levels=None) -> tuple[dict, dict, dict]:
    """One FBX of the engine: its bones' tables in cm, what each hangs on, and its meshes by level ({0: ...} when it has no levels)."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(path), automatic_bone_orientation=False, ignore_leaf_bones=False, use_custom_normals=True, use_anim=False)
    new = [thing for thing in bpy.data.objects if thing not in before]
    frames, parents, found = {}, {}, {}
    for holder in (thing for thing in new if thing.type == "ARMATURE"):
        world = np.array(holder.matrix_world)
        for bone in holder.data.bones:
            table = world @ np.array(bone.matrix_local)
            table[:3, 3] /= float(np.linalg.norm(world[:3, 0]))
            table[:3, :3] /= np.linalg.norm(table[:3, :3], axis=0)
            frames[bone.name], parents[bone.name] = table, bone.parent.name if bone.parent else None
    meshes = [thing for thing in new if thing.type == "MESH"]
    for thing in meshes:
        level = int(thing.name.rsplit("_LOD", 1)[1].split(".")[0]) if "_LOD" in thing.name else None
        if level is None and thing is max(meshes, key=lambda one: len(one.data.vertices)):
            level = 0
        if level is not None and (levels is None or level in levels) and level not in found:
            found[level] = mesh_of(thing)
    data = [thing.data for thing in new if thing.data is not None]
    bpy.data.batch_remove(new)
    bpy.data.batch_remove([one for one in data if one.users == 0])
    return frames, parents, found


# ------------------------------------------------------------------------------------------------ onto the mannequin's joints


def theirs_of(numbers: dict, ours: dict, parents: dict) -> tuple[dict, dict, bool]:
    """The mannequin's rest pose: exact from `mannequin.rest`, else the places of its joints with our own directions."""
    rest = numbers["mannequin"].get("rest")
    if rest:
        frames, hangs = sums.frames_of(rest)
        return frames, hangs, True
    frames = {}
    for bone, at in numbers["mannequin"]["joints"].items():
        if bone in ours:
            frames[bone] = ours[bone].copy()
            frames[bone][:3, 3] = sums.place(at)
    return frames, {bone: parents[bone] if parents[bone] in frames else None for bone in frames}, False


def rim_of(corners: np.ndarray) -> dict:
    """The open edges of a mesh: {(a, b): the number of its one triangle}, a and b in the triangle's own order."""
    seen = {}
    for number, (a, b, c) in enumerate(corners.tolist()):
        for edge in ((a, b), (b, c), (c, a)):
            seen[edge] = number
    return {edge: number for edge, number in seen.items() if (edge[1], edge[0]) not in seen}


def at_points(mesh: dict, key: str = "normals") -> np.ndarray:
    total = np.zeros((len(mesh["points"]), 3))
    np.add.at(total, mesh["corners"].ravel(), mesh[key].reshape(-1, 3))
    return total


# ------------------------------------------------------------------------------------------------ writing


def skeleton(frames: dict, hangs: dict, title: str = "Armature"):
    """The mannequin's skeleton. THIS NAME ONLY: Unreal leaves out a node called Armature, and makes one more bone out of any other."""
    holder = bpy.data.objects.new(title, bpy.data.armatures.new(title))
    bpy.context.scene.collection.objects.link(holder)
    bpy.context.view_layer.objects.active = holder
    bpy.ops.object.mode_set(mode="EDIT")
    for name, table in frames.items():
        bone = holder.data.edit_bones.new(name)
        bone.head, bone.tail = (0, 0, 0), (0, 4, 0)
        bone.matrix = Matrix(table.tolist())
    for name in frames:
        if hangs.get(name):
            holder.data.edit_bones[name].parent = holder.data.edit_bones[hangs[name]]
    bpy.ops.object.mode_set(mode="OBJECT")
    worst = max(float(np.abs(np.array(holder.data.bones[name].matrix_local) - table).max()) for name, table in frames.items())
    if worst > 1e-3:
        raise RuntimeError(f"a bone did not take its table: off by {worst:.5f}")
    return holder


def thing_of(name: str, mesh: dict, order: list, holder, materials: list):
    made = bpy.data.meshes.new(name)
    count = len(mesh["corners"])
    made.vertices.add(len(mesh["points"]))
    made.vertices.foreach_set("co", mesh["points"].astype(np.float32).ravel())
    made.loops.add(count * 3)
    made.loops.foreach_set("vertex_index", mesh["corners"].astype(np.int32).ravel())
    made.polygons.add(count)
    made.polygons.foreach_set("loop_start", np.arange(count, dtype=np.int32) * 3)
    made.polygons.foreach_set("loop_total", np.full(count, 3, np.int32))
    made.polygons.foreach_set("material_index", mesh["slot"].astype(np.int32))
    made.polygons.foreach_set("use_smooth", np.ones(count, bool))
    made.update(calc_edges=True)
    for key, title in (("uv", "UVMap"), ("uv2", "UVMap2")):
        if mesh.get(key) is not None:
            made.uv_layers.new(name=title).data.foreach_set("uv", mesh[key].astype(np.float32).ravel())
    made.normals_split_custom_set(mesh["normals"].reshape(-1, 3).tolist())
    thing = bpy.data.objects.new(name, made)
    bpy.context.scene.collection.objects.link(thing)
    for material in materials:
        made.materials.append(material)
    groups = {}
    for point, (bones, shares) in enumerate(zip(mesh["bones"].tolist(), mesh["shares"].tolist(), strict=True)):
        for bone, share in zip(bones, shares, strict=True):
            if share > 0:
                if bone not in groups:
                    groups[bone] = thing.vertex_groups.new(name=order[bone])
                groups[bone].add((point,), share, "REPLACE")
    thing.parent = holder
    thing.modifiers.new("Armature", "ARMATURE").object = holder
    return thing


def write(path, things, holder, colours: bool = False) -> None:
    # THE SECOND BODY OF ONE RUN gets a skeleton that Blender calls Armature.001, because the first still has the name, and Unreal makes
    # a ninetieth bone `Armature_001` out of it (seen in the first import, 2026-12-30). The one that is written has the name.
    for other in bpy.data.objects:
        if other is not holder and other.name == "Armature":
            other.name = "Armature_written_before"
    holder.name = "Armature"
    if holder.name != "Armature":
        raise RuntimeError(f"the skeleton is called {holder.name}, and Unreal would make a bone of that")
    for thing in bpy.context.scene.objects:
        thing.select_set(thing in things or thing is holder)
    bpy.context.view_layer.objects.active = holder
    bpy.ops.export_scene.fbx(filepath=str(path), use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False,
                             mesh_smooth_type="FACE", use_tspace=False, primary_bone_axis="Y", secondary_bone_axis="X", armature_nodetype="NULL",
                             axis_forward="-Z", axis_up="Y", use_mesh_modifiers=False, colors_type="LINEAR" if colours else "NONE")


def read_back(path, theirs: dict) -> dict:
    """The file as it was written, read again: how far every bone is from the mannequin's, in cm and in degrees."""
    frames, _, meshes = read(path)
    off = {bone: sums.apart(frames[bone], table) for bone, table in theirs.items() if bone in frames}
    worst = max(off, key=lambda bone: off[bone][0])
    most_turned = max(off, key=lambda bone: off[bone][1])
    return {"bones in the file": len(frames), "of the mannequin's": len(theirs), "missing": sorted(set(theirs) - set(frames)),
            "farthest cm": [worst, round(off[worst][0], 4)], "most turned degrees": [most_turned, round(off[most_turned][1], 4)],
            "triangles": int(sum(len(mesh["corners"]) for mesh in meshes.values()))}


# ------------------------------------------------------------------------------------------------ hair


def head_of(numbers: dict, groom: str) -> str:
    """The file of the head a hair was made on, in `hair/heads/`: each hair has its own, and Epic made its hairstyles on several."""
    file = numbers.get("hair", {}).get(groom, {}).get("head")
    if not file:
        raise RuntimeError(f"bodies.json names no head that {groom} was made on: it is of a run before each hair had its own. "
                           "tools/metahuman_bodies.py writes it.")
    return file


if __name__ == "__main__":
    # NOTHING IS WRITTEN BY RUNNING THIS, and a run that did nothing and ended well would read as bodies made: it fails, and says why.
    sys.exit("BODIES: tools/models/player_bodies.py is a library and writes nothing by itself. "
             "Run tools/models/player_slider_bodies.py for the sliders' bodies or tools/models/player_hair.py for the hair.")
