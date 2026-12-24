"""The bodies of `skill_shapes.py` in Blender: their pictures, a look at them, and the files for the game.

    blender --background --factory-startup -t 4 --python skill_models.py -- pictures <folder> [<part> ...]
    blender --background --factory-startup -t 4 --python skill_models.py -- look <folder> <what> ...
    blender --background --factory-startup -t 4 --python skill_models.py -- export <folder> [<model> ...]

`pictures` photographs the fine shapes onto the light ones and writes the ONE set of pictures that all of them wear:
`void_colour.png`, `void_normal.png` (Unreal's way round) and `void_rough_shade_glow.png`. `look` shows a piece from the game's camera
on a dark and on a light floor and once from near. `export` writes one file for each model; `skill_import.py` brings them into the game.

NOTHING HERE USES AN ART PACK, so the models and their pictures may go into git.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import numpy as np  # noqa: E402
import skill_shapes as shapes  # noqa: E402

bpy = kit.bpy
SIZE = 2048
VIOLET = (0.36, 0.09, 1.0)

#: Every model the game gets: its name and how it is made.
MODELS = {
    **{f"mouth_floor_{k}": lambda k=k: shapes.mouth(shapes.FLOOR, k) for k in (1, 2, 3)},
    **{f"mouth_{k}": lambda k=k: shapes.mouth(shapes.SWALLOW, k) for k in (1, 2)},
    "mouth_neck": lambda: shapes.necked_mouth(3),
    "mouth_edge": lambda: shapes.edge_teeth(1),
    **{f"eye_{k}": lambda k=k: shapes.large_eye(k) for k in (1, 2)},
    **{f"eye_ground_{k}": lambda k=k: shapes.large_eye(k + 2, hangs=False) for k in (1, 2)},
    **{f"eye_small_{k}": lambda k=k: shapes.scaled(shapes.small_eye(k), 5.0) for k in (1, 2, 3)},
    **{f"arm_{k}": lambda k=k: shapes.arm(k) for k in (1, 2)},
    **{f"arm_small_{k}": lambda k=k: shapes.arm(k + 4, 50.0, 0.30, 6, 16) for k in (1, 2, 3)},
    **{f"lash_{k}": lambda k=k: shapes.lash(k) for k in (1, 2)},
    "whip_handle": shapes.handle,
    "whip_lash": shapes.plait,
    "wand": shapes.wand,
    "spear": lambda: shapes.spear(1),
    **{f"leech_{k}": lambda k=k: shapes.leech(k) for k in (1, 2)},
    "moon": lambda: shapes.moon(1),
}


# what the fine shapes are made of --------------------------------------------------------------------------------------------


def black_skin(size=1.0):
    """Wet black all over: the project owner's word of 2026-12-23. `size` is how large a wrinkle is on this piece."""
    n = kit.Nodes("fine_black")
    open_, rim, throat, inside, cup, wet = (n.layer(k) for k in ("open", "rim", "throat", "inside", "cup", "wet"))
    fine, wide = n.noise(2.2 * size, 6, 0.65), n.noise(15 * size, 4, 0.55)
    colour = n.mix((0.0075, 0.0075, 0.0090), (0.0265, 0.0262, 0.0300), n.fit(wide, 0.36, 0.66))
    # WHERE THE SKIN IS STRETCHED THIN it is a little greyer, so that a lip, a wart or a sucker's edge shows its shape.
    colour = n.mix(colour, (0.0530, 0.0530, 0.0590), n.math("MULTIPLY", rim, n.fit(fine, 0.34, 0.66, 0.15, 0.85)))
    colour = n.mix(colour, (0.0660, 0.0660, 0.0710), n.math("MULTIPLY", n.fit(open_, 0.86, 1.0), n.fit(fine, 0.56, 0.78, 0, 0.35)))
    veins = n.math("MULTIPLY", n.fit(n.cells(10 * size), 0.032, 0.0), n.fit(n.noise(14 * size, 3), 0.53, 0.66))
    colour = n.mix(colour, (0.020, 0.006, 0.046), n.math("MULTIPLY", veins, 0.9))
    colour = n.mix(colour, (0.012, 0.005, 0.024), cup)
    # A SUCKER'S EDGE is the palest thing on an arm: it carries the arm on a dark floor.
    colour = n.mix(colour, (0.136, 0.133, 0.128), n.math("MULTIPLY", n.layer("edge"), n.fit(fine, 0.32, 0.66, 0.35, 1.0)))
    colour = n.mix(colour, (0.003, 0.002, 0.005), n.fit(open_, 0.62, 0.12))
    # IT IS WET ONLY IN PATCHES AND ON THE RIDGES, and dull between them: wet all over it looks like polished plastic.
    patches = n.fit(n.noise(26 * size, 4, 0.6, (1, 1, 1), 0.8), 0.50, 0.60)
    shine = n.math("MAXIMUM", n.math("MULTIPLY", wet, n.fit(fine, 0.36, 0.56, 0.35, 1.0)), n.math("MULTIPLY", patches, 0.85))
    rough = n.mix(n.fit(fine, 0.3, 0.7, 0.50, 0.74), n.fit(fine, 0.3, 0.7, 0.10, 0.24), shine)
    # In the corner of an eye the flesh is pale and wet.
    corner = n.layer("corner")
    colour, rough = n.mix(colour, (0.0900, 0.0915, 0.0980), n.math("MULTIPLY", corner, 0.7)), n.mix(rough, (0.07,) * 3, corner)
    n.set(Base_Color=colour, Roughness=n.mix(rough, (0.70,) * 3, n.fit(open_, 0.55, 0.15)), Specular_IOR_Level=0.6)
    clouds = n.fit(n.noise(22 * size, 5, 0.6, (1, 1, 1), 1.5), 0.40, 0.66, 0.03, 1.0)
    glow = n.math("ADD", n.math("MULTIPLY", throat, clouds), n.math("MULTIPLY", n.math("MULTIPLY", veins, inside), 0.03))
    n.set(Emission_Color=(1, 1, 1), Emission_Strength=n.math("ADD", glow, n.math("MULTIPLY", cup, 0.02)))
    n.set(Normal=n.bump(veins, 0.35 * size, n.bump(n.noise(1.6 * size, 5, 0.6), 0.30 * size)))
    return n.material


