"""Mail and wool ("the tower guard"), look 4 of the worn gear, in its materials: photographed iron, wool, leather and linen at their true size
(`real_surfaces.py`), the modelled rings on the mail (`player_mail_real.rung`), on the stage every look of gear is judged on (`gear_stage.py`).

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_mail_colour.py --
    B <bodies' folder> <work folder> <Sex>_<which> [tag=_e] [views=front,side,back,game,gameshade,head,wear,own] [wide=900] [condition=0.6] [word=]

Draws the FINE set as `player_mail_laid.py` wrote it: this is what a bake copies into the game's pictures. The views are those of the grey
sheets; the sun goes away from the camera to its right, in `gameshade` as in the dungeon, which leaves the side that is seen in shade.

WHAT IT MUST READ AS (the coordinator's order, 2026-12-31): one pale stripe of wool from neck to knee on a dark figure. So the wool alone is
pale (about 0.30 as the game's camera sees it in the sun), iron and mail mirror 0.08 to 0.12, and brass is an edge, a buckle and a half worn tower, not a tenth of the outfit.

THE WEAR has the three numbers of `real_surfaces` (rubbed, dirty, rusted) and gets more from the piece itself (`places`): `soil` is mud,
damp and sweat, `rust` is what stays in the depth of the mail's folds, `mend` a patch of younger rings low on the left hip.
Two views are for measuring and take no light: `wear` is those three numbers as red, green and blue; `own` says what a dot is (red wool,
green plate iron, blue mail, red and green together brass, grey all other parts). Pictures go into the work folder, outside git.
"""

from __future__ import annotations

import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import blender_kit as kit  # noqa: E402
import dungeon_light  # noqa: E402
import gear_stage  # noqa: E402
import mail_rings as mr  # noqa: E402
import player_clothes as pc  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_mail as pm  # noqa: E402
import player_mail_grey as grey  # noqa: E402
import player_mail_laid as pl  # noqa: E402
import player_mail_real as real  # noqa: E402
import player_robes_real as robes_real  # noqa: E402
import real_surfaces as rs  # noqa: E402

WOOL = (0.158, 0.160, 0.153)                    # undyed grey wool, linear
#: what neglect makes of them (`real_surfaces.Look`): iron goes brown and dull, never white and orange; leather grey; wool yellow, but never dark
RUSTED, GREYED, YELLOWED = (0.27, 0.235, 0.205), (0.42, 0.42, 0.42), (0.88, 0.72, 0.53, 0.75)
LOOKS = {
    "mail": rs.Look("Metal046B", "steel", tone=real.IRON, keep=0.35, depth=0.004, rough=(0.02, 1.0), beaten=RUSTED),
    "iron": rs.Look("Metal046B", "steel", tone=(0.082, 0.077, 0.071), keep=0.30, depth=0.012, rough=(0.12, 1.0), beaten=RUSTED),
    "brass": rs.Look("Metal048C", "leather", tone=(0.120, 0.080, 0.036), keep=0.45, depth=0.012, rough=(0.20, 0.9), bare=(0.26, 0.185, 0.09), size=0.5),
    "thread": rs.Look("hessian_230", "cloth", tone=(0.120, 0.074, 0.026), keep=0.10, depth=0.05, turn=False, bare=tuple(0.8 * c for c in WOOL), size=0.5),
    "wool": rs.Look("caban", "cloth", tone=WOOL, keep=0.10, depth=0.07, turn=False, bare=(0.196, 0.197, 0.187), faded=YELLOWED),
    "padding": rs.Look("rough_linen", "cloth", tone=(0.120, 0.103, 0.074), keep=0.30, depth=0.06, turn=False, bare=(0.18, 0.157, 0.12)),
    "charcoal": rs.Look("poly_wool_herringbone", "cloth", tone=(0.030, 0.027, 0.025), keep=0.10, depth=0.05, turn=False, bare=(0.08, 0.075, 0.07)),
    "leather": rs.Look("Leather014", "leather", tone=(0.021, 0.0145, 0.0105), keep=0.45, depth=0.05, rough=(0.08, 1.0), bare=(0.17, 0.11, 0.065), beaten=GREYED),
    "strap": rs.Look("brown_leather", "leather", tone=(0.017, 0.0115, 0.008), keep=0.25, depth=0.02, rough=(0.05, 1.0), bare=(0.17, 0.11, 0.065), size=0.4, beaten=GREYED),
}
LOOKS["plate"] = LOOKS["iron"]
LEAST = {"iron": 0.48, "plate": 0.58, "brass": 0.50}           # no area of iron is smoother; shoulder caps and insteps (`plate`) lie under the sky and were as bright as the wool in shade
MOST = 0.60                                     # no mail is rougher, near or far
TOUCHED = {"iron": 0.35, "plate": 0.35, "brass": 0.55, "links": 0.12, "leather": 0.30, "strap": 0.45, "thread": 0.86, "padding": 0.25}
OWN = {"wool": (1, 0, 0), "iron": (0, 1, 0), "plate": (0, 1, 0), "mail": (0, 0, 1), "links": (0, 0, 1), "brass": (1, 1, 0), "thread": (1, 1, 0)}


