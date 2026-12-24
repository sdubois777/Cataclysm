"""The Imp in Blender: light bodies out of the shapes, and a look at them.

    python blender_slot.py --background --factory-startup -t 4 --python imp_models.py -- look <folder> [near|game|pack|fire|own] ...
    python blender_slot.py --background --factory-startup -t 4 --python imp_models.py -- export <folder>

`export` writes `Imp_1.fbx` to `Imp_10.fbx`, each on the joints of `imp_shapes.py`, and `imp_pack.json`, which says of what parts each is made. The two lighter levels for the distance are Unreal's own work.

The shapes are in `imp_shapes.py`, the pictures come from `imp_pictures.py` and have to lie in the folder already.
"""

from __future__ import annotations

import dataclasses
import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import imp_pictures as pictures  # noqa: E402
import imp_shapes as shapes  # noqa: E402
import imp_skin  # noqa: E402
import numpy as np  # noqa: E402
import skill_models as shared  # noqa: E402
from field import noise, ridges, spline  # noqa: E402

bpy = kit.bpy
#: How many triangles the skin has, and how many sides and rows a horn, claw, tooth and eye.
SKIN = 6200
ROUND = {"horn": (6, 7), "claw": (5, 4), "tooth": (4, 3), "eye": (8, 5)}
#: How hot the corners of an eye are: so much that the material shows the heat of its picture as it is, middle to edge.
EYES_HEAT = 1 / 2.3
#: The pack: ten imps, drawn with this number.
PACK = shapes.pack(10, 5)


def light_skin(m, most, seed):
    """The field's surface with few triangles: corners, faces, and the place of each corner of each face in the picture."""
    corners, faces = kit.quads_of(m.field)
    # NOTHING ON IT IS SMOOTH: cords and lumps go into the shape itself, so that the outline shows them too.
    away = m.field.slope(corners)
    # ON THE HEAD it is drawn tight: the lumps are small there.
    lumps = 0.6 + 0.4 * np.clip(np.linalg.norm(corners - shapes.JOINTS["head"] - (0, -8, 0), axis=1) / 8 - 1.6, 0, 1)[:, None]
    corners = corners + lumps * away * (1.5 * (ridges(corners * (1, 1, 0.45), 4.2, 531, 2) - 0.62) + 0.7 * noise(corners, 3.0, 532))[:, None]
    thing = kit.new_mesh("skin", corners, faces)
    bpy.context.view_layer.objects.active = thing
    thing.select_set(True)
    # THE HEAD, THE HANDS AND THE BURST BACK keep more of their triangles than the smooth limbs.
    group = thing.vertex_groups.new(name="keep")
    places = [(shapes.JOINTS["head"] + (0, -8, -1), 20.0)] + [(place, far * 1.3) for place, far, _ in m.hot[1:]]
    near = np.min([np.linalg.norm(corners - place, axis=1) / far for place, far in places], 0)
    for level in range(5):
        group.add(np.flatnonzero((near > level * 0.25) if level else near >= 0).tolist(), level * 0.25, "REPLACE")
    for kind, values in (("SMOOTH", {"factor": 0.5, "iterations": 2}), ("DECIMATE", {"ratio": most / (2 * len(faces)), "use_collapse_triangulate": True, "vertex_group": "keep", "vertex_group_factor": 0.6})):
        change = thing.modifiers.new(kind, kind)
        for name, value in values.items():
            setattr(change, name, value)
        bpy.ops.object.modifier_apply(modifier=change.name)
    thing.data.validate()
    uv = kit.unfolded(thing)
    mesh = thing.data
    corners = np.array([k.co[:] for k in mesh.vertices])
    faces = np.array([k.vertices[:] for k in mesh.polygons])
    away = np.array([k.normal[:] for k in mesh.vertices])
    bpy.data.objects.remove(thing)
    # EACH PART OF THE BODY has its own part of the picture: coals where it burns, a calmer skin of the same colour on the head, broken crust elsewhere.
    middle = corners[faces].mean(1)
    burns = shapes.colours(m, corners, away, seed)[:, 1][faces].mean(1) > 0.06
    for eye in m.eyes:  # what the eyes shine on is skin and not coal
        burns &= np.linalg.norm(middle - eye, axis=1) > 9
    head = np.linalg.norm((middle - shapes.JOINTS["head"] - (0, -9, -3)) / (17, 24, 17), axis=1) < 1
    places = np.empty((len(faces), 3, 2))
    for own, box in ((burns, pictures.COALS), (head & ~burns, pictures.CALM), (~head & ~burns, pictures.BROKEN)):
        places[own] = kit.laid(corners, faces[own], uv[own], box, pictures.FINE, pictures.SIZE)
    return corners, faces, places, away