def grip(wood=False):
    """Worn dark leather, or dark wood with a splinter of bone, and iron that rusts where no hand comes."""
    n = kit.Nodes("fine_grip")
    open_, rim, iron = n.layer("open"), n.layer("rim"), n.layer("iron")
    fine, wide = n.noise(0.35, 6, 0.65), n.noise(2.4, 4, 0.6)
    leather = n.mix((0.021, 0.015, 0.011), (0.050, 0.034, 0.023), n.fit(wide, 0.36, 0.66))
    leather = n.mix(leather, (0.105, 0.074, 0.050), n.math("MULTIPLY", rim, n.fit(fine, 0.35, 0.65, 0.2, 0.8)))
    leather = n.mix((0.006, 0.004, 0.003), leather, n.fit(open_, 0.15, 0.75))
    if wood:
        grown = n.mix((0.022, 0.014, 0.009), (0.078, 0.047, 0.027), n.fit(wide, 0.34, 0.68))
        grown = n.mix(grown, (0.115, 0.074, 0.044), n.math("MULTIPLY", rim, n.fit(fine, 0.4, 0.7, 0.1, 0.7)))
        leather = n.mix(grown, n.mix((0.20, 0.13, 0.07), (0.52, 0.45, 0.33), n.fit(fine, 0.36, 0.62)), n.layer("tip"))
        leather = n.mix((0.006, 0.004, 0.003), leather, n.fit(open_, 0.15, 0.75))
    metal = n.mix((0.060, 0.057, 0.055), (0.19, 0.185, 0.18), n.math("MULTIPLY", rim, n.fit(fine, 0.3, 0.7, 0.3, 1.0)))
    metal = n.mix(metal, (0.085, 0.036, 0.016), n.fit(wide, 0.50, 0.66, 0, 0.75))
    n.set(Base_Color=n.mix(leather, metal, iron), Emission_Strength=0.0)
    n.set(Roughness=n.math("ADD", n.fit(fine, 0.3, 0.7, 0.34, 0.62), n.math("MULTIPLY", rim, -0.12)))
    n.set(Normal=n.bump(fine, 0.03))
    return n.material


