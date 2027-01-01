"""The robes' pictures in the inventory, from the finished meshes in the pictures written for them.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_robes_items.py --
    B <work folder> <out folder> [Slot ...] [look=Shell]     `<out>/items/T_Item_<base>.png`, 256 x 256, and `<out>/items/T_Grid_<base>.png`, as many cells
                                                broad and tall as the item takes in the bag (`game/Data/ItemBases.csv`), 128 points a cell

Lamps, lens and ground are those of every other item's picture (`player_gear_export.items`). What is the robes' own: the amice is shown whole,
of the handwraps one, held upright, and the coat's sleeves hang.
"""

from __future__ import annotations

import csv
import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import gear_look_robes as look  # noqa: E402
import gear_look_robesbare as bare  # noqa: E402
import player_gear_export as export  # noqa: E402

BASES = pathlib.Path(__file__).resolve().parents[2] / "game" / "Data" / "ItemBases.csv"
#: slot: (turned about the upright, leaned toward the eye) in degrees; how far the sleeves hang down
POSE = {"Head": (28, 24), "Shoulders": (22, 20), "Chest": (-20, 6), "Hands": (20, 4), "Belt": (-34, 24), "Pants": (-20, 6), "Boots": (38, 20)}
HANG = 34.0


def cells() -> dict:
    """{item base: (cells broad, cells tall)}."""
    with BASES.open(encoding="utf-8-sig", newline="") as file:
        return {row["Name"]: (int(row["CellsWide"]), int(row["CellsHigh"])) for row in csv.DictReader(file)}


def hung(at, by):
    """The coat with its arms turned down about the shoulders, softly from the armpit out."""
    broad, side, over = np.ptp(at[:, 0]), np.sign(at[:, 0]), np.abs(at[:, 0])
    joint, soft = 0.22 * broad / 2 * 0.9, 0.10 * broad
    top = at[(over > joint) & (over < joint + 0.05 * broad), 2].max() - 0.05 * broad
    t = np.clip((over - joint + soft / 2) / soft, 0, 1) * (at[:, 2] > at[:, 2].min() + 0.52 * np.ptp(at[:, 2]))
    a = math.radians(by) * t * t * (3 - 2 * t)
    dx, dz = over - joint, at[:, 2] - top
    return np.column_stack([side * (joint + dx * np.cos(a) + dz * np.sin(a)), at[:, 1], top - dx * np.sin(a) + dz * np.cos(a)])


def arms_down(shown, pieces: list) -> None:
    """Armor of stiff shells with its arms down, by the bones: hung as cloth is, its shells would bend."""
    import player_clothes_body as pb
    import player_clothes_worn as worn

    worn.POSES["as it hangs"] = worn.both("clavicle", worn.Y, 4) + worn.both("upperarm", worn.Y, HANG)
    frames = worn.frames_of(pb.body_now(shown.LINEN, "Man", export.MIDDLE), "as it hangs")
    for piece in pieces:
        if piece["slot"] == "Chest":
            piece["corners"] = worn.posed(piece["corners"], np.asarray(piece["weights"], float), frames)


def one_upright(at):
    """The left one of a pair on the arm, its long way upright, the hand below."""
    at = at - at.mean(0)
    way = np.linalg.svd(at, full_matrices=False)[2][0]
    way = way if way[2] > 0 else -way
    z = np.array((0, 0, 1.0))
    axis, c = np.cross(way, z), float(way @ z)
    k = np.array([[0, -axis[2], axis[1]], [axis[2], 0, -axis[0]], [-axis[1], axis[0], 0]])
    return at @ (np.eye(3) + k + k @ k / (1 + c)).T


def worn_as_written(look, work: pathlib.Path, to: pathlib.Path, sex: str, made: dict, sets: dict, slot: str):
    """One slot's net in the scene, each of its places in the pictures written for it: colour, roughness, metal and the relief."""
    import bpy

    net = export.joined(look, work, sex, made, sets, slot)
    thing = export.thing_of(f"{slot}", net)
    for n, place in enumerate(net["places"]):
        material = thing.data.materials[n]
        material.use_nodes, material.use_backface_culling = True, False
        nodes, links = material.node_tree.nodes, material.node_tree.links
        skin = next(node for node in nodes if node.type == "BSDF_PRINCIPLED")
        read = {}
        for kind in export.KINDS:
            node = nodes.new("ShaderNodeTexImage")
            node.image = bpy.data.images.load(str(to / f"{export.names(look, slot, sex, place, kind)}.png"))
            node.image.colorspace_settings.name = "sRGB" if kind == "Color" else "Non-Color"
            read[kind] = node
        links.new(read["Color"].outputs["Color"], skin.inputs["Base Color"])
        parts, turn, up = nodes.new("ShaderNodeSeparateColor"), nodes.new("ShaderNodeSeparateColor"), nodes.new("ShaderNodeCombineColor")
        links.new(read["Masks"].outputs["Color"], parts.inputs["Color"])
        links.new(parts.outputs["Green"], skin.inputs["Roughness"])
        links.new(parts.outputs["Blue"], skin.inputs["Metallic"])
        flip = nodes.new("ShaderNodeMath")                     # the engine's green looks down, Blender's up
        flip.operation, flip.inputs[0].default_value = "SUBTRACT", 1.0
        links.new(read["Normal"].outputs["Color"], turn.inputs["Color"])
        links.new(turn.outputs["Green"], flip.inputs[1])
        for name, socket in (("Red", turn.outputs["Red"]), ("Green", flip.outputs[0]), ("Blue", turn.outputs["Blue"])):
            links.new(socket, up.inputs[name])
        bent = nodes.new("ShaderNodeNormalMap")
        links.new(up.outputs["Color"], bent.inputs["Color"])
        links.new(bent.outputs["Normal"], skin.inputs["Normal"])
    return thing


