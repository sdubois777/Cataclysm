# TAKEN OVER from `tools/models/void_town_looks.py`, `war_field_looks.py` and `void_town.py` of the branch feat/world-sample, 1b9f7bb55: the look sample the owner was shown on 2026-12-24. Only what the village uses.
"""The surfaces of the town under the Void: pale stone, earth, wood, slate, cloth, the Void's skin, and the mist in the depth.

Every colour is worked out from noise in Blender's own nodes; no picture is read. All of them read two numbers of each point:
`tone`, which is one stone's own, and `void`, how far the Void's skin has grown over it (0 not at all, 1 wholly).
"""

import numpy as np
from blender_kit import Nodes, bpy


def ao(n: Nodes, far, inside=False):
    node = n.tree.nodes.new("ShaderNodeAmbientOcclusion")
    node.samples, node.inside = 6, inside
    n.put(node.inputs["Distance"], far)
    return node.outputs["AO"]


def geometry(n: Nodes, name):
    return n.tree.nodes.new("ShaderNodeNewGeometry").outputs[name]


def grown_over(n: Nodes, colour, rough, normal):
    """The Void's skin on stone: first dark veins, then a stain, then wet black skin with folds."""
    void = n.layer("void")
    ragged = n.math("ADD", void, n.fit(n.noise(16, 5, 0.62), 0.25, 0.75, -0.24, 0.24))
    skin = n.fit(ragged, 0.56, 0.64)
    # THE STONE NEAR THE VOID IS WET long before the skin reaches it, and there are damp places elsewhere: darker, and they shine.
    damp = n.math("MAXIMUM", n.fit(n.math("ADD", void, n.fit(n.noise(38, 5, 0.6), 0.3, 0.7, -0.20, 0.26)), 0.03, 0.20), n.fit(n.noise(150, 7, 0.72), 0.61, 0.66, 0.0, 0.75))
    colour = n.mix(colour, (0.020, 0.018, 0.019), n.math("MULTIPLY", damp, 0.52))
    rough = n.math("MULTIPLY", rough, n.math("SUBTRACT", 1.0, n.math("MULTIPLY", damp, 0.66)))
    veins = n.math("MULTIPLY", n.fit(n.cells(19, stretch=(1, 1, 0.8)), 0.075, 0.01), n.fit(ragged, 0.18, 0.42))
    stain = n.math("MAXIMUM", n.math("MULTIPLY", n.fit(ragged, 0.25, 0.60), 0.75), veins)
    colour = n.mix(colour, (0.020, 0.012, 0.026), stain)
    black = n.mix((0.005, 0.004, 0.006), (0.022, 0.017, 0.024), n.fit(n.noise(7, 4), 0.4, 0.7))
    colour = n.mix(colour, black, skin)
    rough = n.math("ADD", n.math("MULTIPLY", rough, n.math("SUBTRACT", 1.0, skin)), n.math("MULTIPLY", n.fit(n.noise(3, 4), 0.3, 0.7, 0.16, 0.42), skin))
    folds = n.math("MULTIPLY", n.fit(n.noise(9, 3, 0.5, (1, 1, 1), 1.2), 0.35, 0.65), skin)
    return colour, rough, n.bump(folds, 2.2, n.bump(veins, 0.8, normal))


def crack_lines(n):
    """One or two cracks from a stone's edge inward. The layer holds how far a point lies beside each line in cm (x, z), and y falls from 1 at the edge to 0 at the crack's end."""
    layer, split = n.tree.nodes.new("ShaderNodeAttribute"), n.tree.nodes.new("ShaderNodeSeparateXYZ")
    layer.attribute_name = "crack"
    n.tree.links.new(layer.outputs["Vector"], split.inputs[0])
    left = split.outputs[1]
    wander = n.math("ADD", n.fit(n.noise(17, 3, 0.55), 0.3, 0.7, -3.4, 3.4), n.fit(n.noise(3.2, 3, 0.6), 0.3, 0.7, -0.55, 0.55))
    wide = n.fit(left, 0.0, 1.0, 0.10, 0.50)
    both = None
    for beside in (split.outputs[0], split.outputs[2]):
        far = n.math("ABSOLUTE", n.math("ADD", beside, wander))
        one = n.fit(n.math("SUBTRACT", far, wide), 0.12, -0.08)
        both = one if both is None else n.math("MAXIMUM", both, one)
    return n.math("MULTIPLY", both, n.fit(left, 0.0, 0.10))