def kind_of(name, kind):
    """The tower on the breast is thread; every other piece is what it was laid as."""
    return "thread" if name == "tower" else "plate" if str(kind) == "iron" and name.startswith(("lame", "cap_tower", "instep")) else str(kind)


def stands_out(p, faces, rounds):
    """How far each point stands out of (over 0) or lies in the folds round it, cm."""
    return ((p - real.close(p, faces, rounds)) * pb.normals_of(p, faces)).sum(1)


def places(name, kind, p, faces, body):
    """{touch, soil, rust, mend} of a part's points, each 0 to 1: where it is rubbed, muddy or damp, rusty, and of younger rings."""
    belt, zero = pm.BELT_AT[body.sex], np.zeros(len(p))
    touch, soil, rust, mend = np.full(len(p), TOUCHED.get(kind, 0.10)), zero.copy(), zero.copy(), zero.copy()
    smooth = pc.smooth
    if kind == "mail":
        out = stands_out(p, faces, 30)
        touch = 0.05 + 0.50 * smooth(out, 0.15, 0.9)
        rust = 0.95 * smooth(-out, 0.12, 0.75)
        if name == "mail":
            touch = np.maximum(touch, 0.62 * np.exp(-((p[:, 2] - belt - 3.5) / 2.6) ** 2) * (np.abs(p[:, 0]) < 24))
            for side in "lr":
                touch = np.maximum(touch, 0.95 * np.exp(-(np.linalg.norm(p - body.at[f"lowerarm_{side}"] - (0, 5.5, 0), axis=1) / 5.5) ** 2))
                blade = body.at[f"upperarm_{side}"] * (0.68, 0, 1) + (0, 0, -9.0)
                touch = np.maximum(touch, 0.80 * np.exp(-(np.linalg.norm((p - blade) * (1, 0, 0.8), axis=1) / 5.5) ** 2) * (p[:, 1] > 4))
        if name == "panel_left":                                  # a hole that was closed with new rings: a ragged piece, longer than wide
            middle = np.array([0, p[:, 1].mean() - 2.5, p[:, 2].min() + 15.0])
            ragged = 1 + 0.16 * np.sin(p[:, 2] * 1.9) + 0.12 * np.sin(p[:, 1] * 2.7 + 1.0)
            mend = (np.hypot((p[:, 1] - middle[1]) / 3.6, (p[:, 2] - middle[2]) / 5.2) < ragged).astype(float)
            touch, rust = np.maximum(touch, 0.5 * mend), rust * (1 - mend)
        low = p[:, 2] - p[:, 2].min()
        rust = np.maximum(rust, 0.72 * (1 - smooth(low, 1.0, 9.0))) if name.startswith("panel") else rust
    elif name.startswith("panel") and kind == "wool":
        low, high = p[:, 2] - p[:, 2].min(), p[:, 2].max() - p[:, 2]
        soil = np.maximum.reduce([1.10 * (1 - smooth(low, 2.0, 15.0)), 0.86 * (1 - smooth(high, 2.0, 7.0)), 0.62 * smooth(-stands_out(p, faces, 30), 0.1, 0.8)])
    elif name.startswith("stripe"):
        soil = np.maximum.reduce([0.92 * (1 - smooth(p[:, 2], belt + 2.5, belt + 7.5)), 0.80 * smooth(p[:, 2], p[:, 2].max() - 5.0, p[:, 2].max()), 0.62 * smooth(-stands_out(p, faces, 30), 0.1, 0.6)])
        edge = np.abs(p[:, 0]) / np.maximum(np.interp(p[:, 2], *widths(p)), 1.0)
        soil = np.maximum(soil, 0.72 * smooth(edge, 0.90, 1.0))
    elif kind == "thread":                                       # half of the embroidery is worn down to the wool, in patches
        touch = 0.55 + 0.60 * np.clip(0.5 + 0.5 * np.sin(p[:, 0] * 1.3 + 1.2 * np.sin(p[:, 2] * 0.9)) * np.cos(p[:, 2] * 0.8 + 0.7), 0, 1)
    elif kind == "padding":
        soil = np.full(len(p), 0.66)
    elif name == "trousers":
        soil = 0.75 * (1 - smooth(p[:, 2], pl.BOOT_TOP, pl.BOOT_TOP + 12))
        touch = np.maximum(touch, 0.55 * np.exp(-((p[:, 2] - 50.0) / 5.0) ** 2) * (p[:, 1] < p[:, 1].mean()))
    elif name.startswith(("foot", "sole", "shaft", "shin", "instep")):
        if kind == "leather":                                    # creased at the ankle, scuffed at the toe
            touch = np.maximum(touch, 0.75 * smooth(np.abs(stands_out(p, faces, 12)), 0.05, 0.3))
        soil = 0.95 * (1 - smooth(p[:, 2], 2.0, 16.0))
    elif kind in ("iron", "plate", "brass"):
        rust = np.full(len(p), 0.30)
    if kind == "wool":                                           # worn for years: no area of it is clean
        soil = np.maximum(soil, 0.53 + 0.09 * np.sin(p[:, 2] * 0.17 + 0.9 * np.sin(p[:, 0] * 0.21 + 1.0)))
    return {"touch": touch, "soil": soil, "rust": rust, "mend": mend}