def bone(light=1.0):
    """Old bone with brown grooves out of a black gum."""
    n = kit.Nodes("fine_bone")
    along, streaks = n.layer("tip"), n.noise(0.085, 5, 0.62, (1, 1, 0.12))
    stains = n.noise(0.30, 4, 0.6)
    colour = n.mix([x * light for x in (0.215, 0.135, 0.062)], [x * light for x in (0.66, 0.58, 0.43)], n.fit(along, 0.22, 0.66))
    colour = n.mix(colour, [x * light for x in (0.115, 0.070, 0.042)], n.fit(streaks, 0.50, 0.70, 0, 0.75))
    colour = n.mix(colour, [x * light for x in (0.20, 0.145, 0.090)], n.fit(stains, 0.52, 0.70, 0, 0.6))
    # THE GUM ends in a torn edge, and the bone just above it is dark.
    ragged = n.noise(0.11, 4, 0.65)
    edge = n.math("ADD", along, n.fit(ragged, 0.3, 0.7, -0.055, 0.055))
    share = n.fit(edge, 0.205, 0.225)
    colour = n.mix(n.mix((0.045, 0.024, 0.014), colour, 0.25), colour, n.fit(edge, 0.215, 0.30))
    gum = n.mix((0.0080, 0.0078, 0.0090), (0.0290, 0.0285, 0.0320), n.fit(ragged, 0.36, 0.66))
    wet = n.fit(n.noise(0.16, 3), 0.44, 0.58, 0.58, 0.14)
    n.set(Base_Color=n.mix(gum, colour, share), Roughness=n.mix(wet, n.fit(streaks, 0.3, 0.7, 0.30, 0.55), share), Emission_Strength=0.0)
    n.set(Normal=n.bump(streaks, 0.010, n.bump(share, -0.020)))
    return n.material


def eyeball():
    """Violet with a slit, in a white that is not white but dark and veined. No pink on it."""
    n = kit.Nodes("fine_eyeball")
    r, slit = n.layer("tip"), n.layer("slit")
    fibre, veins, fine = n.layer("fibre"), n.layer("vein"), n.noise(0.12, 5)
    edge = shapes.IRIS / 90
    # A SICK GREY-WHITE with dark vessels, stained toward the lids.
    white = n.mix((0.23, 0.215, 0.175), (0.115, 0.105, 0.098), n.fit(n.noise(0.35, 5), 0.38, 0.62))
    white = n.mix(white, (0.020, 0.008, 0.030), n.math("MULTIPLY", veins, 0.94))
    white = n.mix(white, (0.030, 0.023, 0.030), n.fit(r, edge + 0.10, edge + 0.40))
    # THE IRIS RUNS OUT unevenly into the white.
    ragged = n.math("ADD", r, n.fit(fibre, 0.3, 0.75, 0.022, -0.022))
    inside = n.fit(ragged, edge + 0.03, edge - 0.03)
    iris = n.mix((0.010, 0.005, 0.024), (0.115, 0.076, 0.185), n.fit(fibre, 0.38, 0.74))
    # DARK AT ITS RIM; a paler, greyer ring lies round the slit.
    iris = n.mix(iris, (0.150, 0.132, 0.165), n.math("MULTIPLY", n.fit(r, edge * 0.55, edge * 0.20), n.fit(fibre, 0.42, 0.72, 0.0, 0.6)))
    iris = n.mix(iris, (0.003, 0.002, 0.008), n.fit(ragged, edge * 0.58, edge * 0.95))
    colour = n.mix(n.mix(white, iris, inside), (0.001, 0.001, 0.001), n.fit(slit, 1.10, 0.92))
    n.set(Base_Color=colour, Roughness=n.fit(fine, 0.3, 0.7, 0.05, 0.13), Emission_Color=(1, 1, 1))
    # A WET FILM lies unevenly over the ball, so a lamp is mirrored as a few small, bent pieces and not as a disc.
    n.set(Normal=n.bump(n.noise(0.24, 2, 0.5, (1, 1, 0.55), 0.6), 0.030, n.bump(fine, 0.003)))
    # THE LIGHT comes from round the slit and gets lost long before the iris's edge.
    bright = n.math("MULTIPLY", n.fit(slit, 0.95, 1.5), n.fit(r, edge * 0.90, edge * 0.15, 0.0, 0.17))
    bright = n.math("MULTIPLY", bright, n.fit(fibre, 0.45, 0.76, 0.05, 1.0))
    n.set(Emission_Strength=n.math("MULTIPLY", inside, n.math("MULTIPLY", bright, n.fit(fine, 0.3, 0.7, 0.75, 1.0))))
    return n.material


