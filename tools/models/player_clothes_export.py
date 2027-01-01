"""The linen clothes as files for the engine: six meshes with the sliders' four morph targets, and each sex's pictures.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_clothes_export.py --
    B <work folder> <out folder>            the meshes, each read back and compared
    python tools/models/player_clothes_export.py <work folder> <out folder>          the pictures and linen.json, outside Blender

After `player_clothes_game.py` (the light nets), `player_clothes_paint.py` (the pictures) and `player_clothes_worn.py check`
(the weights). `tools/generate_player_clothes.py` brings the out folder into the engine.

THE SKELETON is the one in the game's body file of that sex (`<Sex>/<Sex>_L0.fbx`), bone by bone: the clothes follow that body's
pose, so they are bound in its rest pose. None of the body's points is written here.

BOTH SLIDERS: the nets fit the five bodies one by one, and the game adds two ends up. Right before they are written `covering` lays them
over the skin at the corners as well (`player_both_sliders.py`); the accepted nets in the work folder stay as they are.
"""

from __future__ import annotations

import json
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_both_sliders as both  # noqa: E402
import player_clothes_paint as paint  # noqa: E402

SEXES, MIDDLE = ("Man", "Woman"), "Middle"
ENDS = ("Weight_Low", "Weight_High", "Muscle_Low", "Muscle_High")
MESHES = {"Shirt": ("shirt", "cord"), "Trousers": ("trousers",), "Wraps": ("wraps",)}      # a mesh: the nets it is made of
MOST = {"Shirt": 7000, "Trousers": 6000, "Wraps": 4000}                                        # triangles
SLOT = "Gear_Soft"
PICTURES = {"colour": "Color", "normal": "Normal", "orm": "Masks"}


def covering(work: pathlib.Path, sex: str, games: dict) -> dict:
    """The five light nets of a sex with ends that cover wherever both sliders stand. The cord and the lace go with the shirt."""
    import player_clothes_body as pb

    bodies, old = ({which: of(work, sex, which) for which in games} for of in (pb.body_now, pb.Body))
    skin, out = {which: body.corners for which, body in bodies.items()}, {which: dict(game) for which, game in games.items()}
    if sex == "Man":                    # the linen was fitted on the men's older shoulder tops
        came = {piece: both.following({which: game[piece] for which, game in games.items()}, {which: body.corners for which, body in old.items()}, skin, bodies[MIDDLE].faces)
                for piece in ("shirt", "cord")}
        games = {which: {**game, **{piece: came[piece][which] for piece in came}} for which, game in games.items()}
        out = {which: dict(game) for which, game in games.items()}
    for piece in ("shirt", "trousers", "wraps"):
        given = {which: game[piece] for which, game in games.items()}
        made = both.ends_that_cover(given, games[MIDDLE][f"{piece}_faces"], skin, bodies[MIDDLE].faces)
        print(f"## {sex} {piece}, both sliders: {made.lines[0]}", flush=True)
        ridden = both.riding({which: game["cord"] for which, game in games.items()}, given, made.shapes) if piece == "shirt" else None
        for which in games:
            out[which][piece] = made.shapes[which]
            if ridden:
                out[which]["cord"] = ridden[which]
    return out


def joined(games: dict, held, places, pieces) -> dict:
    """The nets of one mesh as one: its points on each body, triangles, places in the picture, weights."""
    out = {"points": {which: [] for which in games}, "corners": [], "uv": [], "weights": []}
    count = 0
    for piece in pieces:
        middle = games[MIDDLE]
        quads, flat = middle[f"{piece}_faces"], paint.in_picture(places, middle[f"{piece}_flat"])
        for which, game in games.items():
            if not np.array_equal(game[f"{piece}_faces"], quads):
                raise ValueError(f"{piece}: {which} has other faces than the middle body")
            out["points"][which].append(game[piece])
        turn = np.array([[0, 1, 2], [0, 2, 3]])
        out["corners"].append(quads[:, turn].reshape(-1, 3) + count)
        out["uv"].append(flat[:, turn].reshape(-1, 3, 2))
        out["weights"].append(held[piece][middle[f"{piece}_source"]])
        count += len(middle[piece])
    return {"points": {which: np.vstack(p) for which, p in out["points"].items()}, **{k: np.concatenate(out[k]) for k in ("corners", "uv", "weights")}}


