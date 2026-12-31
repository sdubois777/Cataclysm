"""The clothes in colour in the dungeon's light: near, and as the game's camera sees them.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_clothes_look.py --
    B <work folder> <Sex>_<which> [front side back front:115 game_towards game_away ...] [pose=run_1] [size=0.6]

Writes <work folder>/look_<name>_<pose><view>.png. The nets are the game's own light ones with their own pictures
(`player_clothes_game.py`, `player_clothes_paint.py`); the light, the floor and the cameras are those the armour was
judged by (`player_cuirass_sheet.game_light`, `player_set_sheet`). `measure` below reads the brightness of each piece
from the game's camera: every piece is drawn once more in a colour of its own, to know which point is which.
"""

from __future__ import annotations

import pathlib
import sys

import bpy
import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import gear_stage  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_clothes_paint as paint  # noqa: E402
import player_cuirass_sheet as cuirass_sheet  # noqa: E402
import player_set_sheet as set_sheet  # noqa: E402
from mathutils import Vector  # noqa: E402

PIECES = "trousers", "shirt", "wraps", "cord"
SKIN = (0.30, 0.185, 0.13)
NEAR = {"front": ((0, -250), 45.0), "side": ((250, 0), 135.0), "back": ((0, 250), 215.0), "quarter": ((150, -200), 45.0)}


def soft(folder, sex):
    """`Gear_Soft` as the game draws it: both faces, threads cut out, shade in the hollows."""
    n = kit.Nodes("Gear_Soft")
    tree = n.tree

    def picture(name, plain):
        node = tree.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(folder / f"soft_{sex}_{name}.png"))
        if plain:
            node.image.colorspace_settings.name = "Non-Color"
        return node

    colour, normal, orm = picture("colour", False), picture("normal", True), picture("orm", True)
    turn = tree.nodes.new("ShaderNodeNormalMap")
    tree.links.new(normal.outputs[0], turn.inputs["Color"])
    parts = tree.nodes.new("ShaderNodeSeparateColor")
    tree.links.new(orm.outputs[0], parts.inputs[0])
    n.set(Base_Color=colour.outputs[0], Roughness=parts.outputs[1], Normal=turn.outputs[0], Alpha=n.math("GREATER_THAN", colour.outputs[1], 0.45))
    n.skin.inputs["Specular IOR Level"].default_value = 0.25
    return n.material


def dressed(folder, name, pose=""):
    """The body and the light nets on it, posed; answers {piece: object}."""
    sex, which = name.split("_", 1)
    body, game, places = pb.Body(folder, sex, which), dict(np.load(folder / f"game_{name}.npz")), dict(np.load(folder / f"places_{sex}.npz"))
    points = {piece: game[piece] for piece in PIECES}
    if pose:
        import player_clothes_worn as worn

        held, frames = np.load(folder / f"held_{sex}.npz"), worn.frames_of(body, pose)
        body.corners = worn.posed(body.corners, body.weights, frames)
        points = {piece: worn.posed(p, held[piece][game[f"{piece}_source"]], frames) for piece, p in points.items()}
        low = body.corners[:, 2].min()
        for p in (body.corners, *points.values()):
            p[:, 2] -= low
    skin = kit.Nodes("skin")
    skin.set(Base_Color=SKIN, Roughness=0.55)
    out = {"skin": kit.new_mesh("skin", body.corners, body.faces)}
    out["skin"].data.materials.append(skin.material)
    look = soft(folder, sex)
    for piece, p in points.items():
        t = bpy.data.meshes.new(piece)
        faces = game[f"{piece}_faces"]
        t.from_pydata(p.tolist(), [], faces.tolist())
        t.polygons.foreach_set("use_smooth", [True] * len(faces))
        layer = t.uv_layers.new(name="flat")
        layer.data.foreach_set("uv", paint.in_picture(places, game[f"{piece}_flat"]).ravel())
        t.materials.append(look)
        out[piece] = bpy.data.objects.new(piece, t)
        bpy.context.scene.collection.objects.link(out[piece])
    return out


def main(words):
    folder, name = pathlib.Path(words[0]), words[1]
    options = dict(w.split("=") for w in words if "=" in w)
    size, pose = float(options.get("size", 1.0)), options.get("pose", "").replace("_", " ")
    kit.fresh_scene()
    kit.use_graphics_card(64)
    things = dressed(folder, name, pose)
    aim = cuirass_sheet.game_light()
    data = bpy.data.lights.new("key", "SUN")                 # the inventory's key light, as in the armour's pictures
    data.color, data.angle = (1.0, 0.95, 0.88), np.radians(14.0)
    key = bpy.data.objects.new("key", data)
    bpy.context.scene.collection.objects.link(key)
    key.rotation_euler = Vector((0.5, 0.72, -0.48)).to_track_quat("-Z", "Y").to_euler()
    for view in [w for w in words[2:] if "=" not in w]:
        path = folder / f"look_{name}_{pose.replace(' ', '')}{view.replace(':', '')}.png"
        if view.startswith("game"):
            data.energy = 0.0
            set_sheet.game_view(aim, 800.0, set_sheet.TURNS[view.split("_")[1]])
            kit.picture(path, (3840, 2160), part=(0.43, 0.33, 0.57, 0.78))
            continue
        side, near = (view + ":").split(":")[:2]
        (x, y), sun = NEAR[side]
        aim(sun)
        data.energy = 0.8 * max(gear_stage.SUN) if side in ("front", "quarter") else 0.0
        if near:
            kit.camera((x * 0.6, y * 0.6, float(near) + 14), (0, 0, float(near)), 30.0)
            kit.picture(path, (int(900 * size), int(900 * size)))
        else:
            kit.camera((x, y, 104), (0, 0, 94), 40.0)
            kit.picture(path, (int(900 * size), int(1000 * size)))
    if "measure" in options:
        view = options["measure"]
        data.energy = 0.0
        set_sheet.game_view(aim, 800.0, set_sheet.TURNS[view])
        floor = bpy.data.objects["floor"]
        floor.hide_render = True
        bpy.context.scene.cycles.samples, bpy.context.scene.cycles.use_denoising = 4, False
        kit.background((0, 0, 0), 0.0)
        for k, thing in enumerate([things["skin"], things["shirt"], things["trousers"], things["wraps"], things["cord"]]):
            n = kit.Nodes(f"told {k}")
            n.set(Base_Color=(0, 0, 0), Emission_Color=((k + 1) & 1, (k + 1) >> 1 & 1, (k + 1) >> 2 & 1), Emission_Strength=1.0)
            thing.data.materials.clear()
            thing.data.materials.append(n.material)
        shown = bpy.context.scene.view_settings
        shown.look, shown.view_transform, shown.exposure = "None", "Raw", 0.0
        kit.picture(folder / f"told_{name}_{view}.png", (3840, 2160), part=(0.43, 0.33, 0.57, 0.78), look="None")


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:])