def film():
    """The thin second lid: dull grey-violet skin with vessels in it."""
    n = kit.Nodes("fine_film")
    veins, fine = n.layer("vein"), n.noise(0.10, 5)
    colour = n.mix((0.076, 0.076, 0.088), (0.134, 0.134, 0.138), n.fit(fine, 0.34, 0.66))
    n.set(Base_Color=n.mix(colour, (0.022, 0.009, 0.034), n.math("MULTIPLY", veins, 0.85)), Roughness=n.fit(fine, 0.3, 0.7, 0.12, 0.30), Emission_Strength=0.0)
    return n.material


# photographing the fine shapes onto the light ones ----------------------------------------------------------------------------


def light_thing(name, one: shapes.Body, corners=None):
    thing = kit.new_mesh(name, one.open if corners is None else corners, one.faces)
    layer = thing.data.uv_layers.new(name="UVMap")
    layer.uv.foreach_set("vector", np.array([p for face in one.places for p in face], np.float32).ravel())
    kit.paint(thing, "Depth", one.fold)
    return thing


def tooth_body(box):
    corners, faces, spots = shapes.tooth(8, (0, 0.1, 0.2, 0.4, 0.62, 0.85))
    x0, y0, w, h = shapes.BOXES[box]
    places = [tuple((x0 + w * (0.02 + 0.96 * u), y0 + h * (0.06 + 0.88 * v)) for u, v in spot) for spot in spots]
    return shapes.body(corners, corners, faces, places)


def pairs():
    """For each part of the picture: the fine shape with its layers, its material, the light shape and how far the two may lie apart."""
    fine, faces, layers, m = shapes.fine_mouth(shapes.SWALLOW, 1)
    yield "mouth", (m.world(fine), faces, layers), black_skin(), shapes.mouth_sheet(m), 9.0
    yield "arm", shapes.fine_arm(1), black_skin(0.45), shapes.arm(1, sides=24, rows=90), 3.0
    yield "neck", shapes.fine_neck(), black_skin(0.7), shapes.neck_skin(1, 24, 60), 4.0
    yield "handle", shapes.fine_handle(), grip(), shapes.handle_skin(np.linspace(0, 1, 140), 32), 0.35
    yield "wand", shapes.fine_wand(), grip(True), shapes._rod(shapes.wand_place, "wand", np.linspace(0, 1, 160), 28), 0.35
    yield "plait", shapes.fine_plait(), grip(), shapes._rod(shapes.plait_place, "plait", np.linspace(0, 1, 120), 28), 0.35
    fine, faces, layers = shapes.fine_lids(1)
    yield "lids", (fine * 39, faces, layers), black_skin(0.45), shapes.scaled(shapes._lids(60, np.linspace(0, 1, 26), 1), 39), 4.0
    yield "film", shapes.fine_film(), film(), shapes._film(40, 20), 0.03
    fine, faces, layers = shapes.fine_ball()
    yield "eyeball", (fine, faces, layers), eyeball(), shapes._ball(48, np.linspace(6, 104, 18)), 0.05
    for ring, light in enumerate(shapes.TOOTH_LIGHT, 1):
        yield f"tooth_{ring}", shapes.fine_tooth(), bone(light), tooth_body(f"tooth_{ring}"), 0.03