def light_grown(one, sides, rows, seam=0.0):
    """A horn, claw or tooth as a light tube along its strip of the picture. An end that is thick is a break and gets a lid."""
    count = len(one.row)
    row = spline(one.row, rows) if rows > 2 else one.row[[0, -1]]
    thick = np.interp(np.linspace(0, count - 1, rows), np.arange(count), one.thick)
    along = np.gradient(row, axis=0)
    along /= np.linalg.norm(along, axis=1, keepdims=True)
    up = np.array((0.3, 0.2, 0.93))
    corners = []
    for k in range(rows):
        up = up - along[k] * (up @ along[k])
        up /= np.linalg.norm(up)
        side, a = np.cross(along[k], up), np.arange(sides) / sides * 2 * np.pi + seam
        corners.append(row[k] + thick[k] * (np.cos(a)[:, None] * side + np.sin(a)[:, None] * up))
    x, y, wide, high = pictures.STRIPS[one.kind]
    u = x + wide * (0.01 + 0.98 * np.interp(np.linspace(0, 1, rows), (0, 1), one.shown))
    w = y + high * (0.03 + 0.94 * np.arange(sides + 1) / sides)
    faces, places = [], []
    for k in range(rows - 1):
        for s in range(sides):
            n = (s + 1) % sides
            faces.append((k * sides + s, k * sides + n, (k + 1) * sides + n, (k + 1) * sides + s))
            places.append(((u[k], w[s]), (u[k], w[s + 1]), (u[k + 1], w[s + 1]), (u[k + 1], w[s])))
    ends = [(rows - 1, 1)] if thick[-1] > 0.3 else []
    if one.kind == "eye":
        ends.append((0, -1))
    for k, way in ends:
        faces.append(tuple(k * sides + s for s in range(sides))[::way])
        places.append(tuple((u[k] - 0.004 * wide, w[s]) for s in range(sides))[::way])
    return np.vstack(corners), faces, places


def body(one: shapes.Imp):
    """One imp in numbers: corners, faces, picture places, what the corners know, and the share of each bone."""
    m = shapes.made(one)
    corners, faces, places, away = light_skin(m, SKIN, one.seed)
    known, share = shapes.colours(m, corners, away, one.seed), shapes.weights(m, corners, faces)
    corners = corners + away * (1.1 * (known[:, 3:] - 0.5))  # the crust stands above the bare flesh
    all_corners, all_faces, all_places, all_known, all_share = [corners], [tuple(map(int, f)) for f in faces], [tuple(map(tuple, p)) for p in places], [known], [share]
    first = len(corners)
    for piece in m.grown:
        how = ROUND[piece.kind]
        points, quads, where = light_grown(piece, *how)
        out = points - np.repeat(points.reshape(how[1], how[0], 3).mean(1), how[0], 0)
        what = shapes.colours(m, points, out / (np.linalg.norm(out, axis=1, keepdims=True) + 1e-9), one.seed)
        what[:, 1], what[:, 2], what[:, 3] = EYES_HEAT * (piece.kind == "eye"), what[:, 2] * (0.5 if piece.kind == "horn" else 0), piece.kind != "eye"
        mine = np.zeros((len(points), len(shapes.BONES)))
        mine[:, shapes.BONES.index(piece.bone)] = 1
        all_corners.append(points)
        all_faces += [tuple(first + k for k in q) for q in quads]
        all_places += where
        all_known.append(what)
        all_share.append(mine)
        first += len(points)
    out = np.vstack(all_corners), all_faces, all_places, np.vstack(all_known), np.vstack(all_share)
    print("SM1 imp", *one.parts(), "triangles", sum(len(f) - 2 for f in all_faces), "corners", first, "height", round(float(corners[:, 2].max())), flush=True)
    return out


