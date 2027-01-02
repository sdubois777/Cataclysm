"""Writes the light body of Death's boss, its three levels, its 26 movements, the corpse it throws and the city bell for Unreal.

    blender --background --factory-startup --python light_export.py -- <light folder> <out folder> [body] [clips] [things] [<clip> ...]

Needs what `light_build.py` (body_0..2.npz, bones.json), `light_bake.py` (the pictures), `light_bell.py` (bell.npz) and
`light_moves.py` (moves/<clip>.npz) left in the light folder. The out folder is outside git: only what Unreal makes of it is kept.

    Abomination.fbx, Abomination_Second.fbx, Abomination_Third.fbx    the body on its bones, near to far
    Abomination_<Clip>.fbx                                            one movement each, bones only
    Abomination_clips.json                                            {clip: {seconds, rate, loops, hit}}
    Abomination_sockets.json                                          [{name, bone, at}], at in centimetres as the body stands
    Abomination_Thrown.fbx, Abomination_Bell.fbx                      two things without bones
    abomination_<set>_{colour,normal}.png                             the pictures of the three sets

In the body's FBX: the first UV is the picture's, the second says which face glows (u = its order, v = how strongly), the
third is 1 on cloth, hair and other sheets; the vertex colour is the tint (stored divided by six), its alpha the glow of the
eyes and of the chest's hole.
"""

from __future__ import annotations

import json
import shutil
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent), str(HERE)]
import blender_kit as kit  # noqa: E402
import bpy  # noqa: E402
import light_moves as lm  # noqa: E402

NAME = "Abomination"
SETS = ("dead_a", "dead_b", "head")
LEVELS = ("", "_Second", "_Third")
SHEETS = ("hipcloth", "cloth", "rope", "torn", "guts", "hair", "headhair")       # light_build.SHEETS, and the head's hair
ARMATURE = "Armature"            # THIS NAME ONLY: Unreal leaves out a node called Armature, and makes one more bone out of any other


def say(*words):
    print("LIGHT EXPORT:", *words, flush=True)


def write_fbx(path, what):
    """`what`: "body" (bones and skin), "moves" (bones and their keys) or "thing" (a mesh alone). The settings are those of voidling_export.py."""
    kinds = {"body": {"ARMATURE", "MESH"}, "moves": {"ARMATURE"}, "thing": {"MESH"}}[what]
    bpy.ops.export_scene.fbx(filepath=str(path), object_types=kinds, add_leaf_bones=False, bake_anim=what == "moves",
                             bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False, bake_anim_step=1, bake_anim_simplify_factor=0,
                             mesh_smooth_type="FACE", use_tspace=False, primary_bone_axis="Y", secondary_bone_axis="X",
                             armature_nodetype="NULL", axis_forward="-Z", axis_up="Y", use_mesh_modifiers=False, colors_type="LINEAR")


def skeleton(bones):
    """The bones, none of them turned at rest: each points along y, whichever way the limb goes."""
    made = bpy.data.objects.new(ARMATURE, bpy.data.armatures.new(ARMATURE))
    bpy.context.scene.collection.objects.link(made)
    bpy.context.view_layer.objects.active = made
    bpy.ops.object.mode_set(mode="EDIT")
    for b in bones:
        bone = made.data.edit_bones.new(b["name"])
        at = np.asarray(b["at"], float)
        bone.head, bone.tail, bone.roll = at, at + (0, 5, 0), 0
        if b["parent"]:
            bone.parent = made.data.edit_bones[b["parent"]]
    bpy.ops.object.mode_set(mode="OBJECT")
    for bone in made.pose.bones:
        bone.rotation_mode = "QUATERNION"
    return made


