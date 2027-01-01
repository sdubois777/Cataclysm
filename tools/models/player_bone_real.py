"""Bone and grave linen in colour: carved bone, twisted sinew, old silver wire and torn linen on the dark leather coat, on the stage every
look of gear is judged on (`gear_stage.py`).

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_bone_real.py --
    B <work folder> <Sex> [views=front,...] [light=sun,shade] [pose=down] [condition=0.6] [slots=HEAD,...] [under=...] [iron=...] [word=] [wide=900]

Draws what `player_bone_worn.py rest` wrote (`worn_<Sex>.npz`). Views: those of `player_bone_grey.NEAR`, the whole figure's `front`, `side`, `back`,
and `game`, `gameback`. Lengths are centimetres, front -Y, left +X. Pictures go into the work folder, outside git.

THE SURFACE OF BONE (`bone`). What makes plastic of a bone is one even colour and one unbroken gloss; what makes bone of it is, from large to
small: stains that soak in, honey where it is thin and handled and grey-brown where it is not; long fine grain; thousands of short dark slits
along the grain where the vessels ran; cracks and pores full of dirt; spongy dull ends and a polished middle. The colour is lightest where it is
rubbed and never white. All of it is read at the point's `place` in the straight block, so the grain follows the bend of the rib.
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
import player_bone as bones  # noqa: E402
import player_bone_cloth as bc  # noqa: E402
import player_bone_grey as grey  # noqa: E402
import player_bone_worn as worn  # noqa: E402
import player_mail_grey as mg  # noqa: E402
import player_robes_real as robes  # noqa: E402
import player_shell_real as shell  # noqa: E402
import real_surfaces as rs  # noqa: E402

HONEY, GREY, PALE, DEEP = (0.232, 0.158, 0.088), (0.168, 0.131, 0.090), (0.375, 0.292, 0.196), (0.046, 0.029, 0.016)
#: TWO LEATHERS: the coat's, scratched and almost black, and a softer, greyer hide for trousers, shaft and boot; straps, sole and band are thick grained leather
COAT = rs.Look("Leather014", "leather", tone=(0.0165, 0.0102, 0.0066), keep=0.2, depth=0.02, bare=(0.120, 0.078, 0.048), rough=(0.20, 0.85))
HIDE = rs.Look("fabric_leather_01", "leather", tone=(0.0200, 0.0146, 0.0102), keep=0.15, depth=0.03, bare=(0.112, 0.082, 0.056), rough=(0.16, 0.9))
STRAP = rs.Look("brown_leather", "leather", tone=(0.0230, 0.0135, 0.0078), keep=0.2, depth=0.025, bare=(0.12, 0.075, 0.044), rough=(0.10, 0.95), size=0.5)
DARK = rs.Look("caban", "cloth", tone=(0.0110, 0.0088, 0.0070), keep=0.1, depth=0.03, turn=False, bare=(0.03, 0.025, 0.02))
#: GRAVE LINEN, darker than every rib: what is wound and hangs low, the shawl's lowest layer, and its upper layers of coarser cloth
LINEN = rs.Look("rough_linen", "cloth", tone=(0.062, 0.046, 0.031), keep=0.05, depth=0.05, turn=False, bare=(0.098, 0.079, 0.056), rough=(0.05, 1.0))
LINEN_MID = rs.Look("rough_linen", "cloth", tone=(0.080, 0.060, 0.041), keep=0.05, depth=0.05, turn=False, bare=(0.115, 0.093, 0.066), rough=(0.05, 1.0))
LINEN_TOP = rs.Look("hessian_230", "cloth", tone=(0.088, 0.067, 0.047), keep=0.1, depth=0.045, turn=False, bare=(0.125, 0.108, 0.086), rough=(0.05, 1.0), size=0.45)
SKIN = ((0.42, 0.27, 0.20), 0.55)


def noise(n, at, scale, stretch=(1.0, 1.0, 1.0), detail=3.0, rough=0.6, twist=0.0):
    node = n.new("TexNoise", noise_dimensions="3D")
    n.put(node.inputs["Vector"], n.vector("MULTIPLY", at, stretch))
    for name, value in (("Scale", scale), ("Detail", detail), ("Roughness", rough), ("Distortion", twist)):
        n.put(node.inputs[name], value)
    return node.outputs[0]


def along(n, path, at, size, long=1.0, data=True, shift=0.0):
    """A picture laid on the straight block from its broad side, its breadth (the wood's grain) running along the bone."""
    x, y, z = n.parts(at)
    return n.picture(path, data, n.together(n.math("ADD", n.math("DIVIDE", x, size * long), shift), n.math("ADD", n.math("DIVIDE", n.math("ADD", y, n.math("MULTIPLY", z, 0.6)), size), shift)))


def bone(name="bone", condition=0.6):
    import bpy

    material = bpy.data.materials.new(name)
    material.use_nodes = True
    n = rs.Nodes(material)
    skin = next(node for node in n.tree.nodes if node.type == "BSDF_PRINCIPLED")
    cavity, end, raw = (n.new("Attribute", attribute_name=k).outputs["Fac"] for k in bones.MARKS)
    at = n.new("Attribute", attribute_name="place").outputs["Vector"]
    each = n.new("TexWhiteNoise", noise_dimensions="1D")
    n.put(each.inputs["W"], n.new("Attribute", attribute_name="panel").outputs["Fac"])
    chance = n.parts(each.outputs["Color"])
    wood = rs.files("Wood062")
    grain = n.light_of(along(n, wood["height"], at, 11.0, 2.6))
    folder = next(folder for folder in rs.HOME.glob("*/SurfaceImperfections017"))
    stain = n.light_of(along(n, next(folder.glob("*_Opacity.jpg")), at, 17.0))
    shape = n.new("NewGeometry")
    closed = n.new("AmbientOcclusion", samples=8)
    n.put(closed.inputs["Distance"], 0.9)
    shut = n.math("SUBTRACT", 1.0, n.step(closed.outputs["AO"], 0.35, 0.95))
    bevel = n.new("Bevel", samples=6)
    n.put(bevel.inputs["Radius"], 0.16)
    edges = n.step(n.math("SUBTRACT", 1.0, n.vector("DOT_PRODUCT", bevel.outputs[0], shape.outputs["Normal"])), 0.004, 0.09)

    # the vessels' slits: short, dark, along the grain, thick in some places and missing in others
    fine = noise(n, at, 1.0, (2.6, 17.0, 17.0), 2.0, 0.5)
    where = n.step(noise(n, at, 0.55, (0.6, 1.6, 1.6), 2.0), 0.36, 0.62)
    slits = n.math("MULTIPLY", n.step(fine, 0.60, 0.68), where)
    finer = n.math("MULTIPLY", n.step(noise(n, n.vector("ADD", at, (7.7, 3.1, 1.3)), 1.0, (5.0, 38.0, 38.0), 1.0), 0.60, 0.70), n.math("ADD", 0.25, n.math("MULTIPLY", where, 0.75)))
    hair = n.math("MULTIPLY", n.math("SUBTRACT", 1.0, n.step(n.math("ABSOLUTE", n.math("SUBTRACT", noise(n, at, 1.0, (0.16, 1.5, 1.5), 3.0, 0.55, 0.3), 0.5)), 0.0015, 0.0055)), n.step(noise(n, at, 0.33, detail=1.0), 0.50, 0.60))
    sponge = n.new("TexVoronoi", feature="F1")
    n.put(sponge.inputs["Vector"], at)
    n.put(sponge.inputs["Scale"], 11.0)
    pore = n.math("MULTIPLY", n.math("SUBTRACT", 1.0, n.step(sponge.outputs["Distance"], 0.18, 0.42)), n.math("MAXIMUM", n.step(end, 0.25, 0.8), raw))

    # the clean bone
    cloud = n.math("ADD", noise(n, at, 0.24, (0.55, 1.0, 1.0), 4.0, 0.6, 0.4), n.math("MULTIPLY", n.math("SUBTRACT", chance[0], 0.5), 0.22))
    colour = n.mix(n.step(cloud, 0.38, 0.64), HONEY, GREY)
    light = noise(n, n.vector("ADD", at, (3.3, 9.1, 0.0)), 0.42, (0.45, 1.3, 1.3), 4.0, 0.62)
    colour = n.mix(n.math("MULTIPLY", n.step(light, 0.46, 0.74), 0.55), colour, PALE)
    colour = n.vector("SCALE", colour, scale=n.math("ADD", 0.74, n.math("ADD", n.math("MULTIPLY", grain, 0.34), n.math("MULTIPLY", chance[1], 0.20))))
    soaked = n.step(noise(n, n.vector("ADD", at, (21.0, 0.0, 5.0)), 0.30, (0.7, 1.2, 1.2), 5.0, 0.66, 0.5), 0.50, 0.67)                     # dark stains that soaked in
    colour = n.mix(n.math("MULTIPLY", soaked, 0.62), colour, n.vector("SCALE", DEEP, scale=1.5))
    colour = n.mix(n.math("MULTIPLY", end, 0.35), colour, n.vector("SCALE", GREY, scale=0.75))
    colour = n.mix(n.math("MULTIPLY", raw, 0.45), colour, (0.20, 0.145, 0.088))
    dark = n.math("MAXIMUM", n.math("MULTIPLY", slits, 0.62), n.math("MAXIMUM", n.math("MULTIPLY", finer, 0.30), n.math("MULTIPLY", pore, 0.72)))
    colour = n.mix(dark, colour, DEEP)
    colour = n.mix(n.math("MULTIPLY", n.step(cavity, 0.18, 0.85), 0.80), colour, DEEP)
    rough = n.math("ADD", 0.47, n.math("ADD", n.math("MULTIPLY", n.math("SUBTRACT", 1.0, grain), 0.16), n.math("MULTIPLY", stain, 0.20)))
    rough = n.math("ADD", rough, n.math("ADD", n.math("MULTIPLY", n.math("MAXIMUM", end, raw), 0.22), n.math("MULTIPLY", soaked, 0.10)))
    rough = n.blend(n.math("MAXIMUM", dark, n.step(cavity, 0.1, 0.6)), rough, 0.86)
    colour, rough, metal = n.kept("clean colour", colour, True), n.kept("clean rough", rough, False), n.kept("clean metal", 0.0)

    # how early each place wears: red polished and rubbed, green dirt in the hollows, blue cracks and chipped ends
    up = n.math("SUBTRACT", grain, 0.5)
    open_ = n.math("SUBTRACT", 1.0, n.math("MAXIMUM", end, n.math("MAXIMUM", raw, shut)), clamp=True)
    rubbed = n.math("ADD", n.math("MULTIPLY", n.math("MULTIPLY", edges, 0.95), open_), n.math("ADD", n.math("MULTIPLY", up, 0.5), n.math("MULTIPLY", n.step(light, 0.50, 0.75), 0.45)), clamp=True)
    dirty = n.math("MAXIMUM", n.math("MULTIPLY", shut, 1.0), n.math("MULTIPLY", n.step(cavity, 0.05, 0.6), 0.9))
    dirty = n.math("ADD", n.math("MULTIPLY", dirty, n.math("SUBTRACT", 1.0, up)), n.math("MULTIPLY", stain, 0.55), clamp=True)
    broken = n.math("MAXIMUM", n.math("MULTIPLY", hair, 0.95), n.math("MULTIPLY", raw, 0.6), clamp=True)
    wear = n.new("CombineColor", label="wear", name="wear")
    for socket, value in zip(wear.inputs, (rubbed, dirty, broken), strict=False):
        n.put(socket, value)
    state = n.new("Value", label="Condition", name="Condition")
    state.outputs[0].default_value = condition
    on = [n.step(value, state.outputs[0], n.math("ADD", state.outputs[0], 0.3)) for value in (rubbed, dirty, broken)]
    colour, rough = n.mix(n.math("MULTIPLY", on[0], 0.55), colour, PALE), n.math("SUBTRACT", rough, n.math("MULTIPLY", on[0], 0.10))
    colour, rough = n.mix(n.math("MULTIPLY", on[2], 0.85), colour, n.vector("SCALE", DEEP, scale=0.6)), n.blend(on[2], rough, 0.88)
    colour, rough = n.mix(n.math("MULTIPLY", on[1], 0.62), colour, (0.042, 0.029, 0.018)), n.blend(n.math("MULTIPLY", on[1], 0.8), rough, 0.90)
    dry = n.math("SUBTRACT", 1.0, n.step(state.outputs[0], 0.0, 0.6))          # neglected bone is grey-brown and dull all over, kept bone is oiled
    aged = n.vector("SCALE", (1.0, 0.80, 0.58), scale=n.math("MULTIPLY", n.light_of(colour), 0.62))
    colour, rough = n.mix(n.math("MULTIPLY", dry, 0.75), colour, aged), n.math("ADD", rough, n.math("MULTIPLY", dry, 0.14))
    rough = n.math("SUBTRACT", rough, n.math("MULTIPLY", n.step(state.outputs[0], 0.6, 1.0), 0.12), clamp=True)
    relief = n.math("SUBTRACT", n.math("MULTIPLY", grain, 0.22), n.math("ADD", n.math("MULTIPLY", slits, 0.55), n.math("MULTIPLY", finer, 0.22)))
    relief = n.kept("height", n.math("SUBTRACT", relief, n.math("ADD", n.math("MULTIPLY", pore, 1.1), n.math("MULTIPLY", on[2], 0.7))))
    raised = n.new("Bump")
    for socket, value in (("Height", relief), ("Distance", 0.022), ("Strength", 1.0)):
        n.put(raised.inputs[socket], value)
    for socket, value in (("Base Color", colour), ("Roughness", rough), ("Metallic", metal), ("Normal", raised.outputs[0]), ("Specular IOR Level", 0.45)):
        n.put(skin.inputs[socket], value)
    return material


def fibre(name, pale, dark, rough, metal=0.0):
    """Sinew, linen thread and old silver wire: too thin for a photo; paler and darker by the piece and along it, dark where it is shut in."""
    import bpy

    material = bpy.data.materials.new(name)
    material.use_nodes = True
    n = rs.Nodes(material)
    skin = next(node for node in n.tree.nodes if node.type == "BSDF_PRINCIPLED")
    at = n.new("TexCoord").outputs["Object"]
    closed = n.new("AmbientOcclusion", samples=8)
    n.put(closed.inputs["Distance"], 0.25)
    share = n.step(n.math("ADD", n.math("MULTIPLY", noise(n, at, 0.9), 0.6), n.math("MULTIPLY", noise(n, at, 7.0), 0.4)), 0.32, 0.66)
    colour = n.mix(n.math("MULTIPLY", n.math("SUBTRACT", 1.0, n.step(closed.outputs["AO"], 0.35, 0.95)), 0.75), n.mix(share, dark, pale), n.vector("SCALE", dark, scale=0.35))
    n.put(skin.inputs["Base Color"], n.kept("clean colour", colour, True))                 # by these names the game's pictures are taken from it
    n.put(skin.inputs["Metallic"], n.kept("clean metal", metal))
    n.put(skin.inputs["Roughness"], n.kept("clean rough", n.math("ADD", rough, n.math("MULTIPLY", share, -0.12)), False))
    return material


def panels_of(name, body, points, faces, middle):
    """Which hide each face of a part is cut from: the coat's are parted where its seams run."""
    if name != "coat":
        return None
    q = points[faces].mean(1)
    arm, x = bc.Arm(body, q), np.abs(q[:, 0])
    wide = 1.0 if body.sex == "Man" else 0.86
    front = q[:, 1] < middle(q[:, 2])
    inner = np.where(front, x < wide * (8.6 + 0.0045 * (q[:, 2] - 112) ** 2), x < wide * (7.0 + 0.006 * (q[:, 2] - 110) ** 2))
    panel = np.where(arm.trunk(0.0), 1 + 2 * front + inner, 5.0)
    return panel + 10.0 * (q[:, 0] > 0)


def handled(name, part, points, plan, body):
    """(touch, soil) of a part's points: where belts, elbows and ground rub it; how early earth and sweat show on it."""
    z, x = points[:, 2], np.abs(points[:, 0])
    touch, soil = np.full(len(points), 0.12), np.zeros(len(points))
    if name == "coat":
        elbow = np.linalg.norm(points * (np.sign(points[:, :1]) * (1, 0, 0) + (0, 1, 1)) - body.at["lowerarm_l"], axis=1)
        touch += 0.45 * np.exp(-(((z - plan["belt"]) / 4.0) ** 2)) * (x < 26) + 0.5 * np.exp(-((elbow / 5.5) ** 2)) + 0.25 * bones.eased(z, 147, 153)
    elif part["kind"] == "hide":
        knee = np.exp(-(((z - 48) / 6.0) ** 2)) * (points[:, 1] < 0)
        touch += 0.4 * knee + 0.45 * (1 - bones.eased(z, 2, 6)) * name.startswith("foot")
    elif part["kind"] == "linen":
        soil = np.array((part["marks"] or {}).get("soil", soil), float)
        if name.startswith(("shin", "winding")):
            soil = np.maximum(soil, 0.95 * (1 - bones.eased(z, 9, 30)))
        elif name.startswith(("forearm", "palm", "finger")):
            soil = np.maximum(soil, 0.25 + 0.6 * bones.eased(x, 38, 50))
        elif name == "roll":
            soil = soil + 0.45
    return np.clip(touch, 0, 1), np.clip(soil, 0, 1)


def dressed(work, sex, state, options):
    """Everything in the scene with its surface."""
    import bpy

    body = bc.Person(worn.BODIES, work, sex)
    parts, more = worn.parts_of(pathlib.Path(work) / f"worn_{sex}.npz")
    slots = options.get("slots", ",".join(worn.SLOTS)).split(",")
    parts = {k: v for k, v in parts.items() if v["slot"] in slots}
    if "trousers" in parts and "BOOTS" in slots:
        p, faces = parts["trousers"]["points"], parts["trousers"]["faces"]
        parts["trousers"]["faces"] = faces[p[faces][..., 2].max(1) > worn.BOOT_TOP - 4.0]
    flat = {k: (v["points"].copy(), handled(k, v, v["points"], bc.PLAN[sex], body), panels_of(k, body, v["points"], v["faces"], lambda z: 1.0 + 0 * z)) for k, v in parts.items()}
    corners = grey.hung(body, parts) if options.get("pose") == "down" else body.corners
    made = {}
    makers = {"bone": lambda: bone(condition=state), "sinew": lambda: fibre("sinew", (0.135, 0.101, 0.064), (0.060, 0.042, 0.026), 0.62),
              "thread": lambda: fibre("thread", (0.062, 0.051, 0.038), (0.028, 0.022, 0.016), 0.92), "silver": lambda: fibre("silver", (0.180, 0.160, 0.130), (0.045, 0.038, 0.029), 0.50, 0.9),
              "cord": lambda: fibre("cord", (0.066, 0.048, 0.029), (0.025, 0.018, 0.011), 0.90), "linen": lambda: robes.aged(rs.surface("linen", LINEN, state, hollow=2.0)),
              "linen_mid": lambda: robes.aged(rs.surface("linen mid", LINEN_MID, state, hollow=2.0)), "linen_top": lambda: robes.aged(rs.surface("linen top", LINEN_TOP, state, hollow=2.0)),
              "leather": lambda: rs.surface("coat", COAT, state), "hide": lambda: rs.surface("hide", HIDE, state), "strap": lambda: rs.surface("strap", STRAP, state), "dark": lambda: rs.surface("dark", DARK, state),
              "hole": rs.nothing}

    def surface(kind):
        if kind not in made:
            made[kind] = makers[kind]()
        return made[kind]

    kit.new_mesh("skin", corners, body.faces).data.materials.append(kit.plain("skin", *SKIN))
    for i, (name, part) in enumerate(parts.items()):
        kind = part["kind"]
        if kind == "linen" and part["slot"] == "SHOULDERS":
            kind = "linen_top" if name.startswith(("linen_1", "linen_2")) else "linen_mid"
        thing = shell.mesh_of(name, part["points"], part["faces"])
        thing.data.materials.append(surface(kind))
        _, (touch, soil), panel = flat[name]
        rs.painted(thing, "panel", panel if panel is not None else np.full(len(part["faces"]), 50.0 + i), on_faces=True)
        rs.painted(thing, "touch", touch)
        for k, v in ((part["marks"] or {}) | {"soil": soil}).items():
            rs.painted(thing, k, v)
        if part["place"] is not None:
            thing.data.attributes.new("place", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", part["place"].astype(np.float32).ravel())
        if kind.startswith("linen") and name.startswith(("linen_", "strip_", "nape", "outer", "shin_end")):
            solid = thing.modifiers.new("thick", "SOLIDIFY")
            solid.thickness, solid.offset, solid.use_even_offset = 0.07, 0.0, False
    if "CHEST" in slots and options.get("pose") != "down" and "holes" in more:          # the small dark hole each string goes into
        points, faces = [], []
        for a, o in zip(more["holes"], more["holes_out"], strict=True):
            e1 = bones.unit(np.cross(o, (0.3, 0.2, 1.0)))
            e2 = np.cross(o, e1)
            faces.append(tuple(range(len(points), len(points) + 8)))
            points += [a + o * 0.085 + (np.cos(t) * e1 + np.sin(t) * e2) * 0.145 for t in np.linspace(0, 2 * np.pi, 9)[:-1]]
        kit.new_mesh("holes", points, faces).data.materials.append(surface("hole"))
    shell.others(options, f"{sex}_Middle", kit.plain("shirt", (0.30, 0.26, 0.20), 0.95), kit.plain("iron", (0.10, 0.10, 0.11), 0.45))
    print("## faces", sum(len(t.data.polygons) for t in bpy.data.objects if t.type == "MESH"), flush=True)


def seen_from(aim, view, light, path, wide):
    """One picture. `light`: "sun" lights what is seen, "shade" is the game's own sun where it shines towards the camera."""
    import bpy

    for thing in [t for t in bpy.data.objects if t.type == "CAMERA"]:
        bpy.data.objects.remove(thing)
    game = {"game": 25.0, "gameback": 205.0}
    turn = game[view] if view in game else (grey.NEAR if view in grey.NEAR else mg.VIEWS)[view][0]
    aim((40.0 if light == "sun" else dungeon_light.SUN_YAW) - turn)
    if view in game:
        far, steep, degrees, dots = mg.GAME
        down = math.radians(steep)
        kit.camera(mg.turned((0, -far * math.cos(down), 90 + far * math.sin(down)), turn), (0, 0, 90), degrees)
        kit.picture(path, (dots, dots), look=gear_stage.LOOK)
        return
    if view in grey.NEAR:
        _, at, far, over, width, tall = grey.NEAR[view]
    else:
        _, high, far, over, width, tall = mg.VIEWS[view]
        at = (0, 0, high)
    kit.camera(np.array(mg.turned((0, -far, over), turn)) + at, at, 2 * math.degrees(math.atan(0.5 * width / far)))
    kit.picture(path, (wide, int(wide * tall)), look=gear_stage.LOOK)


def main(words):
    options = dict(w.split("=", 1) for w in words if "=" in w)
    work, sex = (w for w in words if "=" not in w)
    kit.fresh_scene()
    kit.use_graphics_card(int(options.get("samples", 96)))
    dressed(work, sex, float(options.get("condition", 0.6)), options)
    aim = gear_stage.light()
    for light in options.get("light", "sun").split(","):
        for view in options.get("views", "front").split(","):
            seen_from(aim, view, light, pathlib.Path(work) / f"real_{sex}{options.get('word', '')}_{view}_{light}.png", int(options.get("wide", 900)))
    print("## made", sex, options.get("views"), flush=True)


if __name__ == "__main__" and "--" in sys.argv:
    main(sys.argv[sys.argv.index("--") + 1:])