def stone(name, low, high, dirt=(0.040, 0.033, 0.027), dirty=0.9, grain=1.0, spots=0.5, reach=13.0, lines=False):
    """Worn stone. Dirt sits where little light comes, edges are rubbed pale, each stone has its own tone. `lines`: its cracks come from the layer "crack" of its points, instead of a net through all stones."""
    n = Nodes(name)
    tone = n.layer("tone")
    wide, middle, fine = n.noise(95, 4, 0.6), n.noise(13, 6, 0.65), n.noise(2.3, 6, 0.7)
    colour = n.mix(low, high, n.math("ADD", n.math("MULTIPLY", tone, 0.72), n.fit(middle, 0.3, 0.7, -0.12, 0.40)))
    colour = n.mix(colour, tuple(c * 0.42 for c in low), n.math("MULTIPLY", n.fit(n.math("ADD", wide, n.fit(fine, 0.3, 0.7, -0.10, 0.10)), 0.46, 0.72), 0.30))
    colour = n.mix(colour, tuple(c * 0.55 for c in low), n.fit(fine, 0.54, 0.74, 0, 0.62))
    # EACH STONE HAS ITS OWN HUE besides its own tone: some browner, some bluer.
    own = n.math("FRACT", n.math("MULTIPLY", tone, 37.7))
    tint = n.mix((1.14, 0.99, 0.80), (0.95, 0.98, 1.04), own)
    mul = n.tree.nodes.new("ShaderNodeMix")
    mul.data_type, mul.blend_type = "RGBA", "MULTIPLY"
    for k, v in ((0, 0.75), (6, colour), (7, tint)):
        n.put(mul.inputs[k], v)
    colour = mul.outputs[2]
    # LICHEN AND SOOT, in spots of a few centimetres, on some stones only.
    spot = n.math("MULTIPLY", n.fit(n.noise(5.5, 3, 0.7), 0.56, 0.64), n.fit(n.noise(48, 3), 0.48, 0.60))
    colour = n.mix(colour, (0.050, 0.050, 0.040), n.math("MULTIPLY", spot, spots))
    rubbed = n.math("MULTIPLY", n.fit(geometry(n, "Pointiness"), 0.51, 0.58), n.fit(middle, 0.35, 0.6, 0.2, 0.85))
    colour = n.mix(colour, tuple(min(1.0, c * 1.45) for c in high), rubbed)
    # HAIR CRACKS run through some of the stones, and the frost has taken small pieces beside them.
    split = n.math("MULTIPLY", n.fit(n.cells(33, stretch=(1, 1, 1)), 0.020, 0.004), n.fit(n.noise(60, 4, 0.7), 0.50, 0.58))
    split = crack_lines(n) if lines else split
    colour = n.mix(colour, tuple(c * 0.12 for c in low), n.math("MULTIPLY", split, 0.85))
    grime = n.math("MULTIPLY", n.fit(ao(n, reach), 0.88, 0.38), dirty)
    colour = n.mix(colour, dirt, grime)
    normal = n.bump(fine, 0.40 * grain, n.bump(middle, 1.5 * grain, n.bump(split, -1.2)))
    colour, rough, normal = grown_over(n, colour, n.fit(fine, 0.3, 0.7, 0.70, 0.97), normal)
    n.set(Base_Color=colour, Roughness=rough, Normal=normal, Specular_IOR_Level=0.38)
    return n.material


