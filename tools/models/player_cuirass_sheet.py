"""The cuirass with its ornament, in colour and in the game's light, as pictures.

    python blender_slot.py --geometry --background --factory-startup --python tools/models/player_cuirass_sheet.py -- <folder> places
    python tools/models/cuirass_ornament.py <folder>                      (the pictures a material reads; no Blender)
    python blender_slot.py --background --factory-startup --python tools/models/player_cuirass_sheet.py -- <folder> crests
    python blender_slot.py --background --factory-startup --python tools/models/player_cuirass_sheet.py -- <folder> cuirass <crest>
    python tools/models/player_cuirass_sheet.py <folder> crests|cuirass <the sheet to write>          (joins them; no Blender)

The folder lies outside the repository. `places` writes the body's places, which the ornament is laid out on. `crests`
photographs the breast three times, once with each crest; `cuirass` photographs the finished piece: front and side from
1.5 m, a border enlarged, and the whole armour from the game's camera at 8 m and at 5 m.

THE LIGHT IS THE DUNGEON'S, as `gear_stage` fitted it to a film of the game: the sun at its 45 degrees, a sky that is a
little cool, and a floor that reads 70 of 255 in the sun. The numbers are there and nowhere else.
"""

from __future__ import annotations

import json
import math
import os
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import dungeon_light  # noqa: E402
import player_armour  # noqa: E402
import player_armour_sheet  # noqa: E402
import player_body  # noqa: E402

#: kind: (colour, roughness, metal, how strongly clouds darken and lighten it)
# The metals' colours follow `ornament.IRON` and `ornament.GOLD` (painted anew on 2026-12-31 for the fitted stage). THE RED
# CLOTH is old dark oxblood: its first colour (0.085, 0.011, 0.009) read salmon, (165, 65, 60), in the game's sun.
OXBLOOD = (0.032, 0.0030, 0.0020)
LOOKS = {"plate": ((0.105, 0.097, 0.088), 0.6, 1.0, 0.25), "rim": ((0.113, 0.104, 0.094), 0.5, 1.0, 0.3), "rivet": ((0.135, 0.125, 0.113), 0.52, 1.0, 0.3),
         "buckle": ((0.17, 0.14, 0.11), 0.52, 1.0, 0.3), "strap": ((0.030, 0.017, 0.010), 0.62, 0.0, 0.5), "coat": (OXBLOOD, 0.92, 0.0, 0.6),
         "cloth": (OXBLOOD, 0.92, 0.0, 0.6), "mail": ((0.043, 0.040, 0.037), 0.6, 0.9, 0.6), "hose": ((0.028, 0.024, 0.020), 0.9, 0.0, 0.4), "leather": ((0.026, 0.016, 0.010), 0.6, 0.0, 0.5),
         "skin": ((0.42, 0.26, 0.19), 0.6, 0.0, 0.1)}
GOLD, STEEL = (0.64, 0.28, 0.064), (0.30, 0.29, 0.28)      # the ornament's old gold as its pictures show it: buckles and bosses without a picture


def trial() -> dict:
    """OTHER METALS ON TRIAL, without painting a picture anew: the environment's `CATACLYSM_GEAR_TRIAL`, such as
    `gold=0.8,0.62,0.42;iron=0.75,0.68,0.6;gold_rough=0.08;iron_rough=0.1`, says what the gold's and the iron's own colour
    are multiplied by and what is added to their roughness. Only for looking: what is found goes into `ornament.GOLD` and
    `ornament.IRON` and the pictures are painted again."""
    import os

    said = {"gold": (1.0, 1.0, 1.0), "iron": (1.0, 1.0, 1.0), "gold_rough": 0.0, "iron_rough": 0.0}
    for word in filter(None, os.environ.get("CATACLYSM_GEAR_TRIAL", "").split(";")):
        name, value = word.split("=")
        said[name] = tuple(float(c) for c in value.split(",")) if "," in value else float(value)
    return said