def meshes(work: pathlib.Path, to: pathlib.Path) -> None:
    import bpy
    import player_clothes_body as pb
    from mathutils import Matrix

    to.mkdir(parents=True, exist_ok=True)
    for sex in SEXES:
        games = {which: dict(np.load(work / f"game_{sex}_{which}.npz")) for which in (MIDDLE, *ENDS)}
        games = covering(work, sex, games)
        held, places, bones = dict(np.load(work / f"held_{sex}.npz")), dict(np.load(work / f"places_{sex}.npz")), pb.Body(work, sex, MIDDLE).bones
        for name, pieces in MESHES.items():
            bpy.ops.wm.read_factory_settings(use_empty=True)
            bpy.ops.import_scene.fbx(filepath=str(pb.BODIES / sex / f"{sex}_L0.fbx"), automatic_bone_orientation=False, ignore_leaf_bones=False, use_anim=False)
            frame = next(t for t in bpy.data.objects if t.type == "ARMATURE")
            world, tables = np.array(frame.matrix_world), {}
            for bone in frame.data.bones:
                table = world @ np.array(bone.matrix_local)
                table[:3, 3] /= np.linalg.norm(world[:3, 0])
                table[:3, :3] /= np.linalg.norm(table[:3, :3], axis=0)
                tables[bone.name] = table, bone.parent.name if bone.parent else None
            bpy.ops.wm.read_factory_settings(use_empty=True)
            # THIS NAME ONLY: the engine leaves out a node called Armature and makes one more bone out of any other
            holder = bpy.data.objects.new("Armature", bpy.data.armatures.new("Armature"))
            bpy.context.scene.collection.objects.link(holder)
            bpy.context.view_layer.objects.active = holder
            bpy.ops.object.mode_set(mode="EDIT")
            for bone, (table, _) in tables.items():
                made = holder.data.edit_bones.new(bone)
                made.head, made.tail = (0, 0, 0), (0, 4, 0)
                made.matrix = Matrix(table.tolist())
            for bone, (_, parent) in tables.items():
                if parent:
                    holder.data.edit_bones[bone].parent = holder.data.edit_bones[parent]
            bpy.ops.object.mode_set(mode="OBJECT")
            net = joined(games, held, places, pieces)
            file = f"SKM_Linen_{name}_{sex}"
            mesh = bpy.data.meshes.new(file)
            mesh.from_pydata(net["points"][MIDDLE].tolist(), [], net["corners"].tolist())
            mesh.polygons.foreach_set("use_smooth", [True] * len(net["corners"]))
            mesh.uv_layers.new(name="UVMap").data.foreach_set("uv", net["uv"].astype(np.float32).ravel())
            mesh.materials.append(bpy.data.materials.new(SLOT))
            thing = bpy.data.objects.new(file, mesh)
            bpy.context.scene.collection.objects.link(thing)
            for k, bone in enumerate(bones):
                points = np.flatnonzero(net["weights"][:, k] > 0.001)
                if len(points):
                    if bone not in tables:
                        raise ValueError(f"{file}: the body's skeleton has no bone {bone}")
                    group = thing.vertex_groups.new(name=bone)
                    for i in points.tolist():
                        group.add((i,), float(net["weights"][i, k]), "REPLACE")
            thing.shape_key_add(name="Basis", from_mix=False)
            for which in ENDS:
                thing.shape_key_add(name=which, from_mix=False).data.foreach_set("co", net["points"][which].astype(np.float32).ravel())
            thing.parent = holder
            thing.modifiers.new("Armature", "ARMATURE").object = holder
            for one in bpy.context.scene.objects:
                one.select_set(True)
            bpy.ops.export_scene.fbx(filepath=str(to / f"{file}.fbx"), use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False,
                                     mesh_smooth_type="FACE", use_tspace=False, primary_bone_axis="Y", secondary_bone_axis="X", armature_nodetype="NULL",
                                     axis_forward="-Z", axis_up="Y", use_mesh_modifiers=False, colors_type="NONE")
            read_back(to / f"{file}.fbx", net, tables)


def read_back(path, net: dict, tables: dict) -> None:
    """The file as it was written, read again: bones, points, morph targets, and at most four bones a point."""
    import bpy

    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(path), automatic_bone_orientation=False, ignore_leaf_bones=False, use_anim=False)
    thing, frame = (next(t for t in bpy.data.objects if t.type == kind) for kind in ("MESH", "ARMATURE"))
    world = np.array(thing.matrix_world)
    size, off = np.linalg.norm(world[:3, 0]), {}
    for key in thing.data.shape_keys.key_blocks:
        p = np.array([v.co for v in key.data]) @ world[:3, :3].T + world[:3, 3]
        off[key.name] = float(np.abs(p / size - net["points"][MIDDLE if key.name == "Basis" else key.name]).max())
    where = np.array(frame.matrix_world)
    joints = max(float(np.abs((where @ np.array(b.matrix_local))[:3, 3] / np.linalg.norm(where[:3, 0]) - tables[b.name][0][:3, 3]).max()) for b in frame.data.bones)
    most = max(len(v.groups) for v in thing.data.vertices)
    triangles = len(thing.data.polygons)
    kind = path.stem.split("_")[2]
    print(f"## {path.name}: {triangles} triangles, {len(thing.data.vertices)} points, {len(frame.data.bones)} bones (off by {joints:.4f} cm), at most {most} bones a point, "
          f"morph targets off by {max(off.values()):.4f} cm: {', '.join(k for k in off if k != 'Basis')}", flush=True)
    if set(off) != {"Basis", *ENDS} or max(off.values()) > 0.01 or joints > 0.01 or most > 4 or triangles > MOST[kind] or len(frame.data.bones) != len(tables):
        raise ValueError(f"{path.name} is not what was to be written")


def pictures(work: pathlib.Path, to: pathlib.Path) -> None:
    from PIL import Image

    told = {"meshes": {}, "pictures": {}}
    for sex in SEXES:
        for kind, name in PICTURES.items():
            a = np.array(Image.open(work / f"soft_{sex}_{kind}.png"))
            if kind == "normal":
                a[..., 1] = 255 - a[..., 1]                       # the engine's green looks down
            Image.fromarray(a).save(to / f"T_Linen_{sex}_{name}.png")
            told["pictures"][f"T_Linen_{sex}_{name}"] = list(a.shape)
        for mesh in MESHES:
            told["meshes"][f"SKM_Linen_{mesh}_{sex}"] = {"file": f"SKM_Linen_{mesh}_{sex}.fbx", "there": (to / f"SKM_Linen_{mesh}_{sex}.fbx").is_file()}
    (to / "linen.json").write_text(json.dumps(told, indent=1), encoding="utf-8")
    print("##", json.dumps(told))


if __name__ == "__main__":
    if "--" in sys.argv:
        meshes(*(pathlib.Path(w) for w in sys.argv[sys.argv.index("--") + 1:][:2]))
    else:
        pictures(*(pathlib.Path(w) for w in sys.argv[1:3]))