def widths(p):
    """(heights, how far a strip reaches to the side there), for `np.interp`."""
    zs = np.linspace(p[:, 2].min(), p[:, 2].max(), 24)
    return zs, np.array([np.abs(p[np.abs(p[:, 2] - z) < 2.5][:, 0]).max() for z in zs])


def finished(key, state, table, dot):
    """One material of the look: the photographed surface, this look's own wear, and on the mail its rings."""
    base = "mail" if key == "links" else key
    material = robes_real.aged(rs.surface(key, LOOKS[base], state))
    n = rs.Nodes(material)
    nodes = n.tree.nodes
    wear, skin = nodes["wear"], next(node for node in nodes if node.type == "BSDF_PRINCIPLED")
    if LOOKS[base].kind == "steel":
        old = wear.inputs[2].links[0].from_socket
        readers = [link.to_socket for link in old.links]
        cloud = n.new("TexNoise", noise_dimensions="3D")
        n.put(cloud.inputs["Vector"], n.new("TexCoord").outputs["Object"])
        for socket, value in (("Scale", 0.55), ("Detail", 7.0), ("Roughness", 0.6)):
            n.put(cloud.inputs[socket], value)
        more = n.math("MULTIPLY", n.new("Attribute", attribute_name="rust").outputs["Fac"], n.math("ADD", 0.25, n.math("MULTIPLY", cloud.outputs[0], 1.35)))
        both = n.math("MAXIMUM", old, more, clamp=True)
        for socket in readers:
            n.tree.links.new(both, socket)
    elif LOOKS[base].kind == "leather" and key != "brass":          # scuffs: short pale streaks, closer together where it is handled
        old = wear.inputs[0].links[0].from_socket
        readers = [link.to_socket for link in old.links]
        streaks = n.new("TexNoise", noise_dimensions="3D")
        n.put(streaks.inputs["Vector"], n.vector("MULTIPLY", n.new("TexCoord").outputs["Object"], (1.0, 1.0, 0.45)))
        for socket, value in (("Scale", 0.9), ("Detail", 9.0), ("Roughness", 0.72)):
            n.put(streaks.inputs[socket], value)
        scuffed = n.math("ADD", n.math("MULTIPLY", n.step(streaks.outputs[0], 0.50, 0.72), 0.95), n.math("MULTIPLY", old, 0.6))
        both = n.math("MAXIMUM", old, scuffed, clamp=True)
        for socket in readers:
            n.tree.links.new(both, socket)
    if key == "mail":
        real.rung(material, table, dot, most=MOST)
        mend, clean = n.new("Attribute", attribute_name="mend").outputs["Fac"], nodes["clean colour"].inputs[6]
        n.put(clean, n.vector("SCALE", clean.links[0].from_socket, scale=n.math("ADD", 1.0, n.math("MULTIPLY", mend, 1.3))))
    if key in ("thread", "brass"):                              # where it is worn through the brass is gone (`gear_wear.laid_on`)
        gild = n.new("CombineColor", label="gilding", name="gilding")
        for socket in gild.inputs:
            n.put(socket, 1.0)
    if key in LEAST:                                            # in the clean piece as well: that is what a bake takes
        clean = nodes["clean rough"].inputs[2]
        n.put(clean, n.math("MAXIMUM", clean.links[0].from_socket, LEAST[key]))
        n.put(skin.inputs["Roughness"], n.math("MAXIMUM", skin.inputs["Roughness"].links[0].from_socket, LEAST[key]))
    return material


