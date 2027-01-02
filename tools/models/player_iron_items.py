"""The iron set's pictures in the inventory, from the finished meshes in the pictures written for the game.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_iron_items.py --
    B <work folder> <out folder> [Slot ...] [condition=0.8]     `<out>/items/T_Item_<base>.png` and `T_Grid_<base>.png`, as `player_robes_items.py` has them

ONE PICTURE FOR EACH BASE, drawn at condition 0.8 with the steps of the game's own wear (`player_iron_real.as_the_game`): a well kept piece. A picture for
each quality would be five times as many. The arms hang, of the gauntlets one is shown in the leather glove the game draws the hand as, of the shoulders
the one with the beast, the boots stand beside each other.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import gear_look_iron as look  # noqa: E402
import player_clothes_worn as pw  # noqa: E402
import player_gear_export as export  # noqa: E402
import player_iron_real as real  # noqa: E402
import player_robes_items as drawn  # noqa: E402

#: slot: (turned about the upright, leaned toward the eye) in degrees
POSE = {"Head": (30, 6), "Shoulders": (-62, 26), "Chest": (-20, 6), "Hands": (305, 4), "Belt": (-30, 20), "Pants": (-20, 6), "Boots": (38, 20)}


def hanging(net):
    """The breastplate with its arms down, moved by its own weights."""
    pw.POSES["hang"] = pw.both("upperarm", pw.Y, 30)
    return pw.posed(net["points"][export.MIDDLE], net["weights"], pw.frames_of(look.body("Man", export.MIDDLE), "hang"))


def glove(slot: str, side: int):
    """The skin of one hand in the cover's leather, as the game draws it under the gauntlet's plates."""
    import bpy

    body = look.body("Man", export.MIDDLE)
    faces = body.faces[(real.place_of(body, body.faces) == slot) & (body.corners[body.faces].mean(axis=1)[:, 0] * side > 0)]
    used, corners = np.unique(faces, return_inverse=True)
    mesh = bpy.data.meshes.new("glove")
    mesh.from_pydata(body.corners[used].tolist(), [], corners.reshape(-1, 3).tolist())
    mesh.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
    (colour, rough), leather = look.COVERS[slot], bpy.data.materials.new("glove")
    leather.use_nodes = True
    skin = next(node for node in leather.node_tree.nodes if node.type == "BSDF_PRINCIPLED")
    skin.inputs["Base Color"].default_value, skin.inputs["Roughness"].default_value = (*colour, 1.0), rough
    mesh.materials.append(leather)
    thing = bpy.data.objects.new("glove", mesh)
    bpy.context.scene.collection.objects.link(thing)
    return thing


def main(words):
    import blender_kit as kit
    import bmesh
    import bpy

    options = dict(word.split("=", 1) for word in words if "=" in word)
    work, to, *only = (word for word in words if "=" not in word)
    work, to, cells = pathlib.Path(work), pathlib.Path(to), drawn.cells()
    (to / "items").mkdir(parents=True, exist_ok=True)
    for slot, base in look.ITEMS.items():
        if only and slot not in only:
            continue
        kit.fresh_scene()
        kit.use_graphics_card(128)
        bpy.context.scene.render.film_transparent = True
        bpy.context.scene.view_settings.view_transform = "ACES 1.3"
        made = {export.MIDDLE: look.pieces(work, "Man", export.MIDDLE)}
        sets = export.sets_of(look, work, "Man", made[export.MIDDLE])
        net = export.joined(look, work, "Man", made, sets, slot)
        thing = export.thing_of(slot, net)
        for n, place in enumerate(net["places"]):
            files = {ours: to / f"{export.names(look, slot, 'Man', place, theirs)}.png" for ours, theirs in (("colour", "Color"), ("normal", "Normal"), ("orm", "Masks"), ("wear", "Wear"))}
            thing.data.materials[n] = real.as_the_game(files, place == "Gear_Soft", float(options.get("condition", 0.8)), written=True, places="UVMap")
        if slot in ("Hands", "Shoulders"):                                            # the left one of the pair
            cut = bmesh.new()
            cut.from_mesh(thing.data)
            bmesh.ops.delete(cut, geom=[face for face in cut.faces if face.calc_center_median().x < 0.0], context="FACES")
            bmesh.ops.delete(cut, geom=[point for point in cut.verts if not point.link_faces], context="VERTS")
            cut.to_mesh(thing.data)
            cut.free()
        if slot == "Hands":
            hand = glove(slot, 1)
            bpy.ops.object.select_all(action="DESELECT")
            thing.select_set(True)
            hand.select_set(True)
            bpy.context.view_layer.objects.active = thing
            bpy.ops.object.join()
        first = np.array([v.co for v in thing.data.vertices])
        first = hanging(net) if slot == "Chest" else drawn.one_upright(first) if slot == "Hands" else first
        pose = tuple(float(options.get(name, usual)) for name, usual in zip(("turn", "lean"), POSE[slot], strict=True))
        drawn.pictured(thing, first, pose, base, cells[base], to)


if __name__ == "__main__" and "--" in sys.argv:
    main(sys.argv[sys.argv.index("--") + 1:])
