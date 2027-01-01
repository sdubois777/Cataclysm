"""Mail and wool in plain grey: the whole figure with all seven pieces, or single views of it.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_mail_grey.py --
    B <bodies' folder> <work folder> <Sex>_<which> [tag=_d] [views=front,side,back,half,halfback,head,headside,headback,game] [wide=900] [slots=HEAD,CHEST] [word=_x]

Each stuff has its own grey, as light or dark as it will be (the wool palest, the mail darkest but for the leather), and no colour. The mail
carries its rings' relief read at the distance of the picture (`mail_rings.levels`). The lamps turn with the camera, so that every view has
the same raking light; `game` is the game's camera on the calibrated stage (`gear_stage.py`). The body is drawn as a grey figure.
"""

from __future__ import annotations

import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import blender_kit as kit  # noqa: E402
import gear_stage  # noqa: E402
import mail_rings as mr  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_mail_laid as pl  # noqa: E402
import player_mail_real as real  # noqa: E402

#: a stuff's grey, its roughness, how much it is metal
GREY = {"skin": (0.34, 0.6, 0), "wool": (0.50, 0.95, 0), "padding": (0.22, 0.95, 0), "mail": (0.10, 0.55, 0), "links": (0.13, 0.45, 0), "iron": (0.22, 0.42, 0), "brass": (0.26, 0.42, 0),
        "leather": (0.07, 0.6, 0), "strap": (0.05, 0.6, 0), "charcoal": (0.07, 0.95, 0), "void": (0.0, 1.0, 0)}
#: turn of the figure, height looked at, how far away, the camera's height over it, how wide in cm, height of the picture in widths
VIEWS = {"front": (0.0, 92.0, 640.0, 4.0, 108.0, 1.8), "side": (90.0, 92.0, 640.0, 4.0, 108.0, 1.8), "back": (180.0, 92.0, 640.0, 4.0, 108.0, 1.8), "half": (35.0, 92.0, 640.0, 20.0, 108.0, 1.8),
         "halfback": (215.0, 92.0, 640.0, 20.0, 108.0, 1.8), "head": (22.0, 160.0, 260.0, 6.0, 52.0, 1.0), "headfront": (0.0, 160.0, 260.0, 2.0, 52.0, 1.0), "headside": (90.0, 160.0, 260.0, 4.0, 52.0, 1.0),
         "headback": (205.0, 158.0, 260.0, 20.0, 52.0, 1.0), "waist": (15.0, 100.0, 300.0, 10.0, 62.0, 1.0), "arm": (70.0, 112.0, 300.0, 10.0, 62.0, 1.0), "foot": (40.0, 20.0, 300.0, 60.0, 62.0, 1.0),
         "heel": (200.0, 12.0, 300.0, 30.0, 50.0, 1.0), "headlow": (30.0, 158.0, 260.0, -70.0, 52.0, 1.0)}
GAME = (real.GAME[0], real.GAME[1], real.GAME[2], 600)


def turned(place, degrees):
    a = math.radians(degrees)
    x, y, z = place
    return (x * math.cos(a) - y * math.sin(a), x * math.sin(a) + y * math.cos(a), z)


def ringed(material, table, dot):
    """The rings' relief on a plain grey, read at the level of a picture whose dots cover `dot` cm."""
    import bpy

    level = min(mr.level_for(dot), len(table) - 1.001)
    low = int(level)
    own = {}
    for at in (low, low + 1):
        t = table[at]
        own[at] = bpy.data.images.new(f"rings {at}", t.shape[1], t.shape[0], float_buffer=True, is_data=True)
        own[at].pixels.foreach_set(np.dstack([t[..., :3] * 0.5 + 0.5, t[..., 4:5]]).astype(np.float32).ravel())
        own[at].update()
    nodes, links = material.node_tree.nodes, material.node_tree.links
    skin = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
    place, scale, both, light = (nodes.new(f"ShaderNode{k}") for k in ("UVMap", "VectorMath", "Mix", "Mix"))
    place.uv_map, scale.operation = "mail", "SCALE"
    scale.inputs["Scale"].default_value = 1.0 / mr.TILE
    links.new(place.outputs[0], scale.inputs[0])
    both.data_type = "RGBA"
    both.inputs["Factor"].default_value = light.inputs["Factor"].default_value = level - low
    for k, at in enumerate((low, low + 1)):
        picture = nodes.new("ShaderNodeTexImage")
        picture.image, picture.image.alpha_mode = own[at], "CHANNEL_PACKED"
        links.new(scale.outputs[0], picture.inputs[0])
        links.new(picture.outputs[0], both.inputs["AB"[k]])
        links.new(picture.outputs[1], light.inputs["AB"[k]])
    relief, shade, tint = nodes.new("ShaderNodeNormalMap"), nodes.new("ShaderNodeMix"), skin.inputs["Base Color"].default_value[:]
    relief.uv_map = "mail"
    links.new(both.outputs["Result"], relief.inputs["Color"])
    links.new(relief.outputs[0], skin.inputs["Normal"])
    shade.data_type = "RGBA"
    shade.inputs["A"].default_value, shade.inputs["B"].default_value = (*(0.25 * c for c in tint[:3]), 1.0), (*(1.25 * c for c in tint[:3]), 1.0)
    links.new(light.outputs["Result"], shade.inputs["Factor"])
    links.new(shade.outputs["Result"], skin.inputs["Base Color"])