def pictured(thing, first, pose, base, cells, to):
    """The two pictures of the thing with its points at `first`, turned and leaned by `pose`, in the lamps and lens of every other item's."""
    import blender_kit as kit
    import bpy

    scene = bpy.context.scene
    turn, lean = (math.radians(a) for a in pose)
    around = np.array(((math.cos(turn), -math.sin(turn), 0), (math.sin(turn), math.cos(turn), 0), (0, 0, 1)))
    toward = np.array(((1, 0, 0), (0, math.cos(lean), math.sin(lean)), (0, -math.sin(lean), math.cos(lean))))
    for name, wide, high, points in ((f"T_Item_{base}", 1, 1, 256), (f"T_Grid_{base}", *cells, 128)):
        at = first - (first.min(0) + first.max(0)) / 2
        at = at @ (toward @ around).T
        far = 2.6 * float(np.ptp(at, axis=0).max())
        size = far / (far + at[:, 1])
        x, z, shape = at[:, 0] * size, at[:, 2] * size, wide / high
        half = 0.5 * max(np.ptp(z), np.ptp(x) / shape) / 0.95                       # half the picture's height
        shift, k = ((x.min() + x.max()) / 2, (z.min() + z.max()) / 2), 0.5 * max(np.ptp(x), np.ptp(z)) / 47.0
        thing.data.vertices.foreach_set("co", at.astype(np.float32).ravel())
        thing.data.update()
        for old in [t for t in bpy.data.objects if t is not thing]:
            bpy.data.objects.remove(old)
        kit.background((0.30, 0.33, 0.40), 0.5)
        kit.lamp((-70 * k, -90 * k, 95 * k), (0, 0, 0), 55 * k, 60 * k * k, (1.0, 0.80, 0.55))
        kit.lamp((95 * k, 40 * k, -40 * k), (0, 0, 0), 60 * k, 42 * k * k, (0.50, 0.66, 1.0))
        kit.lamp((0, -160 * k, 10 * k), (0, 0, 0), 120 * k, 26 * k * k, (1.0, 0.92, 0.82))
        view = kit.camera((0, -far, 0), (0, 0, 0), 30)
        view.data.sensor_fit, view.data.angle_y = "VERTICAL", 2 * math.atan(half / far)
        view.data.clip_start, view.data.clip_end = far / 50, far * 4
        view.data.shift_x, view.data.shift_y = shift[0] / (2 * half), shift[1] / (2 * half)         # fitted by the height, the lens counts both by the height
        scene.render.image_settings.color_mode = "RGBA"
        kit.picture(to / "items" / f"{name}.png", (points * wide, points * high), look="None")
        print("ITEM", name, flush=True)


def main(words):
    import blender_kit as kit
    import bmesh
    import bpy

    asked = next((word[5:] for word in words if word.startswith("look=")), look.NAME)
    work, to, *only = (word for word in words if not word.startswith("look="))
    its = export.look_of(asked)
    work, to, broad = pathlib.Path(work), pathlib.Path(to), cells()
    (to / "items").mkdir(parents=True, exist_ok=True)
    for slot, base in its.ITEMS.items():
        if only and slot not in only:
            continue
        kit.fresh_scene()
        kit.use_graphics_card(128)
        scene = bpy.context.scene
        scene.render.film_transparent = True
        scene.view_settings.view_transform = "ACES 1.3"
        # the short handwraps end in a sleeve and lie in a bag as a stump: the picture shows the pair to below the elbow
        shown, where = (bare, to.with_name("robesbare")) if slot == "Hands" and its.NAME == look.NAME else (its, to)
        made = {export.MIDDLE: shown.pieces(work, "Man", export.MIDDLE)}
        stiff = bool(getattr(shown, "SHELLS", ()))
        if stiff and slot == "Chest":
            arms_down(shown, made[export.MIDDLE])
        thing = worn_as_written(shown, work, where, "Man", made, export.sets_of(shown, work, "Man", made[export.MIDDLE]), slot)
        if slot == "Hands":
            cut = bmesh.new()
            cut.from_mesh(thing.data)
            bmesh.ops.delete(cut, geom=[face for face in cut.faces if face.calc_center_median().x < 0.0], context="FACES")
            bmesh.ops.delete(cut, geom=[point for point in cut.verts if not point.link_faces], context="VERTS")
            cut.to_mesh(thing.data)
            cut.free()
        first = np.array([v.co for v in thing.data.vertices])
        first = hung(first, HANG) if slot == "Chest" and not stiff else one_upright(first) if slot == "Hands" else first
        if stiff and slot == "Shoulders":                                             # the pair moved together until three centimetres are between them
            first[:, 0] -= np.sign(first[:, 0]) * (np.abs(first[:, 0]).min() - 1.5)
        pictured(thing, first, POSE[slot], base, broad[base], to)


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:])