def pictures(folder, only=(), rows=pairs, boxes=shapes.BOXES, first="void", third="rough_shade_glow"):
    """All parts, or some of them put into the pictures that lie there already. Death's models and the devices give their own `rows` and `boxes`."""
    kit.fresh_scene()
    kit.use_graphics_card(4)
    scene = bpy.context.scene
    scene.render.threads_mode, scene.render.threads = "FIXED", 4
    target = kit.plain("target", (1, 1, 1))
    node = target.node_tree.nodes.new("ShaderNodeTexImage")
    target.node_tree.nodes.active = node
    made = []
    for k, (name, (corners, faces, layers), material, light, reach) in enumerate(row for row in rows() if not only or row[0] in only):
        move = np.array((900.0 * k, 0, 0))
        # THE GRAIN OF A MATERIAL is measured in the thing's own directions, so the thing is moved and not its corners.
        high = kit.new_mesh(f"fine_{name}", corners, faces)
        high.location = move
        for layer in ("open", "rim", "throat", "inside", "cup", "tip", "slit", "iron", "wet", "fibre", "vein", "edge", "corner"):
            kit.paint(high, layer, layers.get(layer, np.zeros(len(corners))))
        high.data.materials.append(material)
        low = light_thing(f"light_{name}", light)
        low.location = move
        low.data.materials.append(target)
        # The light shape itself must throw no shade on the fine one: where it lies above it, the picture would be black.
        low.visible_shadow = low.visible_diffuse = False
        made.append((name, high, low, reach))
        print("SM1 fine", name, len(corners), "light", light.triangles())
    bpy.context.view_layer.update()
    data = {}
    for what in ("DIFFUSE", "NORMAL", "ROUGHNESS", "EMIT", "AO"):
        image = bpy.data.images.new(what, SIZE * 2, SIZE * 2, float_buffer=what == "NORMAL", is_data=what != "DIFFUSE")
        node.image = image
        scene.cycles.samples = 24 if what == "AO" else 2
        for _, high, low, reach in made:
            for _, h, x, _ in made:
                h.hide_render, x.hide_render = h is not high, x is not low
            bpy.ops.object.select_all(action="DESELECT")
            high.select_set(True)
            low.select_set(True)
            bpy.context.view_layer.objects.active = low
            bpy.ops.object.bake(type=what, pass_filter={"COLOR"} if what == "DIFFUSE" else set(), use_selected_to_active=True, cage_extrusion=reach,
                                max_ray_distance=reach * 2.4, use_clear=False, margin=12, normal_g="NEG_Y", normal_space="TANGENT")
        flat = np.empty(SIZE * SIZE * 16, np.float32)
        image.pixels.foreach_get(flat)
        data[what] = flat.reshape(SIZE, 2, SIZE, 2, 4).mean((1, 3))
        bpy.data.images.remove(image)
        print("SM1 photographed", what)
    new = np.zeros((SIZE, SIZE), bool)
    for name in only or boxes:
        x, y, wide, high = (round(v * SIZE) for v in boxes[name])
        new[y : y + high, x : x + wide] = True
    packed = np.ones((SIZE, SIZE, 4), np.float32)
    packed[..., 0], packed[..., 1], packed[..., 2] = data["ROUGHNESS"][..., 0], data["AO"][..., 0], data["EMIT"][..., 0]
    data["NORMAL"][np.abs(data["NORMAL"][..., :3]).sum(-1) < 0.05] = (0.5, 0.5, 1, 1)
    for name, pixels in (("colour", data["DIFFUSE"]), ("normal", data["NORMAL"]), (third, packed)):
        pixels[..., 3] = 1
        path = folder / f"{first}_{name}.png"
        if only:
            old = bpy.data.images.load(str(path))
            old.colorspace_settings.name = "sRGB" if name == "colour" else "Non-Color"
            before = np.empty(SIZE * SIZE * 4, np.float32)
            old.pixels.foreach_get(before)
            pixels[~new] = before.reshape(SIZE, SIZE, 4)[~new]
        image = bpy.data.images.new(name, SIZE, SIZE, is_data=name != "colour")
        image.pixels.foreach_set(pixels.ravel())
        image.filepath_raw, image.file_format = str(path), "PNG"
        image.save()


# a look at them -----------------------------------------------------------------------------------------------------------------


