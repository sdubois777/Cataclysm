"""The Voidling as the game gets it: one light body with one set of pictures, on the skeleton's bones.

    blender --background --factory-startup --python voidling_game.py -- <what> <folder> [<seed> ...]

`bake` makes the skin and every piece fine and light, and photographs the fine ones onto the light ones: `voidling_colour.png`,
`voidling_normal.png` (Unreal's way round, green turned), `voidling_rough_shade_glow.png` and the light parts as `light.npz`.
`body` puts one Voidling together for each seed and writes `voidling_<seed>.blend`; `look` also makes pictures of it.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import numpy as np  # noqa: E402
import pieces  # noqa: E402
import voidling  # noqa: E402
import voidling_rig as rig  # noqa: E402
from field import bone_weights, keep_most, ridges  # noqa: E402

bpy = kit.bpy
SIZE = 2048
SKIN_FACES = 4300
#: Of a whole Voidling. One with more leaves out strands of flesh at its lower lip.
MOST_TRIANGLES = 15000
SKIN_BOX = (0.0, 0.30, 1.0, 0.70)
EYE_TILES = {"eye_open": (0.0, 0.0, 0.2), "eye_half": (0.2, 0.0, 0.2), "eye_slit": (0.4, 0.0, 0.2)}
ROUND = {"tentacle": ((0.0, 0.25, 1.0, 0.05), 6, (0, 0.022, 0.065, 0.15, 0.26, 0.38, 0.51, 0.64, 0.77, 0.89, 1)), "strand": ((0.0, 0.20, 1.0, 0.05), 5, 9),
         "tooth": ((0.6, 0.10, 0.2, 0.10), 6, (0, 0.05, 0.13, 0.2, 0.6, 1)), "tooth_broken": ((0.6, 0.0, 0.2, 0.10), 6, (0, 0.05, 0.13, 0.2, 0.62)),
         "tooth_2": ((0.8, 0.15, 0.2, 0.05), 4, (0, 0.08, 0.2, 0.6, 1)), "tooth_3": ((0.8, 0.10, 0.2, 0.05), 4, (0, 0.09, 0.2, 1)),
         "tooth_4": ((0.8, 0.05, 0.2, 0.05), 4, (0, 0.09, 0.2, 1)), "tooth_5": ((0.8, 0.0, 0.2, 0.05), 4, (0, 0.09, 0.2, 1))}
#: How light the bone of each ring of teeth is, from the lip inward: only the last goes into the dark.
BONE = {"tooth": 1.0, "tooth_2": 0.95, "tooth_3": 0.80, "tooth_4": 0.62, "tooth_5": 0.30}
KINDS = (*EYE_TILES, *ROUND)


# materials of the fine shapes ------------------------------------------------------------------------------------------


def skin_material():
    n = kit.Nodes("fine_skin")
    open_, flesh, pale, throat = (n.layer(k) for k in ("open", "flesh", "pale", "throat"))
    fine, wide = n.noise(1.5, 6, 0.65), n.noise(7, 4, 0.55)
    dark = n.mix((0.006, 0.005, 0.006), (0.022, 0.017, 0.020), n.fit(wide, 0.40, 0.68))
    dark = n.mix(dark, (0.085, 0.072, 0.074), n.math("MULTIPLY", n.fit(open_, 0.86, 1.0), n.fit(fine, 0.50, 0.75, 0, 0.45)))
    # THE WHOLE CREATURE IS ONE SLIMY BLACK, the lips too: the project owner's word of 2026-12-23. What was pale flesh is
    # only a little warmer than the rest and wetter, so that a fold or a lip still shows its shape.
    sick = n.mix((0.026, 0.019, 0.020), (0.012, 0.007, 0.010), n.fit(wide, 0.42, 0.66))
    sick = n.mix(sick, (0.050, 0.040, 0.040), n.fit(fine, 0.58, 0.78, 0, 0.45))
    veins = n.math("MULTIPLY", n.fit(n.cells(5.5), 0.055, 0.0), n.fit(n.noise(8, 2), 0.42, 0.58))
    sick = n.mix(sick, (0.007, 0.003, 0.007), n.math("MULTIPLY", veins, 0.85))
    edge = n.math("ADD", pale, n.fit(n.noise(5, 6, 0.6), 0.32, 0.68, -0.42, 0.18))
    colour = n.mix(dark, sick, n.fit(edge, 0.20, 0.78))
    # THE INSIDE OF THE MOUTH and the rims of the eyes are the same wet black: "no pink anywhere", 2026-12-23.
    raw = n.mix((0.016, 0.010, 0.014), (0.007, 0.004, 0.007), n.fit(wide, 0.35, 0.65))
    colour = n.mix(colour, raw, flesh)
    colour = n.mix(colour, (0.005, 0.002, 0.006), n.fit(open_, 0.58, 0.15))
    n.set(Base_Color=colour, Roughness=n.math("MULTIPLY", n.fit(fine, 0.3, 0.7, 0.16, 0.44), n.fit(pale, 0.0, 1.0, 1.0, 0.55)), Specular_IOR_Level=0.6)
    n.set(Emission_Color=(1, 1, 1), Emission_Strength=n.math("MULTIPLY", throat, n.fit(wide, 0.35, 0.65, 0.0, 0.16)))
    lines = n.bump(n.noise(1.1, 4, 0.55, (1, 1, 0.35)), 0.16)
    n.set(Normal=n.bump(veins, 0.12, lines))
    return n.material


def tooth_material(light=1.0):
    """Black gum round the root, then bone; the teeth deeper in the mouth are darker."""
    n = kit.Nodes("fine_tooth")
    along, streaks = n.layer("tip"), n.noise(0.7, 4, 0.6, (1, 1, 0.12))
    colour = n.mix([0.30 * light, 0.20 * light, 0.115 * light], [0.70 * light, 0.61 * light, 0.45 * light], n.fit(along, 0.24, 0.62))
    colour = n.mix(colour, (0.13, 0.075, 0.045), n.fit(streaks, 0.52, 0.72, 0, 0.65))
    bone = n.math("ADD", along, n.fit(streaks, 0.3, 0.7, -0.02, 0.02))
    colour = n.mix((0.014, 0.009, 0.012), colour, n.fit(bone, 0.165, 0.205))
    n.set(Base_Color=colour, Roughness=n.math("MULTIPLY", n.fit(streaks, 0.3, 0.7, 0.18, 0.42), n.fit(bone, 0.165, 0.205, 0.7, 1.0)), Emission_Strength=0.0)
    return n.material


def eye_material():
    n = kit.Nodes("fine_eye")
    r, slit, streaks = n.layer("tip"), n.layer("slit"), n.noise(0.5, 4)
    white = n.mix((0.36, 0.27, 0.20), (0.17, 0.04, 0.11), n.fit(n.cells(1.3), 0.09, 0.0))
    colour = n.mix(white, (0.035, 0.005, 0.030), n.fit(r, 0.50, 0.80))
    inside = n.fit(r, 0.46, 0.40)
    colour = n.mix(colour, n.mix((0.30, 0.09, 0.62), (0.03, 0.004, 0.09), n.fit(streaks, 0.40, 0.60)), inside)
    colour = n.mix(colour, (0.001, 0.001, 0.001), n.fit(slit, 1.05, 0.90))
    n.set(Base_Color=colour, Roughness=0.05, Emission_Color=(1, 1, 1))
    bright = n.math("MULTIPLY", n.fit(slit, 0.95, 1.25), n.fit(slit, 3.6, 1.1, 0.10, 1.0))
    n.set(Emission_Strength=n.math("MULTIPLY", inside, n.math("MULTIPLY", bright, n.fit(streaks, 0.62, 0.40, 0.35, 1.0))))
    return n.material


def fine_objects(kind, parts, materials, place):
    made = []
    for part in parts:
        thing = kit.new_mesh(f"fine_{kind}", part.corners + place, part.faces)
        for name, values in part.layers.items():
            kit.paint(thing, name, values)
        thing.data.materials.append(materials[part.look])
        made.append(thing)
    return made


# the skin ---------------------------------------------------------------------------------------------------------------


def fine_skin(f):
    corners, faces = kit.quads_of(f)
    away = f.slope(corners)
    out, back, side = voidling.mouth_axes()
    ring = corners - voidling.MOUTH_MIDDLE
    deep = -(ring @ out)
    hollow = np.min([shape(corners) for shape in voidling.mouth_hollow()], axis=0)
    inside = np.clip((1.3 - hollow) / 1.6, 0, 1) * np.clip((deep + 3) / 4, 0, 1)
    to_lip = np.min([np.linalg.norm(corners - p, axis=1) for p in voidling.lip(np.linspace(0, 2 * np.pi, 48))], axis=0)
    x, y, z = corners.T
    rim = np.exp(-np.clip(to_lip - 3.5, 0, None) / 7.0)
    trunk = np.clip(1 - np.abs(x) / 27, 0, 1) ** 0.5 * np.clip(-away[:, 1] * 1.3 + 0.1, 0, 1) * np.clip((z - 70) / 10, 0, 1)
    inner = 0.85 * np.clip(-np.sign(x) * away[:, 0] * 1.4, 0, 1) * (np.where(np.abs(x) > 27, 1.0, 0.55 * (z < 78)))
    pale = np.clip(np.maximum(np.maximum(rim, trunk), inner) - 0.55 * np.clip(away[:, 2] - 0.35, 0, 1) * (1 - rim), 0, 1)
    pale *= 1 - np.clip((y - 6) / 9, 0, 1) * (np.abs(x) < 30)
    sinew = ridges(corners * (1, 1, 0.2), 4.4, 1, 2)
    folds = ridges(corners + 2 * np.sin(corners[:, ::-1] / 5), 6.5, 6, 2)
    gums = np.sin(np.arctan2(ring @ back / voidling.MOUTH_HIGH, ring @ side / voidling.MOUTH_WIDE) * 30) * inside
    lift = 1.1 * (sinew - 0.62) * (1 - inside) + 0.7 * (folds - 0.62) + 0.28 * gums
    # A ROLL OF GUM under every ring of teeth, and a groove between two rings.
    for _, sink, _, _ in voidling.TEETH:
        lift += 0.9 * np.exp(-(((deep - sink) / 1.1) ** 2)) * inside
    shade = f.shade(corners, away)
    corners = corners + away * lift[:, None]
    layers = {"open": np.clip(shade - 0.5 * np.clip(0.55 - sinew, 0, 1), 0, 1), "flesh": inside, "pale": pale,
              "throat": np.clip((deep - 13) / 14, 0, 1) ** 1.6 * inside, "tip": np.zeros(len(corners))}
    return pieces.Fine(corners, faces, layers, "skin")


def light_skin(fine: pieces.Fine, most=SKIN_FACES):
    """The same shape with few faces, unfolded into the upper part of the picture."""
    thing = kit.new_mesh("light_skin", fine.corners, fine.faces)
    bpy.context.view_layer.objects.active = thing
    thing.select_set(True)
    for kind, values in (("SMOOTH", {"factor": 0.5, "iterations": 4}), ("DECIMATE", {"ratio": most / (2 * len(fine.faces)), "use_collapse_triangulate": True})):
        change = thing.modifiers.new(kind, kind)
        for name, value in values.items():
            setattr(change, name, value)
        bpy.ops.object.modifier_apply(modifier=change.name)
    # MAKING IT LIGHT CAN LEAVE THE SAME FACE TWICE, which Blender would drop later, after its place in the picture is known.
    thing.data.validate()
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=np.radians(62), island_margin=0.004, margin_method="FRACTION", rotate_method="AXIS_ALIGNED")
    bpy.ops.uv.pack_islands(rotate=True, margin=0.004, margin_method="FRACTION", shape_method="CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")
    mesh = thing.data
    uv = np.empty(len(mesh.loops) * 2, np.float32)
    mesh.uv_layers.active.uv.foreach_get("vector", uv)
    uv = uv.reshape(-1, 2)
    span = uv.max(0)
    print("OM1 unfolded skin fills", span.round(3), "faces", len(mesh.polygons))
    uv = uv / span * (np.array(SKIN_BOX[2:]) - 0.006) + np.array(SKIN_BOX[:2]) + 0.003
    corners = np.array([v.co[:] for v in mesh.vertices])
    faces = [tuple(p.vertices) for p in mesh.polygons]
    places = [tuple(map(tuple, uv[p.loop_indices])) for p in mesh.polygons]
    bpy.data.objects.remove(thing)
    return pieces.Light(corners, faces, places, np.zeros(len(corners)))


def light_object(name, light: pieces.Light, corners=None):
    thing = kit.new_mesh(name, light.corners if corners is None else corners, light.faces)
    layer = thing.data.uv_layers.new(name="UVMap")
    layer.uv.foreach_set("vector", np.array([p for face in light.places for p in face], np.float32).ravel())
    return thing


# photographing the fine shapes onto the light ones -----------------------------------------------------------------------


def bake(folder, make_skin, make_material=skin_material, name="voidling", faces=SKIN_FACES, size=SIZE // 2):
    """`make_skin` answers the fine shape of the thing itself; the eyes, teeth and tentacles are the same for everything."""
    kit.fresh_scene()
    kit.use_graphics_card(8)
    materials = {"body": make_material(), "skin": skin_material(), "eye": eye_material(), **{ring: tooth_material(light) for ring, light in BONE.items()}}
    body = make_skin()
    body.look = "body"
    fine = {"skin": [body]}
    light = {"skin": light_skin(fine["skin"][0], faces)}
    for kind, tile in EYE_TILES.items():
        fine[kind], light[kind] = pieces.fine_eye(kind, kit.quads_of), pieces.light_eye(kind, tile)
    for kind, (box, sides, rings) in ROUND.items():
        fine[kind], light[kind] = pieces.fine_round(kind), pieces.light_round(kind, box, sides, rings)
    target = kit.plain("target", (1, 1, 1))
    node = target.node_tree.nodes.new("ShaderNodeTexImage")
    target.node_tree.nodes.active = node
    pairs = []
    for k, kind in enumerate(light):
        place = np.array((400.0 * k, 0, 0))
        scale = pieces.EYE if kind.startswith("eye") else 1.0
        low = light_object(f"light_{kind}", light[kind], light[kind].corners * scale + place)
        low.data.materials.append(target)
        pairs.append((kind, fine_objects(kind, fine[kind], materials, place), low))
    scene = bpy.context.scene
    scene.render.bake.margin = 10
    images = {}
    for what in ("DIFFUSE", "NORMAL", "ROUGHNESS", "EMIT", "AO"):
        image = images[what] = bpy.data.images.new(what, SIZE, SIZE, float_buffer=what == "NORMAL", is_data=what != "DIFFUSE")
        node.image = image
        scene.cycles.samples = {"AO": 48, "NORMAL": 4}.get(what, 4)
        for kind, high, low in pairs:
            low.hide_render = True
            bpy.ops.object.select_all(action="DESELECT")
            for thing in high:
                thing.select_set(True)
            low.hide_render = False
            low.select_set(True)
            bpy.context.view_layer.objects.active = low
            reach = (2.6 if name == "voidling" else 4.5) if kind == "skin" else 1.6 if kind.startswith("eye") else 0.8
            for other in pairs:
                other[2].hide_render = other[2] is not low
            bpy.ops.object.bake(type=what, pass_filter={"COLOR"} if what == "DIFFUSE" else set(), use_selected_to_active=True,
                                cage_extrusion=reach, max_ray_distance=reach * 2.4, use_clear=False, margin=10,
                                normal_g="NEG_Y", normal_space="TANGENT")
        print("OM1 baked", what)
    data = {}
    for what, image in images.items():
        flat = np.empty(SIZE * SIZE * 4, np.float32)
        image.pixels.foreach_get(flat)
        data[what] = flat.reshape(SIZE, SIZE, 4)
    packed = np.ones((SIZE, SIZE, 4), np.float32)
    packed[..., 0], packed[..., 1], packed[..., 2] = data["ROUGHNESS"][..., 0], data["AO"][..., 0], data["EMIT"][..., 0]
    data["NORMAL"][..., 3] = data["DIFFUSE"][..., 3] = 1
    empty = np.abs(data["NORMAL"][..., :3]).sum(-1) < 0.05
    data["NORMAL"][empty] = (0.5, 0.5, 1, 1)
    for what, pixels, is_data in (("colour", data["DIFFUSE"], False), ("normal", data["NORMAL"], True), ("rough_shade_glow", packed, True)):
        image = bpy.data.images.new(what, SIZE, SIZE, is_data=is_data)
        image.pixels.foreach_set(pixels.ravel())
        image.scale(size, size)
        image.filepath_raw = str(folder / f"{name}_{what}.png")
        image.file_format = "PNG"
        image.save()
    flat = {}
    for kind, one in light.items():
        flat[f"{kind}/corners"], flat[f"{kind}/along"] = one.corners, one.along
        flat[f"{kind}/sizes"] = np.array([len(face) for face in one.faces])
        flat[f"{kind}/faces"] = np.concatenate(one.faces)
        flat[f"{kind}/places"] = np.array([p for face in one.places for p in face])
    np.savez(folder / "light.npz", **flat)
    print("OM1 light parts", {k: sum(len(face) - 2 for face in v.faces) for k, v in light.items()})


def light_parts(folder):
    flat, out = np.load(folder / "light.npz"), {}
    for kind in ("skin", *KINDS):
        cuts = np.cumsum(flat[f"{kind}/sizes"])[:-1]
        faces = [tuple(map(int, x)) for x in np.split(flat[f"{kind}/faces"], cuts)]
        places = [tuple(map(tuple, x)) for x in np.split(flat[f"{kind}/places"], cuts)]
        out[kind] = pieces.Light(flat[f"{kind}/corners"], faces, places, flat[f"{kind}/along"])
    return out


# one body -----------------------------------------------------------------------------------------------------------------


def skin_weights(f, light):
    """What the skin hangs on: the nearest parts of the body, and round the mouth its own bones instead of those."""
    names, share = bone_weights(f.hung, light.corners, 3.2, 99)
    round_mouth, mine = rig.mouth_shares(light.corners)
    names, share = [*names, *round_mouth], np.hstack((share * (1 - mine.sum(1, keepdims=True)), mine))
    near = np.zeros((len(light.corners), len(light.corners)), np.float32)
    for face in light.faces:
        for a in face:
            near[a, list(face)] = 1
    near /= near.sum(1, keepdims=True)
    for _ in range(3):
        share = near @ share
    return names, keep_most(share)


def assemble(f, joints, light, seed):
    """All corners, faces, picture places, bone shares and the two numbers the swaying reads, for one Voidling."""
    bones, share = skin_weights(f, light["skin"])
    names = list(rig.NAMES)
    whole = np.zeros((len(share), len(names)))
    whole[:, [names.index(b) for b in bones]] = share
    parts = [(light["skin"].corners, light["skin"], whole, np.zeros((len(share), 2)))]
    rng = np.random.default_rng(seed + 1000)
    for piece in voidling.dress(f, joints, seed):
        one = light[piece.kind]
        if piece.path is not None:
            corners = pieces.bent(one, piece.path, piece.size)
        elif piece.kind.startswith("eye"):
            corners = pieces.set_down(one, piece.place, piece.out, piece.size, piece.turn)
        else:
            corners = pieces.set_down(one, piece.place, piece.out, piece.size / pieces.TOOTH_LONG, piece.turn)
        mine = np.zeros((len(corners), len(names)))
        if piece.hung:
            found, near = bone_weights(piece.hung, corners, 1.6)
            mine[:, [names.index(b) for b in found]] = near
        elif piece.bone:
            mine[:, names.index(piece.bone)] = 1
        else:
            mine[:] = whole[np.argmin(np.linalg.norm(light["skin"].corners - piece.place, axis=1))]
        if piece.row:
            row, along = rig.row_shares(piece.row, one.along)
            mine *= 1 - along.sum(1, keepdims=True)
            mine[:, [names.index(b) for b in row]] += along
            mine = keep_most(mine)
        parts.append((corners, one, mine, np.stack((piece.sway * one.along**1.4, np.full(len(corners), rng.random())), 1)))
    return names, parts


def build(f, joints, light, seed):
    names, parts = assemble(f, joints, light, seed)
    while sum(len(face) - 2 for part in parts for face in part[1].faces) > MOST_TRIANGLES:
        del parts[max(k for k, part in enumerate(parts) if part[1] is light["strand"])]
    corners, faces, places, first = [], [], [], 0
    for c, one, share, _ in parts:
        corners.append(voidling.shaped(c, share, names, joints, seed))
        faces += [tuple(k + first for k in face) for face in one.faces]
        places += one.places
        first += len(c)
    thing = light_object(f"voidling_{seed}", pieces.Light(np.vstack(corners), faces, places, None))
    share, sway = np.vstack([p[2] for p in parts]), np.vstack([p[3] for p in parts])
    for k, name in enumerate(names):
        group = thing.vertex_groups.new(name=name)
        for i in np.nonzero(share[:, k] > 0)[0]:
            group.add([int(i)], float(share[i, k]), "REPLACE")
    colour = thing.data.color_attributes.new("Col", "BYTE_COLOR", "CORNER")
    which = np.empty(len(thing.data.loops), int)
    # THE BLUE OF A CORNER'S COLOUR is how pale the whole creature is, which the game's material reads.
    tone = np.full(len(which), np.random.default_rng(seed + 7000).random())
    thing.data.loops.foreach_get("vertex_index", which)
    colour.data.foreach_set("color", np.c_[sway[which], tone, np.ones(len(which))].astype(np.float32).ravel())
    print("OM1 voidling", seed, "triangles", sum(len(x) - 2 for x in faces), "corners", len(share), "bones", len(names))
    return thing


def game_material(folder, thing="voidling"):
    """The pictures as the game will show them."""
    n = kit.Nodes(thing)
    made = {}
    for name in ("colour", "normal", "rough_shade_glow"):
        node = n.tree.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(folder / f"{thing}_{name}.png"))
        if name != "colour":
            node.image.colorspace_settings.name = "Non-Color"
        made[name] = node.outputs[0]
    parts = n.tree.nodes.new("ShaderNodeSeparateColor")
    n.put(parts.inputs[0], made["rough_shade_glow"])
    turn = n.tree.nodes.new("ShaderNodeSeparateColor")
    n.put(turn.inputs[0], made["normal"])
    back = n.tree.nodes.new("ShaderNodeCombineColor")
    n.put(back.inputs[0], turn.outputs[0])
    n.put(back.inputs[1], n.math("SUBTRACT", 1.0, turn.outputs[1]))
    n.put(back.inputs[2], turn.outputs[2])
    normal = n.tree.nodes.new("ShaderNodeNormalMap")
    n.put(normal.inputs["Color"], back.outputs[0])
    n.set(Base_Color=n.mix((0, 0, 0), made["colour"], n.fit(parts.outputs[1], 0.0, 0.8, 0.25, 1)), Roughness=parts.outputs[0])
    n.set(Normal=normal.outputs[0], Emission_Color=(0.36, 0.09, 1.0), Emission_Strength=n.math("MULTIPLY", parts.outputs[2], 2.2))
    return n.material


def void_light():
    """A floor and light like the Void's in the game: plain dark grey, even light from above."""
    floor = kit.new_mesh("floor", [(-3000, -3000, 0), (3000, -3000, 0), (3000, 3000, 0), (-3000, 3000, 0)], [(0, 1, 2, 3)], False)
    floor.data.materials.append(kit.plain("floor", (0.036, 0.033, 0.034), 0.85))
    kit.lamp((-260, -160, 620), (0, 0, 40), 260, 300, (1.0, 0.95, 0.9))
    kit.lamp((330, 380, 420), (0, 0, 60), 200, 160, (0.72, 0.74, 1.0))
    kit.background((0.45, 0.45, 0.52), 0.22)


