"""Shell and thorns in colour: shell, horn, leather, linen and hair on the stage every look of gear is judged on (`gear_stage.py`).

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_shell_real.py --
    B <bodies' folder> <the leather's work folder> <work folder> Man_Middle [views=shoulder,backnear,...] [light=sun,shade] [slots=HEAD,...] [word=_1] [condition=0.6] [samples=96]

THE SHELL (`shell`) is no photographed material, for no free library has one. Its large form, rim, ridges, pits and growth lines are
geometry (`player_shell.py`), its fine surface is photographed: the height of `Wood062` a tenth of a millimetre deep for long streaks,
`Leather037` for a trace of pits (more of it reads as leather), the scratches of `Leather014`, smears and dirt (`Smear001`, `SurfaceImperfections017`) in the roughness. It is not metal. What keeps it from being plastic: the
colour changes within every shell (dark amber brown with black blotches, lighter where it is thin), the grooves are rough and dirty, the
crown is rubbed, and scratches and dust break every highlight. It keeps the names `real_surfaces.LABELS`, so the same bake reads it.

Views: `three` and `threefront` from three metres; `shoulder`, `backnear`, `belly`, `spike`, `joint` near; `game` and `gamefront` the game's own camera, the person
135 dots high at a third of the picture's size. Lengths are centimetres, front -Y, left +X. Pictures go into the work folder, outside git.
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
import player_clothes_body as pb  # noqa: E402
import player_mail_grey as mg  # noqa: E402
import player_shell as ps  # noqa: E402
import player_shell_worn as worn  # noqa: E402
import real_surfaces as rs  # noqa: E402

LEATHER = rs.Look("Leather014", "leather", tone=(0.0135, 0.0088, 0.0064), keep=0.25, depth=0.02, rough=(0.08, 1.0), bare=(0.13, 0.085, 0.055))
LINEN = rs.Look("rough_linen", "cloth", tone=(0.034, 0.029, 0.024), keep=0.1, depth=0.03, turn=False, bare=(0.11, 0.095, 0.08))
STRAP = rs.Look("brown_leather", "leather", tone=(0.024, 0.014, 0.008), keep=0.2, depth=0.02, rough=(0.03, 1.0), bare=(0.17, 0.11, 0.065), size=0.4)
BRONZE = rs.Look("Metal048C", "steel", tone=(0.120, 0.072, 0.032), keep=0.2, depth=0.012, rough=(0.14, 0.9), size=0.5)
LOOKS = {"leather": LEATHER, "linen": LINEN, "strap": STRAP, "bronze": BRONZE}
SKIN, HAIR = ((0.42, 0.27, 0.20), 0.55), ((0.060, 0.034, 0.017), 0.75)
# the shell's colours, linear
TAN = (0.190, 0.118, 0.062)                            # the crown's own pale field, as on the real beetle: it makes the back read in shade
BROWN, BLACK, AMBER = (0.073, 0.040, 0.0205), (0.0090, 0.0066, 0.0052), (0.060, 0.029, 0.0125)
PALE, RIM = (0.165, 0.105, 0.052), (0.0095, 0.0075, 0.0065)
ROOT, HORN, TIP, TORN = (0.050, 0.027, 0.013), (0.165, 0.112, 0.060), (0.014, 0.009, 0.007), (0.185, 0.125, 0.070)
DUST = (0.060, 0.047, 0.034)
#: near views: (turn of the figure, place looked at, how wide in degrees, how far away, how high over the place the camera stands)
NEAR = {"shoulder": (142.0, (21.0, 2.0, 141.0), 7.4, 300.0, 70.0), "backnear": (186.0, (0.0, 8.0, 131.0), 9.6, 300.0, 60.0), "belly": (-14.0, (0.0, -12.0, 111.5), 7.4, 300.0, 30.0),
        "joint": (184.0, (2.0, 12.0, 134.0), 3.6, 300.0, 50.0), "spike": (150.0, (23.0, 4.0, 148.0), 3.4, 300.0, 60.0)}
#: the views of the grey sheet: turn, height looked at, how far away, how high over it, how wide, how tall against its width
STAND = {**mg.VIEWS, "front": (0.0, 97.0, 640.0, 4.0, 114.0, 1.8), "head": (35.0, 167.0, 260.0, 8.0, 56.0, 1.0), "headfront": (0.0, 168.0, 260.0, 2.0, 52.0, 1.0), "headside": (90.0, 168.0, 260.0, 4.0, 52.0, 1.0), "headback": (205.0, 163.0, 260.0, 20.0, 60.0, 1.0)}          # room for the horn
TURNS = {"three": 152.0, "threefront": 24.0, "gameback": 205.0, "game": 25.0}


def flat(n, path, at, size, data=True, shift=0.0, long=1.0):
    """A picture read by the shell's own flat coordinates, its rows running along the shell; `long` stretches it along them."""
    x, y, z = n.parts(at)
    return n.picture(path, data, n.together(n.math("ADD", n.math("DIVIDE", y, size * long), n.math("MULTIPLY", z, 0.37 + shift)), n.math("ADD", n.math("DIVIDE", x, size), shift)))