def wood(name="wood", low=(0.060, 0.043, 0.031), high=(0.175, 0.138, 0.104)):
    """Old timber gone grey, split along its grain."""
    n = Nodes(name)
    tone = n.layer("tone")
    wide, fine = n.noise(26, 4), n.noise(1.7, 5, 0.7)
    # THE GRAIN is read in each piece's own directions (`Heap.grain`), so it runs with the timber however that lies.
    own, lines = n.tree.nodes.new("ShaderNodeAttribute"), n.tree.nodes.new("ShaderNodeTexNoise")
    own.attribute_name = "grain"
    n.tree.links.new(own.outputs["Vector"], lines.inputs["Vector"])
    for key, value in (("Scale", 1 / 2.6), ("Detail", 6), ("Roughness", 0.68), ("Distortion", 0.5)):
        n.put(lines.inputs[key], value)
    grain = lines.outputs[0]
    colour = n.mix(low, high, n.math("ADD", n.math("MULTIPLY", tone, 0.75), n.fit(grain, 0.38, 0.62, -0.2, 0.45)))
    colour = n.mix(colour, tuple(c * 0.35 for c in low), n.fit(fine, 0.55, 0.72, 0, 0.7))
    colour = n.mix(colour, tuple(c * 0.5 for c in low), n.fit(wide, 0.5, 0.7, 0, 0.6))
    colour = n.mix(colour, tuple(min(1, c * 1.7) for c in high), n.fit(geometry(n, "Pointiness"), 0.52, 0.60, 0, 0.6))
    colour = n.mix(colour, (0.014, 0.011, 0.009), n.fit(ao(n, 9), 0.8, 0.3, 0, 0.85))
    colour, rough, normal = grown_over(n, colour, 0.86, n.bump(grain, 0.7, n.bump(fine, 0.2)))
    n.set(Base_Color=colour, Roughness=rough, Normal=normal, Specular_IOR_Level=0.3)
    return n.material


# from `war_field_looks.py` --------------------------------------------------------------------------------------
CLOTH = ((0.044, 0.055, 0.074), (0.150, 0.180, 0.220))


def by_place(n: Nodes, size, detail=5, rough=0.6, twist=0.0):
    """Noise by the place in the world, for things of which many are set down."""
    node = n.tree.nodes.new("ShaderNodeTexNoise")
    n.put(node.inputs["Vector"], geometry(n, "Position"))
    for key, value in (("Scale", 1 / size), ("Detail", detail), ("Roughness", rough), ("Distortion", twist)):
        n.put(node.inputs[key], value)
    return node.outputs[0]


def bark():
    """Dead grey wood of a tree that lost its bark: long fine grooves along the trunk, one tone, darker in the grooves."""
    n = Nodes("bark")
    tone, fine = n.layer("tone"), n.noise(1.9, 5, 0.7)
    own, lines, hair = n.tree.nodes.new("ShaderNodeAttribute"), n.tree.nodes.new("ShaderNodeTexNoise"), n.tree.nodes.new("ShaderNodeTexNoise")
    own.attribute_name = "grain"
    for node, scale, detail in ((lines, 1 / 2.4, 4), (hair, 1 / 0.7, 3)):
        n.tree.links.new(own.outputs["Vector"], node.inputs["Vector"])
        for key, value in (("Scale", scale), ("Detail", detail), ("Roughness", 0.55), ("Distortion", 0.35)):
            n.put(node.inputs[key], value)
    groove = n.math("ADD", n.math("MULTIPLY", n.fit(lines.outputs[0], 0.38, 0.62), 0.65), n.math("MULTIPLY", n.fit(hair.outputs[0], 0.36, 0.64), 0.35))
    colour = n.mix((0.046, 0.043, 0.040), n.mix((0.098, 0.094, 0.089), (0.118, 0.113, 0.107), tone), groove)
    colour = n.mix(colour, (0.060, 0.057, 0.053), n.fit(fine, 0.56, 0.74, 0, 0.25))
    colour = n.mix(colour, (0.020, 0.018, 0.016), n.fit(ao(n, 11), 0.8, 0.3, 0, 0.7))
    n.set(Base_Color=colour, Roughness=0.9, Normal=n.bump(groove, 0.9, n.bump(fine, 0.2)), Specular_IOR_Level=0.2)
    return n.material


def rope():
    n = Nodes("rope")
    own = n.tree.nodes.new("ShaderNodeAttribute")
    own.attribute_name = "grain"
    colour = n.mix((0.075, 0.057, 0.038), (0.270, 0.215, 0.145), n.fit(n.noise(1.6, 4), 0.35, 0.65))
    n.set(Base_Color=n.mix(colour, (0.016, 0.012, 0.009), n.fit(ao(n, 4), 0.85, 0.35, 0, 0.85)), Roughness=0.95, Normal=n.bump(n.noise(0.8, 3), 0.25), Specular_IOR_Level=0.15)
    return n.material