def put(name, made, material, stand=None, place=(0, 0, 0), turn=0.0, size=1.0):
    corners, faces, places, known, share = made
    thing = kit.new_mesh(name, shapes.posed(corners, share, stand) if stand else corners, faces)
    if len(thing.data.polygons) != len(faces):
        raise RuntimeError(f"{name}: Blender dropped a face, so its picture places no longer fit")
    thing.data.uv_layers.new(name="UVMap").uv.foreach_set("vector", np.array([p for f in places for p in f], np.float32).ravel())
    which = np.empty(len(thing.data.loops), int)
    thing.data.loops.foreach_get("vertex_index", which)
    thing.data.color_attributes.new("Col", "FLOAT_COLOR", "CORNER").data.foreach_set("color", known[which].astype(np.float32).ravel())
    thing.data.materials.append(material)
    thing.location, thing.rotation_euler, thing.scale = place, (0, 0, np.radians(turn)), (size,) * 3
    return thing



def material(folder, tone="black", burn=1.0, served=0.0, calm=0.0):
    """As the game's material works it out. `calm`: how much of the fine grain is lost where a corner's red goes from 0.65 to 1; the imps have 0. `burn`: how strong the glow is. `served`: 1 for the player's own, burnt out and white with ash."""
    n = kit.Nodes(f"imp_{tone}_{burn}_{served}")
    crust, bare = {}, {}
    where = n.tree.nodes.new("ShaderNodeUVMap").outputs[0]
    below = n.tree.nodes.new("ShaderNodeVectorMath")
    n.put(below.inputs[0], where)
    below.inputs[1].default_value = (0, -pictures.BARE, 0)
    for made, place in ((crust, where), (bare, below.outputs[0])):
        for name in ("colour", "normal", "rough_shade_heat"):
            node = n.tree.nodes.new("ShaderNodeTexImage")
            node.image = bpy.data.images.load(str(folder / f"imp_{name}.png"), check_existing=True)
            if name != "colour":
                node.image.colorspace_settings.name = "Non-Color"
            n.put(node.inputs[0], place)
            made[name] = node.outputs[0]

    def three(socket):
        node = n.tree.nodes.new("ShaderNodeSeparateColor")
        n.put(node.inputs[0], socket)
        return node.outputs

    known = n.tree.nodes.new("ShaderNodeVertexColor")
    known.layer_name = "Col"
    open_, hot, ash = three(known.outputs[0])
    # THE CRUST BREAKS OFF PLATE BY PLATE: where it is thin, its cracks show the flesh first. Grown pieces have 1 here and are never bare.
    held = n.fit(n.math("SUBTRACT", known.outputs[1], n.math("MULTIPLY", three(crust["rough_shade_heat"])[2], 0.35)), 0.40, 0.52)
    made = {name: n.mix(bare[name], crust[name], held) for name in crust}
    rough, shade, _ = three(made["rough_shade_heat"])
    crack = three(crust["rough_shade_heat"])[2]  # the bare flesh does not glow, and beside an eye's strip lies nothing
    red, green, blue = three(made["normal"])
    turned = n.tree.nodes.new("ShaderNodeCombineColor")
    for k, part in enumerate((red, n.math("SUBTRACT", 1.0, green), blue)):
        n.put(turned.inputs[k], part)
    way = n.tree.nodes.new("ShaderNodeNormalMap")
    n.put(way.inputs["Color"], turned.outputs[0])
    if calm:
        n.put(way.inputs["Strength"], n.fit(open_, 0.65, 1.0, 1.0, 1.0 - calm))

    def times(a, b):
        node = n.tree.nodes.new("ShaderNodeMix")
        node.data_type, node.blend_type = "RGBA", "MULTIPLY"
        n.put(node.inputs[0], 1.0)
        n.put(node.inputs[6], a)
        n.put(node.inputs[7], b)
        return node.outputs[2]

    colour = times(made["colour"], imp_skin.TONES[tone])
    lies = n.math("MULTIPLY", n.math("MAXIMUM", ash, n.math("MULTIPLY", served, n.fit(open_, 0.25, 0.7))), n.fit(shade, 0.35, 0.95, 0.15, 1.0))
    colour = n.mix(colour, (0.27, 0.255, 0.24) if served else (0.150, 0.139, 0.130), n.math("MULTIPLY", n.math("MULTIPLY", lies, n.fit(held, 0, 1, 0.35 + 0.6 * served, 1.0)), 0.9))
    colour = n.mix((0.003, 0.002, 0.002), colour, n.fit(open_, 0.05, 0.6))
    glow = n.math("MULTIPLY", n.math("MULTIPLY", hot, 2.3), crack, clamp=True)
    eye = n.fit(known.outputs[1], 0.0, 0.15, 1.0, 0.0)
    glow = n.math("MULTIPLY", glow, n.math("MAXIMUM", eye, 1.0 - served))
    lit = n.math("MULTIPLY", n.math("MULTIPLY", hot, 1.0 - served), n.math("SUBTRACT", 1.0, eye))
    n.set(Base_Color=n.mix(colour, (0.01, 0.003, 0.001), glow), Roughness=rough, Normal=way.outputs[0], Specular_IOR_Level=0.35)
    # WHAT GLOWS, and what its light falls on: the sockets' edges, and the plates over the coals.
    strong = n.math("MULTIPLY", n.math("POWER", glow, 1.3), n.math("ADD", 3.0, n.math("MULTIPLY", eye, 1.8)))
    shines = times(n.mix((0.55, 0.018, 0.002), (1.0, 0.26, 0.040), glow), n.tone(strong))
    falls = times(times(colour, (1.0, 0.22, 0.035)), n.tone(n.math("MULTIPLY", lit, 9.0)))
    n.set(Emission_Color=n.sum(shines, falls), Emission_Strength=burn)
    return n.material