def noise(n, at, scale, detail=3.0, twist=0.0, stretch=(1.0, 1.0, 1.0), rough=0.6):
    node = n.new("TexNoise", noise_dimensions="3D")
    n.put(node.inputs["Vector"], n.vector("MULTIPLY", at, stretch))
    for name, value in (("Scale", scale), ("Detail", detail), ("Distortion", twist), ("Roughness", rough)):
        n.put(node.inputs[name], value)
    return node.outputs[0]


def shell(name="shell", condition=0.6):
    """The surface of every shell and spike; what a place is comes from the marks on the points (`player_shell.MARKS`)."""
    import bpy

    material = bpy.data.materials.new(name)
    material.use_nodes = True
    n = rs.Nodes(material)
    skin = next(node for node in n.tree.nodes if node.type == "BSDF_PRINCIPLED")
    mark = {k: n.new("Attribute", attribute_name=k).outputs["Fac"] for k in ps.MARKS}
    at = n.new("Attribute", attribute_name="place").outputs["Vector"]
    wood, hide, scar = rs.files("Wood062"), rs.files("Leather037"), rs.files("Leather014")
    streak = n.light_of(flat(n, wood["height"], at, 26.0, long=1.6))
    slow = n.light_of(flat(n, wood["height"], at, 90.0, shift=0.31, long=1.3))
    pits = n.light_of(flat(n, hide["height"], at, 11.0))
    scratched = [n.step(n.light_of(flat(n, scar["rough"], at, size, shift=k)), 0.60, 0.74) for size, k in ((17.0, 0.13), (9.0, 0.57))]
    scratch = n.math("MAXIMUM", scratched[0], n.math("MULTIPLY", scratched[1], 0.7))
    smear = n.light_of(flat(n, next((rs.HOME / "ambientcg/Smear001").glob("*_Roughness.jpg")), at, 15.0, shift=0.21))
    dirt = n.light_of(flat(n, next((rs.HOME / "ambientcg/SurfaceImperfections017").glob("*_Opacity.jpg")), at, 24.0))
    shape = n.new("NewGeometry")
    bevel = n.new("Bevel", samples=6)
    n.put(bevel.inputs["Radius"], 0.12)
    closed = n.new("AmbientOcclusion", samples=8)
    n.put(closed.inputs["Distance"], 2.5)
    hollows = n.math("SUBTRACT", 1.0, n.step(closed.outputs["AO"], 0.40, 0.92))
    edges = n.step(n.math("SUBTRACT", 1.0, n.vector("DOT_PRODUCT", bevel.outputs[0], shape.outputs["Normal"])), 0.01, 0.2)

    # THE CLEAN SHELL: brown, unevenly blotched with black, amber where it is thin
    black = n.math("MULTIPLY", mark["spot"], n.math("ADD", 0.80, n.math("MULTIPLY", streak, 0.25)), clamp=True)
    tone = n.math("ADD", 0.58, n.math("ADD", n.math("MULTIPLY", streak, 0.16), n.math("MULTIPLY", noise(n, at, 0.5, 3.0, 0.3), 0.70)))
    ground = n.mix(n.math("MULTIPLY", mark["pale"], n.math("ADD", 0.70, n.math("MULTIPLY", n.math("SUBTRACT", noise(n, at, 0.33, 3.0, 0.3), 0.5), 0.9)), clamp=True), BROWN, TAN)
    ground = n.mix(n.math("MULTIPLY", mark["thin"], 0.85), ground, AMBER)
    colour = n.mix(n.math("MULTIPLY", black, n.math("SUBTRACT", 1.0, n.math("MULTIPLY", mark["thin"], 0.45))), ground, BLACK)
    colour = n.mix(n.math("MULTIPLY", mark["grow"], 0.42), colour, PALE)
    colour = n.mix(mark["rim"], colour, RIM)
    horn = n.mix(n.step(mark["tip"], 0.02, 0.26), ROOT, HORN)
    horn = n.mix(n.step(mark["tip"], 0.38, 0.74), horn, TIP)
    horn = n.mix(n.math("MULTIPLY", n.step(noise(n, at, 1.5, 3.0, 0.5, (1.0, 0.35, 1.0)), 0.5, 0.68), 0.55), horn, ROOT)
    horn = n.mix(n.math("MULTIPLY", mark["grow"], 0.35), horn, n.vector("SCALE", HORN, scale=1.35))
    colour = n.mix(mark["horn"], colour, horn)
    colour = n.mix(mark["chip"], colour, n.vector("SCALE", TORN, scale=n.math("ADD", 0.45, n.math("MULTIPLY", streak, 1.0))))
    colour = n.vector("SCALE", colour, scale=tone)
    colour = n.mix(n.math("MULTIPLY", n.math("MAXIMUM", mark["groove"], hollows), 0.45), colour, rs.DIRT)
    roughness = n.math("ADD", 0.30, n.math("ADD", n.math("MULTIPLY", slow, 0.16), n.math("MULTIPLY", n.math("SUBTRACT", streak, 0.5), 0.12)))
    roughness = n.math("ADD", roughness, n.math("MULTIPLY", dirt, 0.24))
    roughness = n.math("ADD", n.math("SUBTRACT", roughness, n.math("MULTIPLY", smear, 0.05)), n.math("MULTIPLY", mark["dull"], 0.16))
    roughness = n.math("ADD", roughness, n.math("MULTIPLY", n.step(noise(n, at, 0.55, 4.0, 0.6), 0.50, 0.58), 0.20))          # dull patches 2 to 4 cm apart: no highlight runs on
    roughness = n.math("ADD", roughness, n.math("MULTIPLY", mark["horn"], 0.08))
    roughness = n.blend(n.math("MULTIPLY", n.math("MAXIMUM", mark["groove"], hollows), 0.9), roughness, 0.78)
    roughness = n.blend(mark["chip"], roughness, 0.88)
    colour, roughness, metal = n.kept("clean colour", colour, True), n.kept("clean rough", roughness), n.kept("clean metal", 0.0)

    # HOW EARLY EACH PLACE WEARS: rubbed and scratched, dirty, cracked and chipped
    up = n.math("SUBTRACT", streak, 0.5)
    rubbed = n.math("MAXIMUM", n.math("MULTIPLY", edges, 0.8), n.math("MULTIPLY", mark["high"], 0.72))
    rubbed = n.math("ADD", n.math("MULTIPLY", rubbed, n.math("ADD", 1.0, n.math("MULTIPLY", up, 1.5))), n.math("MULTIPLY", n.math("SUBTRACT", slow, 0.5), 0.35))
    rubbed = n.math("MAXIMUM", rubbed, n.math("MULTIPLY", scratch, 0.92), clamp=True)
    dirty = n.math("MAXIMUM", n.math("MULTIPLY", mark["groove"], 0.95), n.math("MULTIPLY", hollows, 0.95))
    dirty = n.math("ADD", n.math("MULTIPLY", dirty, n.math("SUBTRACT", 1.0, up)), n.math("ADD", n.math("MULTIPLY", dirt, 0.75), n.math("MULTIPLY", n.math("SUBTRACT", noise(n, at, 0.16, 4.0, 0.6), 0.5), 0.9)), clamp=True)
    cracks = n.new("TexVoronoi", feature="DISTANCE_TO_EDGE")
    n.put(cracks.inputs["Vector"], n.vector("ADD", n.vector("MULTIPLY", at, (1.0, 0.4, 1.0)), n.vector("SCALE", n.together(noise(n, at, 0.9), noise(n, at, 1.1)), scale=1.6)))
    n.put(cracks.inputs["Scale"], 0.42)
    line = n.math("SUBTRACT", 1.0, n.step(cracks.outputs["Distance"], 0.004, 0.018))
    broken = n.math("MAXIMUM", mark["chip"], n.math("MULTIPLY", line, n.math("ADD", n.math("MULTIPLY", mark["thin"], 0.75), n.step(noise(n, at, 0.2, 2.0), 0.58, 0.72)), clamp=True), clamp=True)
    wear = n.new("CombineColor", label="wear", name="wear")
    for socket, value in zip(wear.inputs, (rubbed, dirty, broken), strict=False):
        n.put(socket, value)
    state = n.new("Value", label="Condition", name="Condition")
    state.outputs[0].default_value = condition
    on = [n.step(value, state.outputs[0], n.math("ADD", state.outputs[0], 0.3)) for value in (rubbed, dirty, broken)]
    bare = n.mix(mark["horn"], n.vector("ADD", n.vector("SCALE", colour, scale=1.25), (0.040, 0.027, 0.016)), n.vector("ADD", n.vector("SCALE", colour, scale=1.1), (0.04, 0.03, 0.02)))
    colour, roughness = n.mix(n.math("MULTIPLY", on[0], 0.75), colour, bare), n.math("ADD", roughness, n.math("MULTIPLY", on[0], 0.10))
    roughness = n.blend(n.math("MULTIPLY", scratch, on[0]), roughness, 0.80)
    colour, roughness = n.mix(n.math("MULTIPLY", on[2], 0.5), colour, n.mix(mark["chip"], (0.007, 0.005, 0.004), TORN)), n.blend(on[2], roughness, 0.88)
    colour, roughness = n.mix(n.math("MULTIPLY", on[1], 0.58), colour, DUST), n.blend(n.math("MULTIPLY", on[1], 0.85), roughness, 0.92)
    roughness = n.math("SUBTRACT", roughness, n.math("MULTIPLY", n.step(state.outputs[0], 0.6, 1.0), 0.10), clamp=True)
    relief = n.math("ADD", n.math("MULTIPLY", streak, 0.24), n.math("MULTIPLY", pits, 0.045))                         # of 0.2 mm
    relief = n.math("SUBTRACT", relief, n.math("ADD", n.math("MULTIPLY", n.math("MULTIPLY", scratch, on[0]), 0.55), n.math("MULTIPLY", n.math("MULTIPLY", line, on[2]), 0.9)))
    relief = n.kept("height", relief)
    raised = n.new("Bump")
    for socket, value in (("Height", relief), ("Distance", 0.02), ("Strength", 1.0)):
        n.put(raised.inputs[socket], value)
    inside = shape.outputs["Backfacing"]
    for socket, value in (("Base Color", n.mix(inside, colour, rs.BEHIND)), ("Roughness", n.blend(inside, roughness, 1.0)), ("Metallic", metal), ("Normal", raised.outputs[0]), ("Specular IOR Level", n.blend(inside, 0.5, 0.0))):
        n.put(skin.inputs[socket], value)
    return material