def worn(folder, glow=1.7, edge=0.02, first="void", light=VIOLET, third="rough_shade_glow"):
    """The pictures as the game's material shows them, with its violet light at the edges."""
    n = kit.Nodes("void_forms")
    made = {}
    for name in ("colour", "normal", third):
        node = n.tree.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(folder / f"{first}_{name}.png"), check_existing=True)
        if name != "colour":
            node.image.colorspace_settings.name = "Non-Color"
        made[name] = node.outputs[0]

    def split(socket):
        node = n.tree.nodes.new("ShaderNodeSeparateColor")
        n.put(node.inputs[0], socket)
        return node.outputs

    rest, way = split(made[third]), split(made["normal"])
    back = n.tree.nodes.new("ShaderNodeCombineColor")
    n.put(back.inputs[0], way[0])
    n.put(back.inputs[1], n.math("SUBTRACT", 1.0, way[1]))
    n.put(back.inputs[2], way[2])
    normal = n.tree.nodes.new("ShaderNodeNormalMap")
    n.put(normal.inputs["Color"], back.outputs[0])
    colour = n.mix(made["colour"], (0, 0, 0), n.math("MULTIPLY", n.layer("Depth"), 0.9))
    n.set(Base_Color=n.mix((0, 0, 0), colour, n.fit(rest[1], 0.0, 0.8, 0.25, 1)), Roughness=rest[0], Normal=normal.outputs[0], Specular_IOR_Level=0.6)
    facing = n.tree.nodes.new("ShaderNodeLayerWeight")
    n.put(facing.inputs["Blend"], 0.5)
    n.put(facing.inputs["Normal"], normal.outputs[0])
    rim = n.math("MULTIPLY", n.math("POWER", facing.outputs["Facing"], 5.0), n.math("MULTIPLY", rest[1], edge))
    n.set(Emission_Color=light, Emission_Strength=n.math("ADD", n.math("MULTIPLY", rest[2], glow), rim))
    return n.material


def stone_floor(light):
    """Worn slabs, dark (False), light (True) or "middle", so that a black thing is judged against something and not against plain grey."""
    n = kit.Nodes("floor")
    wide, fine, cracks = n.noise(90, 6, 0.6), n.noise(7, 6, 0.65), n.fit(n.cells(120), 0.030, 0.012)
    low, high = ((0.055, 0.051, 0.047), (0.125, 0.117, 0.107)) if light == "middle" else ((0.105, 0.098, 0.090), (0.23, 0.215, 0.195)) if light else ((0.020, 0.018, 0.019), (0.050, 0.046, 0.045))
    colour = n.mix(low, high, n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.6), n.math("MULTIPLY", fine, 0.4)), 0.36, 0.64))
    n.set(Base_Color=n.mix(colour, (0.008, 0.007, 0.008), cracks), Roughness=n.fit(fine, 0.3, 0.7, 0.62, 0.92))
    n.set(Normal=n.bump(n.math("SUBTRACT", fine, cracks), 1.6))
    return n.material


def stage(light):
    kit.fresh_scene()
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    scene.eevee.taa_render_samples = 32
    scene.eevee.use_raytracing = True
    scene.render.threads_mode, scene.render.threads = "FIXED", 4
    floor = kit.new_mesh("floor", [(-3000, -3000, 0), (3000, -3000, 0), (3000, 3000, 0), (-3000, 3000, 0)], [(0, 1, 2, 3)], False)
    floor.data.materials.append(stone_floor(light))
    # ROUND AND SMALL, so that a wet ball does not mirror a white square.
    for place, at, size, watts, colour in (((-260, -160, 620), (0, 0, 40), 90, 330, (1.0, 0.95, 0.9)), ((330, 380, 420), (0, 0, 60), 80, 190, (0.72, 0.74, 1.0))):
        kit.lamp(place, at, size, watts, colour).data.shape = "DISK"
    kit.background((0.45, 0.45, 0.52), 0.24)


def put(one: shapes.Body, material, place, turn=0.0, tilt=0.0, size=1.0, share=1.0, bend=None, name="piece"):
    """One model as the material would show it: so far open, bent so far. `bend` holds the three parts, and more by name."""
    corners = one.at(share)
    if bend:
        long, axis = (shapes.NECK_LONG, "x") if name == "neck" else (one.open[:, 2].max(), "z")
        corners = shapes.bent(corners, one.along, long, *bend["parts"], bend.get("grown", 1.0), bend.get("reach", 1.0), axis)
    thing = light_thing(name, one, corners)
    thing.data.materials.append(material)
    thing.location, thing.scale = place, (size,) * 3
    thing.rotation_euler = (0, -np.radians(tilt), np.radians(turn))
    return thing