def stand_of(one):
    return shapes.STAND if one.heavy == "r" else shapes.turned_over(shapes.STAND)


FIRST = (shapes.Imp(seed=11), shapes.Imp("crushed", "swept", "crater", "boulder", "l", "hook", "none", "brown", 12), shapes.Imp("torn_jaw", "stumps", "ribs_out", "spur", "r", "none", "ribs", "grey", 13))


def look(folder, what):
    what = what or ["near", "game"]
    made = [(one, body(one)) for one in FIRST]
    if "near" in what:
        for k, (one, numbers) in enumerate(made):
            shared.stage(False)
            put("imp", numbers, material(folder, one.tone), stand_of(one))
            for view, place in (("front", (110, -225, 150)), ("side", (270, -20, 80)), ("back", (-120, 190, 190))):
                kit.camera(place, (0, -4, 50), 34)
                kit.picture(folder / f"imp{k}_{view}.png", (1000, 1000))
    if "game" in what:
        for floor in ("dark", "light"):
            shared.stage(floor == "light")
            for k, (one, numbers) in enumerate(made):
                put("imp", numbers, material(folder, one.tone), stand_of(one), (-200 + 125 * k, 0, 0), (-24, 12, 150)[k])
            kit.person(place=(170, 0, 0))
            kit.game_camera(800, (0, 0, 45))
            kit.picture(folder / f"game_{floor}.png", (3840, 2160), (0.30, 0.36, 0.70, 0.66))


#: Where each of the ten stands, and which way it looks: 0 is towards the camera.
PLACES = ((-205, 60, 35), (-120, -40, 15), (-60, 90, -20), (10, -90, -65), (45, 40, 10), (-175, -120, 80), (120, -30, -40), (95, 120, 118), (190, 60, -75), (-20, 190, 25))


def stand_all(folder, made, served=0.0, burn=1.0):
    for k, ((one, numbers), (x, y, turn)) in enumerate(zip(made, PLACES, strict=False)):
        put("imp", numbers, material(folder, one.tone, burn, served), shapes.varied(stand_of(one), one.seed), (x, y, 0), turn, 0.94 + 0.03 * (k * 7 % 5))


