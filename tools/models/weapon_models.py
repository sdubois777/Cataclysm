"""The player's weapons: baked, photographed and written for the game.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/weapon_models.py --
    B make <folder> [row names]          each weapon's light model and its three pictures (`weapon_kit.Weapon.made`)
    B near <folder> <out> [row names]    the whole weapon from the side, and its hilt or head near, on the stage of `gear_stage.py`
         both take `condition=0` to `condition=1`, 0.6 without it
    B game <folder> <out> [row names]    all of them side by side from the game's camera, 8 m away, beside a person
    B items <folder> <out> [row names]   the inventory's pictures, 256 x 256 with a transparent ground: `T_Item_<row name>.png`
    python tools/models/weapon_models.py sheet <out> <file> [row names]    one sheet of all that (no Blender)

The recipes are in `weapon_recipes.py`. No picture of a weapon is painted by hand: a change of a recipe makes them all anew.
"""

from __future__ import annotations

import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))


def stage():
    """The calibrated light. `gear_stage` takes its floor's unevenness from the armour's sheet, which this branch does not have."""
    import types

    try:
        import player_cuirass_sheet  # noqa: F401
    except ImportError:
        sys.modules["player_cuirass_sheet"] = types.SimpleNamespace(clouded=clouded)
    import gear_stage

    return gear_stage.light(), gear_stage


def clouded(material, colour, rough, metal, strength, grain=0.35):
    """A plain material made uneven, for the floor."""
    nodes, links = material.node_tree.nodes, material.node_tree.links
    skin = next(node for node in nodes if node.type == "BSDF_PRINCIPLED")
    noise, mix = nodes.new("ShaderNodeTexNoise"), nodes.new("ShaderNodeMix")
    links.new(nodes.new("ShaderNodeTexCoord").outputs["Object"], noise.inputs["Vector"])
    noise.inputs["Scale"].default_value, noise.inputs["Detail"].default_value = grain, 8.0
    mix.data_type = "RGBA"
    mix.inputs["A"].default_value = (*[c * (1 - strength) for c in colour], 1)
    mix.inputs["B"].default_value = (*[c * (1 + strength) for c in colour], 1)
    links.new(noise.outputs[0], mix.inputs["Factor"])
    links.new(mix.outputs["Result"], skin.inputs["Base Color"])
    return material


def is_shield(name):
    return name.startswith("Weapon_Shield")


#: A bag's pictures are one for each base, whatever the item's quality: a little better than a superb one (`gear_look_iron`'s are too).
IN_THE_BAG = 0.8


def worn(folder, name, condition=IN_THE_BAG):
    """The light model with its pictures, as the game draws it at a condition (0 beaten to 1 pristine)."""
    import blender_kit as kit
    import bpy

    bpy.ops.object.select_all(action="DESELECT")
    bpy.ops.import_scene.fbx(filepath=str(folder / f"{name}.fbx"), use_custom_normals=True)
    thing = bpy.context.selected_objects[0]
    bpy.context.view_layer.objects.active = thing
    if is_shield(name):                                               # its outer face is +Y in the game, and the camera stands at -Y
        thing.rotation_mode = "XYZ"
        thing.rotation_euler.z += math.pi
    elif name.startswith("Weapon_Fist"):                              # the back of the hand to the camera, the fingers up
        thing.matrix_world = kit.Matrix(((0, 0, -1, 0), (1, 0, 0, 0), (0, -1, 0, 0), (0, 0, 0, 1))) @ thing.matrix_world
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    thing.data.materials.clear()
    if (folder / f"{name}_wear.png").is_file():
        import weapon_surface

        thing.data.materials.append(weapon_surface.as_the_game(folder, name, condition))
        return thing
    n = kit.Nodes(name)                                               # a weapon of before 2027: three pictures, and the same at every condition

    def picture(kind):
        node = n.tree.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(folder / f"{name}_{kind}.png"))
        node.image.colorspace_settings.name = "sRGB" if kind == "colour" else "Non-Color"
        return node.outputs[0]

    parts = n.tree.nodes.new("ShaderNodeSeparateColor")
    n.tree.links.new(picture("orm"), parts.inputs[0])
    flip = n.tree.nodes.new("ShaderNodeSeparateColor")
    n.tree.links.new(picture("normal"), flip.inputs[0])
    back = n.tree.nodes.new("ShaderNodeCombineColor")
    for k in range(3):
        n.put(back.inputs[k], n.math("SUBTRACT", 1.0, flip.outputs[1]) if k == 1 else flip.outputs[k])
    normal = n.tree.nodes.new("ShaderNodeNormalMap")
    n.tree.links.new(back.outputs[0], normal.inputs["Color"])
    n.set(Base_Color=picture("colour"), Roughness=parts.outputs[1], Metallic=parts.outputs[2], Normal=normal.outputs[0])
    thing.data.materials.append(n.material)
    return thing