def steel(name="steel", low=(0.080, 0.083, 0.090), high=(0.235, 0.245, 0.262), rust=0.45, dents=1.0, rubbed=False, patch=17.0, soot=0.0, old=((0.046, 0.030, 0.021), (0.125, 0.074, 0.044))):
    """Oiled steel that has been hit often: dents, scratches, rust in the hollows."""
    n = Nodes(name)
    wide, middle, fine = n.noise(26, 5, 0.62), n.noise(6, 5, 0.66), n.noise(1.5, 5, 0.7)
    colour = n.mix(low, high, n.math("ADD", n.fit(wide, 0.32, 0.68, 0, 0.7), n.fit(middle, 0.35, 0.65, -0.15, 0.3)))
    rusty = old
    old = n.fit(n.math("ADD", n.noise(patch, 8, 0.72), n.math("MULTIPLY", n.fit(ao(n, 7), 0.9, 0.4), 0.16)), 0.66 - 0.22 * rust, 0.78 - 0.22 * rust)
    if rubbed:
        old = n.math("MULTIPLY", old, n.math("SUBTRACT", 1.0, n.layer("bright")))
    colour = n.mix(colour, n.mix(*rusty, n.fit(fine, 0.35, 0.65)), old)
    scratch = n.math("MULTIPLY", n.fit(n.noise(1.2, 3, 0.5, (0.06, 1, 1)), 0.62, 0.68), n.fit(wide, 0.45, 0.6))
    colour = n.mix(colour, tuple(min(1, c * 1.7) for c in high), n.math("MULTIPLY", scratch, 0.6))
    colour = n.mix(colour, tuple(min(1, c * 2.1) for c in high), n.math("MULTIPLY", n.fit(geometry(n, "Pointiness"), 0.53, 0.62), 0.6))
    colour = n.mix(colour, (0.010, 0.009, 0.008), n.fit(ao(n, 6), 0.75, 0.25, 0, 0.8))
    metal = n.math("SUBTRACT", 0.95, n.math("MULTIPLY", old, 0.85))
    rough = n.math("ADD", n.fit(middle, 0.3, 0.7, 0.30, 0.52), n.math("MULTIPLY", old, 0.35))
    if soot:
        # A coat of soot swallows the sky that bare metal mirrors; where it is rubbed thin the metal shows.
        coat = n.math("MULTIPLY", n.fit(n.math("ADD", wide, n.math("MULTIPLY", middle, 0.5)), 0.98, 0.62), soot)
        metal, rough = n.math("MULTIPLY", metal, n.math("SUBTRACT", 1.0, coat)), n.math("ADD", rough, n.math("MULTIPLY", coat, 0.14))
    n.set(Base_Color=colour, Metallic=metal, Roughness=rough,
          Normal=n.bump(fine, 0.10, n.bump(middle, 0.45 * dents, n.bump(wide, 1.2 * dents))), Specular_IOR_Level=0.5 - 0.32 * soot)
    return n.material


def war_cloth(name="war_cloth", sign=False, dye=CLOTH):
    """Blue-grey wool, bleached, wet and dirty at its hem. With `sign`, War's mark: a sword that stands on its point between two bars."""
    n = Nodes(name)
    wide, middle, weave = n.noise(30, 6, 0.65), n.noise(6, 5, 0.65), n.noise(0.7, 2, 0.5)
    colour = n.mix(*dye, n.math("ADD", n.fit(wide, 0.32, 0.68, 0, 0.75), n.fit(middle, 0.35, 0.65, -0.1, 0.3)))
    if sign:
        s, t = n.layer("across"), n.layer("down")
        a = n.math("ABSOLUTE", n.math("SUBTRACT", s, 0.5))

        def inside(value, least, most, soft=0.008):
            return n.math("MULTIPLY", n.fit(value, least - soft, least + soft), n.fit(value, most + soft, most - soft))

        blade = n.math("MULTIPLY", n.fit(n.math("SUBTRACT", a, n.math("MULTIPLY", n.fit(t, 0.30, 0.74, 1.0, 0.25), 0.052)), 0.006, -0.006), inside(t, 0.24, 0.73))
        guard = n.math("MULTIPLY", n.fit(a, 0.172, 0.160), inside(t, 0.215, 0.250))
        grip = n.math("MULTIPLY", n.fit(a, 0.024, 0.016), inside(t, 0.125, 0.22))
        bars = n.math("MULTIPLY", inside(a, 0.245, 0.300), inside(t, 0.10, 0.62))
        mark = n.math("MAXIMUM", n.math("MAXIMUM", blade, guard), n.math("MAXIMUM", grip, bars))
        worn = n.fit(n.math("ADD", middle, n.math("MULTIPLY", weave, 0.3)), 0.52, 0.72, 0.95, 0.25)
        colour = n.mix(colour, (0.560, 0.550, 0.510), n.math("MULTIPLY", mark, worn))
        colour = n.mix(colour, (0.036, 0.029, 0.023), n.fit(n.math("ADD", t, n.fit(wide, 0.3, 0.7, -0.2, 0.2)), 0.66, 1.0, 0, 0.75))
    colour = n.mix(colour, (0.022, 0.019, 0.017), n.fit(n.noise(17, 7, 0.75), 0.54, 0.72, 0, 0.8))
    colour = n.mix(colour, (0.007, 0.007, 0.008), n.fit(ao(n, 8), 0.8, 0.3, 0, 0.75))
    n.set(Base_Color=colour, Roughness=0.95, Normal=n.bump(weave, 0.10, n.bump(middle, 0.5)), Specular_IOR_Level=0.12)
    return n.material