def dressed(body, parts, state, table, dot):
    """The whole figure in the scene: {name: (kind, the thing)}."""
    made, out, inside = {}, {}, rs.nothing()
    arm = body.at["hand_l"] - body.at["lowerarm_l"]
    past = (body.corners * np.where(body.corners[:, :1] < 0, (-1, 1, 1), (1, 1, 1)) - body.at["hand_l"]) @ (arm / np.linalg.norm(arm))
    gloved = ((past > 1.0) & (np.abs(body.corners[:, 0]) > 30.0))[body.faces].all(1)                 # the game draws no hand under a glove
    kit.new_mesh("skin", body.corners, body.faces[~gloved]).data.materials.append(kit.plain("skin", *real.SKIN))
    for i, (name, part) in enumerate(parts.items()):
        points, faces, kind = np.asarray(part["points"]), part["faces"], kind_of(name, part["kind"])
        if name == "trousers":
            faces = faces[points[faces][..., 2].max(1) > pl.BOOT_TOP - 4.5]
        thing = kit.new_mesh(name, points, faces)
        out[name] = (kind, thing)
        if kind == "void":
            thing.data.materials.append(inside)
            continue
        if kind not in made:
            made[kind] = finished(kind, min(state + 0.2, 1.0) if kind == "links" else state, table, dot)
        thing.data.materials.append(made[kind])
        thing.data.materials.append(inside if kind in ("mail", "charcoal") or name in ("collar", "mask") or name.startswith("edge_") else made[kind])
        for word, values in places(name, kind, points, faces, body).items():
            rs.painted(thing, word, values)
        rs.painted(thing, "panel", np.full(len(faces), 3.0 if name in ("mail", "mail_under_the_belt") else 20.0 + i), on_faces=True)
        if part["rings"] is not None:
            real.with_rings(thing, part["rings"])
        if int(part["fine"]):
            more = thing.modifiers.new("round", "SUBSURF")
            more.levels = more.render_levels = int(part["fine"])
        if float(part["thick"]):
            solid = thing.modifiers.new("thick", "SOLIDIFY")
            solid.thickness, solid.offset, solid.material_offset = float(part["thick"]), -1.0, 1
    return out