def span(thing):
    at = np.array([v.co for v in thing.data.vertices])
    return at.min(0), at.max(0)


#: Known by what is at the far end, and not by a hilt.
HAFTED = ("Axe", "Greataxe", "Warhammer", "Spear", "Staff", "Wand", "Shield", "Crossbow", "Two")

#: In the inventory's picture a long haft runs out of the lower corner after so many cm: whole, a spear is a line and a hammer's head a dot.
HEAD_ONLY = {"Spear": 105.0, "Greataxe": 100.0, "Warhammer": 90.0}

#: A model of ours has 6,000 to 15,000 triangles.
FEWEST = 6500


def make(folder, names):
    import weapon_kit
    from weapon_fists import RECIPES as FISTS
    from weapon_recipes_far import RECIPES
    from weapon_shots import RECIPES as SHOTS

    RECIPES = {**RECIPES, **FISTS, **SHOTS}

    for name in names or RECIPES:
        recipe, size = RECIPES[name]
        weapon = weapon_kit.Weapon(name, recipe(), size)
        # A PLAIN WEAPON OF FEW PARTS HAS TRIANGLES TO SPARE, so its lines lie closer and its round parts are rounder.
        if (few := FEWEST / weapon.triangles()) > 1 and name not in SHOTS:       # of an arrow there are dozens at once
            before = weapon_kit.ROWS, weapon_kit.ROUND
            weapon_kit.ROWS, weapon_kit.ROUND = before[0] / few ** 0.6, before[1] * few ** 0.6
            weapon = weapon_kit.Weapon(name, recipe(), size)
            weapon_kit.ROWS, weapon_kit.ROUND = before
        weapon.made(folder)


def near(folder, out, names, condition=0.6):
    """The weapon stands before the dark wall, its flat to the camera; the sun comes from the left above."""
    import blender_kit as kit
    import bpy

    for name in names:
        kit.fresh_scene()
        kit.use_graphics_card(64)
        aim, gear = stage()
        aim(35.0)
        bpy.data.objects["floor"].visible_camera = False
        thing = worn(folder, name, condition)
        low, high = span(thing)
        long = high[2] - low[2]
        up = max(100.0, long / 2 + 12.0)                              # all of it above the floor, which throws a shadow though it is not seen
        lift = up - (low[2] + high[2]) / 2
        thing.location = (-(low[0] + high[0]) / 2, 0, lift)
        # LYING: the picture is wide, so the weapon is turned a quarter in the picture instead of the camera's frame
        along, across = (high[0] - low[0], long) if is_shield(name) else (long, high[0] - low[0])
        view = kit.camera((0, -900, up), (0, 0, up), 2 * math.degrees(math.atan(0.53 * max(along, across * 1500 / 370) / 900)))
        if not is_shield(name):
            view.rotation_euler.rotate_axis("Z", math.radians(-90))
        kit.picture(out / f"side_{name}.png", (1500, 380), look=gear.LOOK)
        part = min(48.0 if long > 120 else 30.0 if long > 50 else 20.0, long)
        middle = (low[2] + 0.5 * part if long > 50 else 0.5 * (low[2] + high[2])) + lift
        if name.split("_")[1] in HAFTED:
            part = min(1.35 * max(high[0] - low[0], 0.30 * long), 60.0)
            middle = high[2] - 0.45 * part + lift
        kit.camera((-170, -420, middle + 60), (0.0, 0, middle), 2 * math.degrees(math.atan(0.56 * part / 457)))
        kit.picture(out / f"hilt_{name}.png", (620, 620), look=gear.LOOK)
        print("NEAR", name, flush=True)