def smoke(name, share, colour=(0.050, 0.050, 0.052), size=170.0, seed=0.0, strength=1.0, dense=(0.38, 0.72)):
    """A sheet of dirty smoke or low mist: thick where its noise is, gone towards the sheet's edges (`edge`)."""
    n = Nodes(name)
    n.tree.nodes.remove(n.skin)
    where = n.tree.nodes.new("ShaderNodeTexNoise")
    where.noise_dimensions = "4D"
    n.put(where.inputs["Vector"], geometry(n, "Position"))
    for key, value in (("W", seed), ("Scale", 1 / size), ("Detail", 7), ("Roughness", 0.58), ("Distortion", 1.1)):
        n.put(where.inputs[key], value)
    light, clear, both = (n.tree.nodes.new(f"ShaderNode{x}") for x in ("Emission", "BsdfTransparent", "MixShader"))
    # `lit` is how much of the fire below it takes.
    n.put(light.inputs[0], n.mix(colour, (0.46, 0.080, 0.012), n.layer("lit")))
    n.put(light.inputs[1], strength)
    n.put(both.inputs[0], n.math("MULTIPLY", n.fit(where.outputs[0], *dense, 0.0, share), n.layer("edge")))
    n.tree.links.new(clear.outputs[0], both.inputs[1])
    n.tree.links.new(light.outputs[0], both.inputs[2])
    n.tree.links.new(both.outputs[0], n.end.inputs["Surface"])
    return n.material


def dead_grass():
    n = Nodes("dead_grass")
    colour = n.mix((0.060, 0.046, 0.028), (0.225, 0.188, 0.118), n.layer("tone"))
    n.set(Base_Color=colour, Roughness=0.85, Specular_IOR_Level=0.2)
    return n.material


# from `void_town.py` ---------------------------------------------------------------------------------------------
# from numbers to Blender -----------------------------------------------------------------------------------------------------


def fast_mesh(name, corners, faces, material, sharp=48.0, **layers):
    """One object out of many four-sided faces, quickly."""
    corners, faces = np.asarray(corners, np.float32), np.asarray(faces, np.int32)
    mesh = bpy.data.meshes.new(name)
    mesh.vertices.add(len(corners))
    mesh.vertices.foreach_set("co", corners.ravel())
    mesh.loops.add(faces.size)
    mesh.loops.foreach_set("vertex_index", faces.ravel())
    mesh.polygons.add(len(faces))
    mesh.polygons.foreach_set("loop_start", np.arange(len(faces), dtype=np.int32) * faces.shape[1])
    mesh.update(calc_edges=True)
    mesh.validate()
    mesh.polygons.foreach_set("use_smooth", np.ones(len(mesh.polygons), bool))
    if sharp:
        mesh.set_sharp_from_angle(angle=np.radians(sharp))
    for key, values in layers.items():
        mesh.attributes.new(key, "FLOAT", "POINT").data.foreach_set("value", np.asarray(values, np.float32))
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(thing)
    if material is not None:
        mesh.materials.append(material)
    return thing