def glowing(things, view):
    """Turns the figure into numbers: every material shines with its wear (`wear`) or with what it is (`own`); nothing else is seen."""
    import bpy

    bpy.data.objects["floor"].hide_render = True
    kit.background((0, 0, 0), 0.0)
    done = set()
    kinds = {thing.data.materials[0].name: kind for kind, thing in things.values()}
    for material in bpy.data.materials:
        if material.name in done or not material.use_nodes:
            continue
        done.add(material.name)
        nodes, links = material.node_tree.nodes, material.node_tree.links
        shine = nodes.new("ShaderNodeEmission")
        shine.inputs["Color"].default_value = (*(OWN.get(kinds.get(material.name), (0.2, 0.2, 0.2)) if view.startswith("own") else (0, 0, 0)), 1.0)
        if view.startswith("wear") and nodes.get("wear"):
            links.new(nodes["wear"].outputs[0], shine.inputs["Color"])
        links.new(shine.outputs[0], next(node for node in nodes if node.type == "OUTPUT_MATERIAL").inputs["Surface"])
    bpy.context.scene.view_settings.view_transform = "Raw"


def main(words):
    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work, name = (w for w in words if "=" not in w)
    work, tag, word, wide = pathlib.Path(work), options.get("tag", ""), options.get("word", ""), int(options.get("wide", 900))
    state, turn_of = float(options.get("condition", 0.6)), grey.turned
    body = pb.body_now(pathlib.Path(bodies), *name.split("_", 1))
    if "face" in options:                                          # another of the sex's faces under the helm
        own = np.load(work / "game" / f"heads_{body.sex}.npz")[f"{options['face']}_{body.which}"]
        body.corners[body.of_body:] += pc.smooth(body.corners[body.of_body:, 2], 143.0, 154.0)[:, None] * (own - body.corners[body.of_body:])
    parts = pl.parts_of(work / f"laid_{name}{tag}.npz")
    table = mr.levels(np.load(work / "rings.npz")["tile"])
    for view in options.get("views", "front,side,back").split(","):
        flat = view.startswith(("wear", "own"))
        seen = {"wear": "front", "wearback": "back", "own": "front"}.get(view, view.removeprefix("own")) if flat else view
        kit.fresh_scene()
        kit.use_graphics_card(16 if flat else int(options.get("samples", 110)))
        far, steep, degrees, dots = real.GAME
        across = 2 * far * math.tan(math.radians(degrees / 2)) if seen.startswith("game") else grey.VIEWS[seen][4]
        things = dressed(body, parts, state, table, across / (dots / 3 if seen.startswith("game") else wide))
        aim = gear_stage.light()
        if seen.startswith("game"):
            turn = real.TURN
            kit.camera(turn_of((0, -far * math.cos(math.radians(steep)), 90 + far * math.sin(math.radians(steep))), turn), (0, 0, 90), degrees)
            aim((dungeon_light.SUN_YAW if seen == "gameshade" else 40.0) - turn)
            size = (dots, dots)
        else:
            turn, high, far, over, width, tall = grey.VIEWS[seen]
            shift = (38.0, 4.0, 0.0) if seen == "arm" else (0.0, 0.0, 0.0)
            kit.camera(np.array(turn_of((0, -far, high + over), turn)) + shift, (shift[0], shift[1], high), 2 * math.degrees(math.atan(0.5 * width / far)))
            aim(40.0 - turn)
            size = (wide, int(wide * tall))
        if flat:
            glowing(things, view)
        kit.picture(work / f"colour_{name}{tag}{word}_{view}.png", size, look="None" if flat else gear_stage.LOOK)
        print(f"## made {view}{word}", flush=True)


if __name__ == "__main__" and "--" in sys.argv:
    main(sys.argv[sys.argv.index("--") + 1:])