def game(folder, out, names, word="game", condition=0.6):
    """From the game's camera, eight metres away, one weapon beside the other, each upright in an unseen hand 100 cm high, with a person."""
    import blender_kit as kit

    kit.fresh_scene()
    kit.use_graphics_card(96)
    _, gear = stage()
    kit.person(place=(0, 0, 0))
    step = 62.0
    for k, name in enumerate(names):
        thing = worn(folder, name, condition)
        side = -(k // 2 + 1) if k % 2 else k // 2 + 1
        thing.location = (step * side, 0, 105)
        thing.rotation_euler = (math.radians(-38), 0, 0)               # leaning away, so that the camera sees its flat
    kit.game_camera(800, (0, 0, 90))
    wide = min(1.0, (step * (len(names) + 2)) / 1600)
    kit.picture(out / f"{word}.png", (1920, 1080), part=(0.5 - wide / 2, 0.24, 0.5 + wide / 2, 0.84), look=gear.LOOK)


def items(folder, out, names):
    """The inventory's pictures: from lower left to upper right, a warm light, a cool edge, no ground."""
    import blender_kit as kit
    import bpy

    for name in names:
        kit.fresh_scene()
        kit.use_graphics_card(128)
        scene = bpy.context.scene
        scene.render.film_transparent = True
        scene.view_settings.view_transform = "ACES 1.3"
        thing = worn(folder, name)
        low, high = span(thing)
        if part := HEAD_ONLY.get(name.split("_")[1]):
            low[2] = high[2] - part
        middle = (low + high) / 2
        at = np.array([v.co for v in thing.data.vertices]) - middle
        # A LONG THIN THING LEANS AWAY from the eye with its far end, so that its hilt or head is large enough to be known at 96 dots
        lean = math.acos(np.clip(2.6 * (high[0] - low[0]) / (high[2] - low[2]), 0.62, 1.0))
        turn = math.radians(45)
        first = np.array(((1, 0, 0), (0, math.cos(lean), math.sin(lean)), (0, -math.sin(lean), math.cos(lean))))    # its tip goes back (+Y)
        if is_shield(name):                                           # it stands, a little turned, so that its curve shows
            turn, side = math.radians(10), math.radians(-30)
            first = np.array(((math.cos(side), -math.sin(side), 0), (math.sin(side), math.cos(side), 0), (0, 0, 1)))
        around = np.array(((math.cos(turn), 0, math.sin(turn)), (0, 1, 0), (-math.sin(turn), 0, math.cos(turn))))
        at = at @ (around @ first).T
        far = 2.3 * (high[2] - low[2])
        size = far / (far + at[:, 1])                                 # as the lens sees it
        x, z = at[:, 0] * size, at[:, 2] * size
        seen = np.array([v.co.z for v in thing.data.vertices]) >= low[2] - 1.0
        if not seen.all():                                            # the corner is where the cut lies, and not the last seen line of the light model
            x, z = np.append(x[seen], -math.sin(turn) * part / 2 * math.cos(lean)), np.append(z[seen], -math.cos(turn) * part / 2 * math.cos(lean))
        half = 0.5 * max(np.ptp(x), np.ptp(z)) / 0.97
        shift = ((x.min() + x.max()) / 2, (z.min() + z.max()) / 2)
        k = half / 50.0
        thing.data.vertices.foreach_set("co", at.astype(np.float32).ravel())
        thing.data.update()
        kit.background((0.30, 0.33, 0.40), 0.5)
        kit.lamp((-70 * k, -90 * k, 95 * k), (0, 0, 0), 55 * k, 60 * k * k, (1.0, 0.80, 0.55))
        kit.lamp((95 * k, 40 * k, -40 * k), (0, 0, 0), 60 * k, 42 * k * k, (0.50, 0.66, 1.0))
        kit.lamp((0, -160 * k, 10 * k), (0, 0, 0), 120 * k, 26 * k * k, (1.0, 0.92, 0.82))
        # BARE METAL SHOWS WHAT STANDS OPPOSITE: a large pale sheet lies where the eye sees it in the flat of the blade, a little aside, so it fades along it
        flat = around @ first @ np.array((0.0, -1.0, 0.0))
        seen = 2 * -flat[1] * flat - np.array((0.0, -1.0, 0.0))
        seen = seen + np.array((-0.16, 0.0, 0.10))
        kit.lamp(tuple(170 * k * seen / np.linalg.norm(seen)), (0, 0, 0), 95 * k, 22 * k * k, (1.0, 0.93, 0.84))
        view = kit.camera((0, -far, 0), (0, 0, 0), 2 * math.degrees(math.atan(half / far)))
        view.data.shift_x, view.data.shift_y = shift[0] / (2 * half), shift[1] / (2 * half)
        scene.render.image_settings.color_mode = "RGBA"
        kit.picture(out / f"T_Item_{name}.png", (256, 256), look="None")
        print("ITEM", name, flush=True)


def sheet(out, file, names):
    from PIL import Image, ImageDraw, ImageFont

    font = ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 22)
    rows = []
    for name in names:
        row = Image.new("RGB", (1500 + 380 + 200, 380), (24, 22, 21))
        row.paste(Image.open(out / f"side_{name}.png").convert("RGB"), (0, 0))
        row.paste(Image.open(out / f"hilt_{name}.png").convert("RGB").resize((380, 380), Image.LANCZOS), (1500, 0))
        cell = Image.new("RGB", (112, 112), (70, 52, 30))
        cell.paste((20, 19, 18), (4, 4, 108, 108))
        item = Image.open(out / f"T_Item_{name}.png").convert("RGBA").resize((96, 96), Image.LANCZOS)
        cell.paste(item, (8, 8), item)
        row.paste(cell, (1880 + 44, 134))
        ImageDraw.Draw(row).text((12, 6), name.removeprefix("Weapon_").replace("_", " "), font=font, fill=(225, 205, 170))
        rows.append(row)
    for word in ("game", "beside"):
        if (out / f"{word}.png").is_file():
            one = Image.open(out / f"{word}.png").convert("RGB")
            rows.append(one)
    wide = max(r.width for r in rows)
    whole = Image.new("RGB", (wide, sum(r.height + 6 for r in rows)), (12, 11, 11))
    y = 0
    for row in rows:
        whole.paste(row, (0, y))
        y += row.height + 6
    whole.save(file)
    print("SHEET", file, whole.size)


def main():
    words = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else sys.argv[1:]
    what, folder, *rest = words
    folder = pathlib.Path(folder).resolve()
    state = [float(word.partition("=")[2]) for word in rest if word.startswith("condition=")]
    rest = [word for word in rest if not word.startswith("condition=")]
    if what == "make":
        make(folder, rest)
        return
    out, *names = rest
    out = pathlib.Path(out).resolve()
    if not names:
        names = [file.stem.removesuffix("_colour") for file in sorted((out if what == "sheet" else folder).glob("*_colour.png"))]
    if what == "sheet":
        sheet(folder, out, names)
        return
    out.mkdir(parents=True, exist_ok=True)
    if what == "beside":
        game(folder, out, names, "beside", *state)
    else:
        {"near": near, "game": game, "items": items}[what](folder, out, names, **({"condition": state[0]} if state and what != "items" else {}))


if __name__ == "__main__":
    main()