def look_pack(folder, what):
    made = [(one, body(one)) for one in PACK]
    if "pack" in what:
        for floor in ("dark", "light"):
            shared.stage(floor == "light")
            stand_all(folder, made)
            kit.person(place=(265, -70, 0))
            for far, part in ((800, (0.26, 0.24, 0.74, 0.76)), (500, (0.06, 0.05, 0.94, 0.95))):
                kit.game_camera(far, (20, 20, 45))
                kit.picture(folder / f"pack{far}_{floor}.png", (3200, 1800) if far == 800 else (1920, 1080), part)
    if "eyes" in what:
        # EACH OF THE FOUR HEADS, turned in eight directions, from the game's camera: from all but behind one eye must be seen.
        shared.stage(False)
        first = {one.head: (one, numbers) for one, numbers in reversed(made)}
        for row, (one, numbers) in enumerate(first.values()):
            for k in range(8):
                put("imp", numbers, material(folder, one.tone), stand_of(one), (-350 + 100 * k, 180 - 120 * row, 0), 45 * k)
        kit.game_camera(800, (0, 0, 45))
        kit.picture(folder / "eyes.png", (3840, 2160), (0.10, 0.16, 0.90, 0.84))
    if "heads" in what:
        for k, (which, place) in enumerate(((0, (70, -190, 115)), (1, (-60, -190, 112)), (2, (95, -175, 118)))):
            shared.stage(False)
            one, numbers = made[which]
            put("imp", numbers, material(folder, one.tone), stand_of(one))
            kit.camera(place, (0, -18, 62), 24)
            kit.picture(folder / f"head_{k}.png", (1100, 1100))
    if "fire" in what:
        shared.stage(False)
        for lamp in [k for k in bpy.data.objects if k.type == "LIGHT"]:
            bpy.data.objects.remove(lamp)
        stand_all(folder, made)
        for name, place, watts in (("one", (-70, -150, 170), 130), ("two", (130, 120, 200), 150), ("three", (-270, 140, 150), 80)):
            light = bpy.data.lights.new(name, "POINT")
            light.energy, light.color, light.shadow_soft_size = watts * 10000, (1.0, 0.42, 0.14), 12
            lamp = bpy.data.objects.new(name, light)
            lamp.location = place
            bpy.context.scene.collection.objects.link(lamp)
        kit.background((0.20, 0.24, 0.40), 0.30)
        kit.game_camera(800, (20, 20, 45))
        kit.picture(folder / "fire.png", (3200, 1800), (0.26, 0.24, 0.74, 0.76))
    if "own" in what:
        for floor in ("dark", "light"):
            shared.stage(floor == "light")
            for k, served in enumerate((0.0, 1.0, 1.0, 0.0)):
                one, numbers = made[(0, 0, 1, 1)[k]]
                put("imp", numbers, material(folder, one.tone, 1.0, served), stand_of(one), (-190 + 115 * k, 0, 0), (20, 20, -15, -15)[k])
            kit.person(place=(240, 0, 0))
            kit.game_camera(800, (0, 0, 45))
            kit.picture(folder / f"own_{floor}.png", (3200, 1800), (0.30, 0.34, 0.70, 0.66))
            if floor == "dark":
                kit.camera((-105, -230, 120), (-78, 0, 52), 34)
                kit.picture(folder / "own_near.png", (1000, 1000))


# the files for the game ---------------------------------------------------------------------------------------------------------


def rig():
    """The joints as bones of Blender. Each bone points straight up, so all of them have the same directions and a movement can be written in the creature's own."""
    data = bpy.data.armatures.new("root")
    bones = bpy.data.objects.new("root", data)
    bpy.context.scene.collection.objects.link(bones)
    bpy.context.view_layer.objects.active = bones
    bpy.ops.object.mode_set(mode="EDIT")
    for name in shapes.BONES[1:]:  # THE ROOT BONE is the armature itself
        bone = data.edit_bones.new(name)
        bone.head = shapes.JOINTS[name]
        bone.tail = shapes.JOINTS[name] + (0, 0, 5)
        above = shapes.parent(name)
        if above != "root":
            bone.parent = data.edit_bones[above]
    bpy.ops.object.mode_set(mode="OBJECT")
    return bones


def export(folder, rest):
    (folder / "imp_pack.json").write_text(json.dumps({k: dataclasses.asdict(one) for k, one in enumerate(PACK, 1)}, indent=1), encoding="utf-8")
    for k, one in enumerate(PACK, 1):
        if rest and str(k) not in rest:
            continue
        kit.fresh_scene()
        bones, numbers = rig(), body(one)
        thing = put(f"Imp_{k}", numbers, kit.plain("imp", (0.1, 0.1, 0.1)))
        for n, name in enumerate(shapes.BONES):
            mine = numbers[4][:, n]
            group = thing.vertex_groups.new(name=name) if name != "root" else None
            for corner in np.flatnonzero(mine > 0) if group else ():
                group.add([int(corner)], float(mine[corner]), "REPLACE")
        thing.parent = bones
        thing.modifiers.new("Armature", "ARMATURE").object = bones
        bpy.ops.export_scene.fbx(filepath=str(folder / f"Imp_{k}.fbx"), object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, mesh_smooth_type="FACE",
                                 use_mesh_modifiers=False, primary_bone_axis="Y", secondary_bone_axis="X", armature_nodetype="NULL", axis_forward="-Z", axis_up="Y", colors_type="LINEAR")


def main():
    what, folder, *rest = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    if what == "export":
        export(folder, rest)
    elif {"pack", "fire", "own"} & set(rest):
        look_pack(folder, rest)
    else:
        look(folder, rest)


if __name__ == "__main__":
    main()