def show_mouth(material):
    for k, share in enumerate((1.0, 0.45, 0.0)):
        put(shapes.mouth(shapes.SWALLOW, 1 + k % 2), material, (-240 + 240 * k, 60, 65), -90, 40, 0.8, share)
    for k in range(9):
        put(shapes.mouth(shapes.FLOOR, 1 + k % 3), material, (-250 + 62 * k, -120 - 34 * (k % 3), 0), 47 * k, 0, 0.85 + 0.12 * (k % 4), (0, 0.0, 1, 0.55)[k % 4])
    return (0, -30, 40), [((-260, -390, 330), (-190, 40, 80), 38), ((-40, -330, 190), (-40, -140, 0), 42)]


def show_eye(material):
    for k, share in enumerate((1.0, 0.5, 0.0)):
        put(shapes.large_eye(1 + k % 3, hangs=k != 1), material, (-230 + 215 * k, 40, 150), -90 + 16 * (k - 1), 38, 0.85, share)
    for k in range(14):
        put(shapes.scaled(shapes.small_eye(1 + k % 3), 5.0), material, (-200 + 31 * k, -150 - 23 * (k * 7 % 4), 0), 40 * k, 0, 0.6 + 0.35 * (k * 5 % 4), (1, 1, 0.5, 0)[k % 4])
    return (0, -30, 60), [((-330, -330, 330), (-215, 40, 150), 34), ((-60, -330, 150), (-60, -170, 0), 34)]


def show_arm(material):
    parts = ((20, 30, 60), (-15, 60, 150), (35, -40, -110), (10, 80, 210), (-30, 50, 30), (15, 90, 60), (25, 20, 260), (-10, -30, -80))
    for k in range(8):
        a = 2 * np.pi * k / 8
        put(shapes.arm(1 + k % 4), material, (130 * np.cos(a) - 60, 120 * np.sin(a) + 60, 0), np.degrees(a) + 160 + 30 * (k % 3), 0, 0.55 + 0.11 * (k % 4), bend={"parts": parts[k]})
    for k in range(5):
        put(shapes.arm(5 + k % 3, 50.0, 0.30, 6, 16), material, (250 + 16 * np.cos(k * 1.26), -110 + 16 * np.sin(k * 1.26), 0), 72 * k + 180, 0, 0.8 + 0.1 * (k % 3), bend={"parts": parts[k]})
    return (0, -10, 60), [((-300, -430, 330), (-70, 50, 90), 42), ((150, -270, 130), (250, -110, 15), 30)]


def show_whip(material):
    """The lash as it lies on the floor, as it cracks, and the handle it leaves."""
    for k, (parts, place, turn) in enumerate((((60, 150, 140), (-120, 60, 90), 200), ((95, -40, -160), (-60, -110, 8), 15))):
        put(shapes.lash(1 + k), material, place, turn, 0, 1.0, bend={"parts": parts})
        grip_ = put(shapes.handle(), material, place, turn, 0, 1.0)
        grip_.rotation_euler = (0, -np.pi / 2, np.radians(turn))
        grip_.location.z -= 19
    put(shapes.handle(), material, (150, -150, 3), 30)
    return (0, -10, 60), [((-10, -300, 160), (-60, 40, 90), 60), ((160, -215, 45), (150, -148, 3), 34)]


def show_weapons(material):
    """The weapons for every Cataclysm: the wand, and the whip with its own lash."""
    put(shapes.wand(), material, (150, -150, 3), 25)
    put(shapes.wand(), material, (60, -60, 100), 80, 50)
    put(shapes.handle(), material, (-90, -120, 3), 200)
    lash = put(shapes.plait(), material, (-90 + 19 * np.cos(np.radians(200)), -120 + 19 * np.sin(np.radians(200)), 3), 0, 0, bend={"parts": (40, 170, 260)})
    lash.rotation_euler = (np.pi / 2, 0, np.radians(-70))
    return (0, -40, 40), [((150, -215, 50), (155, -148, 3), 34), ((-90, -200, 70), (-100, -122, 3), 40)]


def show_edge(material):
    """Two holes whose edges bite: hidden, and shut. The hole itself is a black disc here; void-looks makes the real one."""
    for k, share in enumerate((1.0, 0.45, 0.0)):
        a = np.linspace(0, 2 * np.pi, 40, endpoint=False)
        hole = kit.new_mesh("hole", np.stack((np.cos(a) * 82, np.sin(a) * 82, a * 0 + 0.5), 1), [tuple(range(40))], False)
        hole.location = (-230 + 230 * k, 0, 0)
        hole.data.materials.append(kit.plain("hole", (0.001, 0.001, 0.002)))
        put(shapes.edge_teeth(1), material, (-230 + 230 * k, 0, 0), 70 * k, 0, 0.9, share)
    return (0, 0, 20), [((230, -330, 170), (230, 0, 0), 44)]