def clouded(material, colour, rough, metal, strength, grain=0.35):
    """A plain material made uneven: clouds darken and lighten it, change its roughness and dent it a little."""
    import bpy  # noqa: F401

    nodes, links = material.node_tree.nodes, material.node_tree.links
    skin = next(node for node in nodes if node.type == "BSDF_PRINCIPLED")
    place = nodes.new("ShaderNodeTexCoord")
    clouds, fine = nodes.new("ShaderNodeTexNoise"), nodes.new("ShaderNodeTexNoise")
    clouds.inputs["Scale"].default_value, clouds.inputs["Detail"].default_value = grain, 8.0
    fine.inputs["Scale"].default_value, fine.inputs["Detail"].default_value = grain * 14, 4.0
    for noise in (clouds, fine):
        links.new(place.outputs["Object"], noise.inputs["Vector"])
    mix = nodes.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    mix.inputs["A"].default_value = (*[c * (1 - strength) for c in colour], 1)
    mix.inputs["B"].default_value = (*[c * (1 + strength) for c in colour], 1)
    links.new(clouds.outputs[0], mix.inputs["Factor"])
    links.new(mix.outputs["Result"], skin.inputs["Base Color"])
    spread = nodes.new("ShaderNodeMapRange")
    spread.inputs["To Min"].default_value, spread.inputs["To Max"].default_value = rough - 0.12, rough + 0.12
    links.new(clouds.outputs[0], spread.inputs["Value"])
    links.new(spread.outputs["Result"], skin.inputs["Roughness"])
    skin.inputs["Metallic"].default_value = metal
    bump = nodes.new("ShaderNodeBump")
    bump.inputs["Distance"].default_value, bump.inputs["Strength"].default_value = 0.015, 0.4
    links.new(fine.outputs[0], bump.inputs["Height"])
    links.new(bump.outputs["Normal"], skin.inputs["Normal"])
    return material


def pictured(name, folder, prefix, low, high):
    """A material that reads the three pictures `ornament.pictures` wrote; the height dents it by real millimetres."""
    import bpy

    material = bpy.data.materials.new(name)
    material.use_nodes = True
    material.use_backface_culling = False
    nodes, links = material.node_tree.nodes, material.node_tree.links
    skin = next(node for node in nodes if node.type == "BSDF_PRINCIPLED")
    read = {}
    for kind in ("colour", "surface", "height"):
        node = nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(folder / f"{prefix}_{kind}.png"))
        node.image.colorspace_settings.name = "sRGB" if kind == "colour" else "Non-Color"
        node.interpolation = "Cubic"
        read[kind] = node
    parts = nodes.new("ShaderNodeSeparateColor")
    links.new(read["surface"].outputs["Color"], parts.inputs["Color"])
    links.new(parts.outputs["Red"], skin.inputs["Metallic"])
    tried = trial()
    if os.environ.get("CATACLYSM_GEAR_TRIAL"):       # the surface's blue says where the gold is, its red where metal is
        def mix(a, b, share, kind="MIX"):
            node = nodes.new("ShaderNodeMix")
            node.data_type, node.blend_type = "RGBA", kind
            for socket, value in (("A", a), ("B", b), ("Factor", share)):
                if isinstance(value, (tuple, float)):
                    node.inputs[socket].default_value = (*value, 1.0) if isinstance(value, tuple) else value
                else:
                    links.new(value, node.inputs[socket])
            return node.outputs["Result"]

        metal = mix((1.0, 1.0, 1.0), mix(tried["iron"], tried["gold"], parts.outputs["Blue"]), parts.outputs["Red"])
        links.new(mix(read["colour"].outputs["Color"], metal, 1.0, "MULTIPLY"), skin.inputs["Base Color"])
        more = mix((tried["iron_rough"],) * 3, (tried["gold_rough"],) * 3, parts.outputs["Blue"])
        add = nodes.new("ShaderNodeMath")
        add.operation, add.use_clamp = "ADD", True
        links.new(parts.outputs["Green"], add.inputs[0])
        links.new(more, add.inputs[1])
        links.new(add.outputs[0], skin.inputs["Roughness"])
    else:
        links.new(read["colour"].outputs["Color"], skin.inputs["Base Color"])
        links.new(parts.outputs["Green"], skin.inputs["Roughness"])
    bump = nodes.new("ShaderNodeBump")
    bump.inputs["Distance"].default_value, bump.inputs["Strength"].default_value = (high - low) / 10.0, 1.0
    links.new(read["height"].outputs["Color"], bump.inputs["Height"])
    links.new(bump.outputs["Normal"], skin.inputs["Normal"])
    return material


def lay_uv(thing, uv, ring=False):
    """Give a mesh its places in a picture: one (u, v) for each corner, in the corners' order. On a `ring` the faces
    that close it would run back across the whole picture: there the low u is taken one turn further."""
    layer = thing.data.uv_layers.new(name="plate")
    corners = np.zeros(len(thing.data.loops), dtype=np.int32)
    thing.data.loops.foreach_get("vertex_index", corners)
    places = np.asarray(uv, dtype=np.float32)[corners]
    if ring:
        for face in thing.data.polygons:
            part = slice(face.loop_start, face.loop_start + face.loop_total)
            if np.ptp(places[part, 0]) > 0.5:
                places[part, 0] += places[part, 0] < 0.5
    layer.data.foreach_set("uv", places.ravel())