def figure(body, parts, table, dot):
    looks = {k: kit.plain(k, (c, c, c), rough, metal) for k, (c, rough, metal) in GREY.items()}
    next(n for n in looks["void"].node_tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Specular IOR Level"].default_value = 0.0
    ringed(looks["mail"], table, dot)
    kit.new_mesh("skin", body.corners, body.faces).data.materials.append(looks["skin"])
    for name, part in parts.items():
        points, faces = part["points"], part["faces"]
        if name == "trousers":                                  # inside the boot nobody sees them, and a boot is not fitted to their creases
            faces = faces[points[faces][..., 2].max(1) > pl.BOOT_TOP - 4.5] if any(p["slot"] == "BOOTS" for p in parts.values()) else faces
        thing = kit.new_mesh(name, points, faces)
        thing.data.materials.append(looks[str(part["kind"])])
        thing.data.materials.append(looks["void"] if str(part["kind"]) in ("mail", "charcoal") or name in ("collar", "mask") or name.startswith("edge_") else looks[str(part["kind"])])
        if part["rings"] is not None:
            real.with_rings(thing, part["rings"])
        if int(part["fine"]):
            more = thing.modifiers.new("round", "SUBSURF")
            more.levels = more.render_levels = int(part["fine"])
        if float(part["thick"]):
            solid = thing.modifiers.new("thick", "SOLIDIFY")
            solid.thickness, solid.offset, solid.material_offset = float(part["thick"]), -1.0, 1


def main(words):
    import bpy

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work, name = (w for w in words if "=" not in w)
    work, tag, word, wide = pathlib.Path(work), options.get("tag", ""), options.get("word", ""), int(options.get("wide", 900))
    body = pb.body_now(pathlib.Path(bodies), *name.split("_", 1))
    parts = pl.parts_of(work / f"laid_{name}{tag}.npz")
    if "slots" in options:
        parts = {k: v for k, v in parts.items() if str(v["slot"]) in options["slots"].split(",")}
    table = mr.levels(np.load(work / "rings.npz")["tile"])
    for view in options.get("views", "front,side,back").split(","):
        kit.fresh_scene()
        kit.use_graphics_card(int(options.get("samples", 64)))
        across = 2 * GAME[0] * math.tan(math.radians(GAME[2] / 2)) if view.startswith("game") else VIEWS[view][4]
        figure(body, parts, table, across / (GAME[3] / 3 if view.startswith("game") else wide))
        out = work / f"grey_{name}{tag}{word}_{view}.png"
        if view.startswith("game"):
            far, steep, degrees, dots = GAME
            turn = {"game": real.TURN, "gameback": 180.0 + real.TURN}[view]
            aim = gear_stage.light()
            kit.camera(turned((0, -far * math.cos(math.radians(steep)), 90 + far * math.sin(math.radians(steep))), turn), (0, 0, 90), degrees)
            aim(40.0 - turn)
            kit.picture(out, (dots, dots), look=gear_stage.LOOK)
            continue
        turn, high, far, over, width, tall = VIEWS[view]
        floor = kit.new_mesh("floor", [(-3000, -3000, 0), (3000, -3000, 0), (3000, 3000, 0), (-3000, 3000, 0)], [(0, 1, 2, 3)], False)
        floor.data.materials.append(kit.plain("floor", (0.05, 0.05, 0.05), 0.9))
        kit.background((0.5, 0.5, 0.5), 0.25)
        kit.lamp(turned((-230, -260, 300), turn), (0, 0, 95), 150, 230, (1.0, 1.0, 1.0))
        kit.lamp(turned((300, -120, 120), turn), (0, 0, 80), 220, 60, (1.0, 1.0, 1.0))
        kit.lamp(turned((120, 320, 260), turn), (0, 0, 110), 160, 150, (1.0, 1.0, 1.0))
        shift = (38.0, 4.0, 0.0) if view == "arm" else (0.0, 0.0, 0.0)
        kit.camera(np.array(turned((0, -far, high + over), turn)) + shift, (shift[0], shift[1], high), 2 * math.degrees(math.atan(0.5 * width / far)))
        kit.picture(out, (wide, int(wide * tall)))
    del bpy


if __name__ == "__main__" and "--" in sys.argv:
    main(sys.argv[sys.argv.index("--") + 1:])