def mesh_of(name, q, sets=SETS):
    """A mesh with its two UVs, its tint and glow as vertex colour, its own normals and a material place for each set."""
    thing = kit.new_mesh(name, q["corners"], q["faces"].tolist())
    mesh = thing.data
    if len(mesh.polygons) != len(q["faces"]):
        raise SystemExit(f"Blender kept {len(mesh.polygons)} of {len(q['faces'])} triangles of {name}: what is counted by triangle would no longer fit")
    mesh.uv_layers.new(name="UVMap").data.foreach_set("uv", q["uv"].astype(np.float32).ravel())
    if "lit" in q:
        mesh.uv_layers.new(name="Lit").data.foreach_set("uv", q["lit"].astype(np.float32).ravel())
    if "stuff" in q:                                                 # a third UV: u = 1 on cloth, hair and other sheets, whose backs are seen as they are
        sheet = np.isin(q["stuff"], SHEETS).astype(np.float32)
        mesh.uv_layers.new(name="Sheet").data.foreach_set("uv", np.repeat(np.c_[sheet, np.zeros_like(sheet)], 3, 0).ravel())
    colour = mesh.color_attributes.new("Col", "FLOAT_COLOR", "POINT")
    glow = q["glow"] if "glow" in q else np.zeros(len(q["corners"]))
    colour.data.foreach_set("color", np.c_[q["tint"], glow].astype(np.float32).ravel())
    mesh.color_attributes.active_color = colour
    mesh.color_attributes.render_color_index = 0
    if "normal" in q:
        mesh.normals_split_custom_set_from_vertices(q["normal"].tolist())
    for n in sets:
        mesh.materials.append(kit.plain(f"{NAME.lower()}_{n}", (0.5, 0.5, 0.5)))
    if "set" in q:
        mesh.polygons.foreach_set("material_index", q["set"].astype(np.int32))
    return thing


def body(folder, out, bones, level):
    q = dict(np.load(folder / f"body_{level}.npz"))
    kit.fresh_scene()
    rig = skeleton(bones)
    thing = mesh_of(NAME + LEVELS[level], q)
    names = [b["name"] for b in bones]
    groups = [thing.vertex_groups.new(name=n) for n in names]
    for i, (which, how) in enumerate(zip(q["bone"].tolist(), q["weight"].tolist(), strict=True)):
        for k, w in zip(which, how, strict=True):
            if w > 0:
                groups[k].add([i], w, "ADD")
    thing.parent = rig
    thing.modifiers.new("Armature", "ARMATURE").object = rig
    path = out / f"{NAME}{LEVELS[level]}.fbx"
    write_fbx(path, "body")
    say("written", path.name, "triangles", len(thing.data.polygons), "corners", len(q["corners"]), "bones", len(rig.data.bones), "bytes", path.stat().st_size)


def keys_of(bones, made, loops):
    """For each bone and each picture what it does against its parent: a quaternion, a place and a size."""
    turn, place = made["turn"], made["place"]
    if loops:                                                        # a clip is as long as from its first key to its last: one that goes round ends with its first picture
        turn, place = np.concatenate([turn, turn[:1]]), np.concatenate([place, place[:1]])
    names = [b["name"] for b in bones]
    at = np.array([b["at"] for b in bones], float)
    size = np.cbrt(np.abs(np.linalg.det(turn)))                      # pictures x bones; 1 but for the corpse that is thrown away
    pure = turn / size[..., None, None]
    out = {}
    for k, b in enumerate(bones):
        if b["parent"]:
            p = names.index(b["parent"])
            local = np.einsum("fji,fjk->fik", pure[:, p], pure[:, k])
            where = np.einsum("fji,fj->fi", pure[:, p], place[:, k] - place[:, p]) / size[:, p, None] - (at[k] - at[p])
            big = size[:, k] / size[:, p]
        else:
            local, where, big = pure[:, k], place[:, k] - at[k], size[:, k]
        way = np.array([list(kit.Matrix(m.tolist()).to_quaternion()) for m in local])
        for f in range(1, len(way)):                                 # THE SAME TURN HAS TWO SIGNS: the nearer one, or the bone goes round the long way
            if way[f] @ way[f - 1] < 0:
                way[f] = -way[f]
        out[b["name"]] = (way, where, big)
    return out, len(turn)


def play(rig, bones, made, loops):
    """The movement as the skeleton's action, one key for each bone in each picture; says how many pictures."""
    scene = bpy.context.scene
    scene.render.fps = lm.FPS
    keys, n = keys_of(bones, made, loops)
    scene.frame_start, scene.frame_end = 0, n - 1
    rig.animation_data_clear()
    rig.animation_data_create()
    action = bpy.data.actions.new("moves")
    rig.animation_data.action = action
    frames = np.arange(n, dtype=np.float32)
    for name, (way, where, big) in keys.items():
        sized = not np.allclose(big, 1, atol=1e-6)
        for path, values in (("rotation_quaternion", way), ("location", where)) + ((("scale", np.repeat(big[:, None], 3, 1)),) if sized else ()):
            for index in range(values.shape[1]):
                curve = action.fcurve_ensure_for_datablock(rig, f'pose.bones["{name}"].{path}', index=index)
                curve.keyframe_points.add(n)
                curve.keyframe_points.foreach_set("co", np.c_[frames, values[:, index]].astype(np.float32).ravel())
                curve.keyframe_points.foreach_set("interpolation", [1] * n)          # LINEAR
                curve.update()
    return n