def dress(folder: pathlib.Path, crest: str):
    """Colour on everything; the breastplate reads its pictures and bears the crest as real geometry."""
    import blender_kit as kit
    import bpy

    tried = trial()
    for kind, (colour, rough, metal, strength) in LOOKS.items():
        if metal >= 0.9:
            colour, rough = tuple(c * by for c, by in zip(colour, tried["iron"], strict=True)), rough + tried["iron_rough"]
        clouded(bpy.data.materials[kind], colour, rough, metal, strength, grain=0.9 if kind in ("coat", "cloth", "hose", "mail") else 0.35)
    clouded(bpy.data.materials["gilt"], tuple(c * by for c, by in zip(GOLD, tried["gold"], strict=True)), 0.52 + tried["gold_rough"], 1.0, 0.22, grain=0.6)
    made = {}
    for thing in bpy.data.objects:                                         # whatever names a picture reads it
        name = thing.get("picture")
        if name:
            if name not in made:
                made[name] = pictured(name, folder, name, -3.0, 21.0)
            thing.data.materials[0] = made[name]
            if (folder / f"{name}.npz").exists():                         # the plate bears a relief: its coarse form is real geometry
                kept = np.load(folder / f"{name}.npz")
                right = "right" in thing.name                              # a piece laid over to the right bears it mirrored
                corners = kept["crest"] * ((-1.0, 1.0, 1.0) if right else (1.0, 1.0, 1.0))
                relief = kit.new_mesh(f"relief {thing.name}", corners, [face[::-1] if right else face for face in kept["faces"].tolist()])
                lay_uv(relief, kept["crest_uv"])
                relief.data.materials.append(made[name])
                print(f"RELIEF {thing.name}: {2 * len(kept['faces'])} triangles")
    back, plate = np.load(folder / "back.npz"), bpy.data.objects["backplate"]
    lay_uv(plate, back["uv"].reshape(-1, 2))
    plate.data.materials[0] = pictured("back", folder, "back", float(back["low"]), float(back["high"]))
    for k in (1, 2, 3):                                                   # the waist's rings: 3 points up, the rest round
        lame = bpy.data.objects[f"fauld lame {k}"]
        count = len(lame.data.vertices) // 3
        lay_uv(lame, [(i / count, j / 2) for i in range(count) for j in range(3)], ring=True)
        lame.data.materials[0] = pictured(f"lame {k}", folder, f"lame_{k}", -3.0, 21.0)
    return bear(folder, crest)


def bear(folder: pathlib.Path, crest: str):
    """The breastplate with one crest's pictures and relief; what bore another crest before is taken away."""
    import blender_kit as kit
    import bpy

    made = np.load(folder / f"breast_{crest}.npz")
    for old in [thing for thing in bpy.data.objects if thing.name.startswith("crest")]:
        bpy.data.objects.remove(old)
    material = pictured(f"breast {crest}", folder, f"breast_{crest}", float(made["low"]), float(made["high"]))
    plate = bpy.data.objects["breastplate"]
    if not plate.data.uv_layers:
        lay_uv(plate, made["uv"].reshape(-1, 2))
    plate.data.materials[0] = material
    relief = kit.new_mesh("crest", made["crest"], made["faces"].tolist())
    lay_uv(relief, made["crest_uv"])
    relief.data.materials.append(material)
    return relief


def game_light(yaw: float = dungeon_light.SUN_YAW, stage: dict | None = None):
    """The dungeon's sun and sky, and its floor: the stage of `gear_stage`, fitted to a film of the game on 2026-12-31. `yaw` is
    where the light goes: 0 is up in the game's picture (+Y), 90 right. `stage=gear_stage.OLD` is the stage as it was."""
    import gear_stage

    return gear_stage.light(yaw, stage)