def mesh_of(name, points, faces):
    """A large net, quickly."""
    import bpy

    mesh = bpy.data.meshes.new(name)
    faces = np.asarray(faces)
    three = faces[:, 2] == faces[:, 3]
    counts = np.where(three, 3, 4)
    loops = faces[np.stack([np.ones(len(faces), bool)] * 3 + [~three], 1)]
    mesh.vertices.add(len(points))
    mesh.vertices.foreach_set("co", np.asarray(points, np.float32).ravel())
    mesh.loops.add(len(loops))
    mesh.loops.foreach_set("vertex_index", loops.astype(np.int32))
    mesh.polygons.add(len(faces))
    mesh.polygons.foreach_set("loop_start", np.concatenate([[0], np.cumsum(counts)[:-1]]).astype(np.int32))
    mesh.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
    mesh.update(calc_edges=True)
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(thing)
    return thing


def dressed(parts, body, state):
    made = {}

    def surface(kind):
        if kind not in made:
            if kind in ("horn", "jaw"):
                return surface("shell")                     # one material: the marks say what is shell and what is horn
            if kind == "void":
                made[kind] = rs.nothing()
            elif kind == "shell":
                made[kind] = shell(condition=state)
            elif kind == "hair":
                made[kind] = kit.plain("hair", *HAIR)
            else:
                made[kind] = rs.surface(kind, LOOKS[kind], state)
        return made[kind]
    kit.new_mesh("skin", body.corners, body.faces).data.materials.append(kit.plain("skin", *SKIN))
    for i, (name, part) in enumerate(parts.items()):
        thing = mesh_of(name, part["points"], part["faces"]) if part["faces"].shape[1] == 4 else kit.new_mesh(name, part["points"], part["faces"])
        thing.data.materials.append(surface(part["kind"]))
        rs.painted(thing, "panel", np.full(len(thing.data.polygons), 3.0 + i), on_faces=True)
        rs.painted(thing, "touch", np.full(len(part["points"]), 0.15))
        if part["marks"] is not None:
            for k, v in part["marks"].items():
                rs.painted(thing, k, v)
            kept = thing.data.attributes.new("place", "FLOAT_VECTOR", "POINT")
            kept.data.foreach_set("vector", np.asarray(part["place"], np.float32).ravel())