def clips(folder, out, bones, names):
    kit.fresh_scene()
    rig = skeleton(bones)
    table = {}
    for name in names:
        seconds, loops, blow, _ = lm.CLIPS[name]
        made = np.load(folder / "moves" / f"{name}.npz")
        n = play(rig, bones, made, loops)
        if abs((n - 1) / lm.FPS - seconds) > 1e-6:
            raise SystemExit(f"{name} has {n} pictures, which is {(n - 1) / lm.FPS:.3f} s and not its {seconds} s")
        path = out / f"{NAME}_{name}.fbx"
        write_fbx(path, "moves")
        table[name] = {"seconds": seconds, "rate": lm.FPS, "loops": bool(loops), "hit": blow}
        say("written", path.name, "pictures", n, "bytes", path.stat().st_size)
    return table


def thrown(folder, bones):
    """The corpse that is torn out of the right shoulder, lying, its middle at the origin: its long side along x, its flat side down.
    It is the skin the body carries of it, so the side that lay against the shoulder is open."""
    q = dict(np.load(folder / "body_0.npz"))
    names = [b["name"] for b in bones]
    mine = [k for k, b in enumerate(bones) if b["name"] == lm.THROWN or b["parent"] == lm.THROWN]
    main = q["bone"][np.arange(len(q["corners"])), q["weight"].argmax(1)]
    keep = np.isin(main, mine)
    faces = q["faces"][keep[q["faces"]].all(1)]
    used = np.unique(faces)
    new = np.full(len(q["corners"]), -1)
    new[used] = np.arange(len(used))
    x = q["corners"][used]
    x = x - x.mean(0)
    _, _, axes = np.linalg.svd(x, full_matrices=False)               # longest side first, flattest last
    if np.linalg.det(axes) < 0:
        axes[2] = -axes[2]
    which = keep[q["faces"]].all(1)
    x = x @ axes.T
    x = x - (x.min(0) + x.max(0)) / 2                                # the game lifts it by its bounds: their middle is the origin
    out = dict(corners=x, faces=new[faces], uv=q["uv"][which], tint=q["tint"][used], normal=q["normal"][used] @ axes.T, set=q["set"][which], stuff=q["stuff"][which])
    assert lm.THROWN in names
    return out


def things(folder, out, bones):
    for title, q, sets in (("Thrown", thrown(folder, bones), SETS), ("Bell", dict(np.load(folder / "bell.npz")), ("bell",))):
        kit.fresh_scene()
        thing = mesh_of(f"{NAME}_{title}", q, sets)
        path = out / f"{NAME}_{title}.fbx"
        write_fbx(path, "thing")
        low, high = q["corners"].min(0), q["corners"].max(0)
        say("written", path.name, "triangles", len(thing.data.polygons), "from", np.round(low).tolist(), "to", np.round(high).tolist(), "bytes", path.stat().st_size)


def main():
    folder, out, *asked = sys.argv[sys.argv.index("--") + 1:]
    folder, out = Path(folder), Path(out)
    out.mkdir(parents=True, exist_ok=True)
    saved = json.load(open(folder / "bones.json"))
    bones = saved["bones"]
    parts = [a for a in asked if a in ("body", "clips", "things")] or ["body", "clips", "things"]
    names = [a for a in asked if a in lm.CLIPS] or list(lm.CLIPS)
    if "body" in parts:
        for level in range(3):
            body(folder, out, bones, level)
        at = {b["name"]: b["at"] for b in bones}                     # with each socket where its bone stands, so that the import can prove the axes
        json.dump([s | {"bone_at": at[s["bone"]]} for s in saved["sockets"]], open(out / f"{NAME}_sockets.json", "w"), indent=1)
        for n in SETS:
            for kind in ("colour", "normal"):
                shutil.copyfile(folder / f"{n}_{kind}.png", out / f"{NAME.lower()}_{n}_{kind}.png")
        say("written", f"{NAME}_sockets.json", len(saved["sockets"]), "sockets, and", 2 * len(SETS), "pictures")
    if "clips" in parts:
        table = clips(folder, out, bones, names)
        path = out / f"{NAME}_clips.json"
        before = json.load(open(path)) if path.exists() else {}
        json.dump({n: (before | table)[n] for n in lm.CLIPS if n in before | table}, open(path, "w"), indent=1)
        say("written", path.name, len(before | table), "of", len(lm.CLIPS), "movements")
    if "things" in parts:
        things(folder, out, bones)
    say("done")


if __name__ == "__main__":
    main()