def show_neck(material):
    put(shapes.necked_mouth(3), material, (-420, 60, 90), 0, 10, 1.0, 1.0, {"parts": (-25, 60, -30), "reach": 1.3}, "neck")
    put(shapes.necked_mouth(3), material, (-420, -160, 90), 0, 10, 1.0, 0.0, {"parts": (20, -40, 30), "reach": 0.9}, "neck")
    return (-60, -20, 60), [((20, -430, 330), (-40, 0, 100), 50)]


def show_spear(material):
    """The spear in flight and stuck in the floor, and leeches on the floor."""
    put(shapes.spear(1), material, (-60, 60, 110), 8, 4)
    put(shapes.spear(1), material, (-230, 0, 62), 60, -52)
    for k in range(5):
        put(shapes.leech(1 + k % 2), material, (-120 + 75 * k, -140 - 30 * (k % 2), 0), 50 * k - 110, 0, 0.8 + 0.12 * k)
    return (0, -20, 50), [((40, -170, 170), (5, 66, 114), 40), ((-60, -260, 70), (-45, -165, 5), 40)]


def show_moon(material):
    put(shapes.moon(1), material, (-120, 60, 210), -75, 25)
    return (-40, 0, 130), [((-190, -640, 330), (-120, 60, 210), 46)]


SHOWS = {"spear": show_spear, "moon": show_moon, "mouth": show_mouth, "eye": show_eye, "arm": show_arm, "whip": show_whip, "weapons": show_weapons, "edge": show_edge, "neck": show_neck}


def look(folder, what):
    for floor in ("dark", "light"):
        stage(floor == "light")
        at, near = SHOWS[what](worn(folder))
        kit.person(place=(-60 if what == "arm" else 330 if what != "neck" else 330, 60 if what == "arm" else 20, 0))
        kit.game_camera(800, at)
        kit.picture(folder / f"{what}_game_{floor}.png", (2560, 1440), (0.22, 0.14, 0.78, 0.86))
        for k, (place, towards, wide) in enumerate(near):
            if floor == "dark" or k == 0:
                kit.camera(place, towards, wide)
                kit.picture(folder / f"{what}_near{k}_{floor}.png", (1400, 1000))


# the files for the game ---------------------------------------------------------------------------------------------------------


def export(folder, names, models=MODELS, further=shapes.further_places, colours=shapes.corner_colours, wears="void_forms"):
    for name in names or models:
        kit.fresh_scene()
        one, kind = models[name](), name.split("_")[0]
        thing = light_thing(name, one)
        which = np.empty(len(thing.data.loops), int)
        thing.data.loops.foreach_get("vertex_index", which)
        if len(thing.data.polygons) != len(one.faces):
            raise RuntimeError(f"{name}: Blender dropped a face, so its picture places no longer fit")
        for k, pair in enumerate(further(one, kind), 1):
            layer = thing.data.uv_layers.new(name=f"More{k}")
            # UNREAL TURNS THE SECOND NUMBER of a picture place round as it reads the file: it keeps 1 minus it.
            layer.uv.foreach_set("vector", np.stack((pair[which, 0], 1 - pair[which, 1]), 1).astype(np.float32).ravel())
        colour = thing.data.color_attributes.new("Col", "FLOAT_COLOR", "CORNER")
        colour.data.foreach_set("color", colours(one)[which].astype(np.float32).ravel())
        thing.data.materials.append(kit.plain(wears, (0.02, 0.02, 0.02)))
        thing.select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="FACE",
                                 axis_forward="-Z", axis_up="Y", colors_type="LINEAR")
        print("SM1 file", name, "triangles", one.triangles(), "size", np.ptp(one.open, 0).round(1))


def main():
    what, folder, *names = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    if what == "pictures":
        pictures(folder, names)
    elif what == "export":
        export(folder, names)
    for name in (names or SHOWS) if what == "look" else ():
        look(folder, name)


if __name__ == "__main__":
    main()