def look(things, folder, name, quick=False):
    kit.use_graphics_card(48)
    void_light()
    spots = [(-95, 0, 25), (95, 0, 200)] if len(things) == 1 else []
    if spots:
        copy = things[0].copy()
        bpy.context.scene.collection.objects.link(copy)
        things = [things[0], copy]
    for thing, (x, y, turn) in zip(things, spots, strict=False):
        thing.scale, thing.location, thing.rotation_euler = (0.7,) * 3, (x, y, 0), (0, 0, np.radians(turn))
    kit.person(place=(0, 30, 0))
    for metres in (5,) if quick else (5, 8):
        kit.game_camera(metres * 100, (0, 0, 60))
        half = 215 / (metres * 100)
        kit.picture(folder / f"{name}_game{metres}m.png", (2560, 1440), (0.5 - half / 2, 0.5 - half * 0.5, 0.5 + half / 2, 0.5 + half * 0.6))
    for what, place, at, wide in (("front", (-150, -300, 170), (-95, 0, 58), 30), ("back", (120, -270, 250), (95, 0, 62), 30), ("side", (-420, 40, 90), (-95, 0, 55), 30))[: 2 if quick else 3]:
        kit.camera(place, at, wide)
        kit.picture(folder / f"{name}_{what}.png", (900, 900))


def main():
    what, folder, *seeds = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    joints = voidling.joints()
    if what in ("bake", "all"):
        bake(folder, lambda: fine_skin(voidling.skin(joints)))
    if what in ("look", "all"):
        light, f = light_parts(folder), voidling.skin(joints)
        for seed in seeds:
            kit.fresh_scene()
            thing = build(f, joints, light, int(seed))
            thing.data.materials.append(game_material(folder))
            look([thing], folder, f"voidling_{seed}", what == "all")


if __name__ == "__main__":
    main()