def others(options, name, cloth, iron):
    """What a piece worn alone is seen over: the plain linen (`under=<its folder>`), another set's pieces (`iron=<file>,...`)."""
    import bpy

    if "under" in options:
        linen = np.load(pathlib.Path(options["under"]) / f"game_{name}.npz")
        for piece in ("shirt", "trousers"):
            kit.new_mesh(piece, linen[piece], linen[f"{piece}_faces"]).data.materials.append(cloth)
    for path in options["iron"].split(",") if "iron" in options else ():
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=path)
        for thing in [k for k in bpy.data.objects if k not in before]:
            if thing.type == "MESH":
                corners = np.array([thing.matrix_world @ v.co for v in thing.data.vertices]) * bpy.context.scene.unit_settings.scale_length          # the importer answers the scene's own unit
                kit.new_mesh("iron", corners, [q.vertices[:] for q in thing.data.polygons]).data.materials.append(iron)
        for thing in [k for k in bpy.data.objects if k not in before and not k.name.startswith("iron")]:
            bpy.data.objects.remove(thing)


def turned(place, degrees):
    a = math.radians(degrees)
    x, y, z = place
    return (x * math.cos(a) - y * math.sin(a), x * math.sin(a) + y * math.cos(a), z)


def seen_from(aim, view, light, path, wide=1000):
    """One picture. `light`: "sun" lights what is seen, "shade" is the game's own sun where it shines towards the camera."""
    import bpy

    for thing in [t for t in bpy.data.objects if t.type == "CAMERA"]:
        bpy.data.objects.remove(thing)
    turn = (NEAR if view in NEAR else STAND)[view][0] if view not in TURNS else TURNS[view]
    aim((40.0 if light == "sun" else dungeon_light.SUN_YAW) - turn)
    if view in NEAR:
        _, at, broad, far, over = NEAR[view]
        way = np.array(turned((0, -far, over), turn))
        kit.camera(tuple(np.array(at) + way), at, broad)
        kit.picture(path, (wide, wide), look=gear_stage.LOOK)
    elif view in STAND:
        _, high, far, over, width, tall = STAND[view]
        shift = (38.0, 4.0, 0.0) if view == "arm" else (0.0, 0.0, 0.0)
        kit.camera(np.array(turned((0, -far, high + over), turn)) + shift, (shift[0], shift[1], high), 2 * math.degrees(math.atan(width / 2 / far)))
        kit.picture(path, (wide, int(wide * tall)), look=gear_stage.LOOK)
    elif view.startswith("game"):
        far, down = 800.0, math.radians(60)
        kit.camera(turned((0, -far * math.cos(down), 90 + far * math.sin(down)), turn), (0, 0, 90), 15.4)
        kit.picture(path, (600, 600), look=gear_stage.LOOK)
    else:
        kit.camera(turned((0, -300, 150), turn), (0, 0, 92), 21.0)
        kit.picture(path, (wide, int(wide * 1.75)), look=gear_stage.LOOK)
    print(f"## made {path.name}", flush=True)


def main(words):
    import time

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, leather, work, name = (w for w in words if "=" not in w)
    work = pathlib.Path(work)
    sex, which = name.split("_", 1)
    kit.fresh_scene()
    kit.use_graphics_card(int(options.get("samples", 96)))
    body = pb.body_now(pathlib.Path(bodies), sex, which)
    began = time.time()
    told = np.load(pathlib.Path(leather) / f"leather_{name}_s5.npz")
    parts = worn.build(body, (np.asarray(told["trousers"], float), np.asarray(told["trousers_faces"])), tuple(options.get("slots", ",".join(worn.SLOTS)).split(",")))
    print("## built in", round(time.time() - began), "s", {k: len(v["points"]) for k, v in parts.items()}, flush=True)
    dressed(parts, body, float(options.get("condition", 0.6)))
    others(options, name, kit.plain("shirt", (0.30, 0.26, 0.20), 0.95), kit.plain("iron", (0.10, 0.10, 0.11), 0.45))
    aim = gear_stage.light()
    for light in options.get("light", "sun").split(","):
        for view in options.get("views", "three").split(","):
            seen_from(aim, view, light, work / f"shell_{name}_{view}_{light}{options.get('word', '')}.png", int(options.get("wide", 1000)))


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:])