def main() -> None:
    import blender_kit as kit

    arguments = sys.argv[sys.argv.index("--") + 1:]
    folder, mode, rest = pathlib.Path(arguments[0]), arguments[1], arguments[2:]
    rest = [word for word in rest if "=" not in word]
    if mode == "places":
        m = player_body.landmarks(*player_body.read("male"))
        (folder / "places.json").write_text(json.dumps({name: np.asarray(value).tolist() for name, value in m.items()}))
        return
    kit.fresh_scene()
    kit.use_graphics_card(samples=64)
    m = player_armour_sheet.build("male")
    aim = game_light()
    chest = 0.5 * (m["waist"] + m["shoulder_top"]) - 1.0
    kit.camera((300, -900, 500), (300, 300, 0), 30.0)                      # the floor alone, in the sun: what the exposure is set by
    kit.picture(folder / "floor.png", (160, 90))
    if mode == "crests":
        dress(folder, "raven")
        aim(38.0)                                                         # the sun from the upper left, on the breast
        for name in rest or ["tower", "raven", "beast"]:
            bear(folder, name)
            kit.camera((-16, -96, chest + 14), (0, -13, chest), 31.0)
            kit.picture(folder / f"near_{name}.png", (900, 900))
    if mode == "cuirass":
        dress(folder, rest[0])
        aim(45.0)                                                         # the sun from the front and the body's right, for all three near pictures
        wanted = rest[1:] or ["front", "side", "border", "game"]
        if "front" in wanted:
            kit.camera((0, -163, chest + 2), (0, -13, chest - 3), 25.0)
            kit.picture(folder / "cuirass_front.png", (800, 1000))
        if "side" in wanted:
            kit.camera((-150, -55, chest + 2), (0, 0, chest - 3), 23.0)
            kit.picture(folder / "cuirass_side.png", (650, 1000))
        if "border" in wanted:                                             # 15 cm of the neck's border, seen square on from 45 cm
            net = player_armour.breast_net(m)
            out = player_armour.normals(net, False, player_armour.trunk_inside(m))
            i, j = net.shape[0] // 2 - 6, net.shape[1] - 2
            at = net[i, j] + (0, 0, 0.6)
            kit.camera(at + out[i, j] * 45.0, at, math.degrees(2 * math.atan(7.5 / 45.0)))
            kit.picture(folder / "cuirass_border.png", (1500, 640))
        if "game" in wanted:
            aim(dungeon_light.SUN_YAW)
            kit.game_camera(800.0)
            kit.picture(folder / "cuirass_8m.png", (1920, 1080), part=(0.40, 0.30, 0.60, 0.80))
            kit.game_camera(500.0)
            kit.picture(folder / "cuirass_5m.png", (1920, 1080), part=(0.355, 0.17, 0.645, 0.87))


def joined(folder: pathlib.Path, mode: str, target: pathlib.Path) -> pathlib.Path:
    """The pictures as one sheet; with the ordinary Python, which has PIL."""
    from PIL import Image, ImageDraw, ImageFont

    import crests

    target.parent.mkdir(parents=True, exist_ok=True)
    if mode == "crests":
        names = (("tower", "a   the Pillar, crowned, broken rays behind it"), ("raven", "b   a two-headed raven, the wings spread"),
                 ("beast", "c   a horned beast's head that bites a ring"))
        page = Image.new("RGB", (2400, 800 + 470), (232, 222, 198))
        pen, font = ImageDraw.Draw(page), ImageFont.load_default(size=26)
        for k, (name, words) in enumerate(names):
            page.paste(Image.open(folder / f"near_{name}.png").convert("RGB").resize((800, 800), Image.LANCZOS), (800 * k, 0))
            flat = Image.fromarray(crests.drawing(crests.CRESTS[name](step=0.03), 900))
            flat = flat.resize((flat.width * 400 // flat.height, 400), Image.LANCZOS)
            page.paste(flat, (800 * k + 400 - flat.width // 2, 812))
            pen.text((800 * k + 24, 800 + 428), words, fill=(40, 34, 28), font=font)
        page.save(target, quality=92)
    if mode == "cuirass":
        page = Image.new("RGB", (2400, 1000 + 700), (16, 15, 14))
        pen, font = ImageDraw.Draw(page), ImageFont.load_default(size=24)
        front, side = (Image.open(folder / f"cuirass_{name}.png").convert("RGB") for name in ("front", "side"))
        far, near = (Image.open(folder / f"cuirass_{name}.png").convert("RGB") for name in ("8m", "5m"))
        page.paste(front, (0, 0))
        page.paste(side, (800, 0))
        page.paste(far, (1450 + 20, 1000 - far.height - 40))
        page.paste(near, (2400 - near.width - 10, 1000 - near.height - 40))
        page.paste(Image.open(folder / "cuirass_border.png").convert("RGB"), (0, 1030))
        page.paste(far.crop((92, 170, 292, 440)).resize((400, 540), Image.LANCZOS), (1520, 1090))
        page.paste(near.crop((140, 150, 420, 510)).resize((420, 540), Image.LANCZOS), (1950, 1090))
        for words, at in (("front, from 1.5 m", (16, 960)), ("side, from 1.5 m", (816, 960)), ("the game's camera, 8 m", (1470, 964)), ("5 m", (2400 - near.width - 10, 964)),
                          ("15 cm of the neck's border", (16, 1040)), ("the same two, enlarged: 8 m twice, 5 m one and a half times", (1520, 1040)),
                          ("all in the dungeon's light, the floor in the sun at 72 of 255", (1520, 1660))):
            pen.text(at, words, fill=(200, 190, 170), font=font)
        page.save(target, quality=92)
    return target


if __name__ == "__main__":
    if "--" in sys.argv:
        main()
    else:
        print(joined(pathlib.Path(sys.argv[1]), sys.argv[2], pathlib.Path(sys.argv[3])))
