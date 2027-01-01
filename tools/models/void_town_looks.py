"""The surfaces of the town under the Void: pale stone, earth, wood, slate, cloth, the Void's skin, and the mist in the depth.

Every colour is worked out from noise in Blender's own nodes; no picture is read. All of them read two numbers of each point:
`tone`, which is one stone's own, and `void`, how far the Void's skin has grown over it (0 not at all, 1 wholly).
"""

from __future__ import annotations

from blender_kit import Nodes, bpy

VIOLET = (0.30, 0.10, 1.0)


def ao(n: Nodes, far, inside=False):
    node = n.tree.nodes.new("ShaderNodeAmbientOcclusion")
    node.samples, node.inside = 6, inside
    n.put(node.inputs["Distance"], far)
    return node.outputs["AO"]


def geometry(n: Nodes, name):
    return n.tree.nodes.new("ShaderNodeNewGeometry").outputs[name]


def height_of(n: Nodes, what="Position"):
    node = n.tree.nodes.new("ShaderNodeSeparateXYZ")
    n.put(node.inputs[0], geometry(n, what))
    return node.outputs[2]


def mist(material, long=520.0, start=45.0, most=0.93, strength=1.0, edges=0.12):
    """What lies below the ground fades into violet haze, the deeper the more. `edges` is how much light stands at its edges: little on flat stone."""
    n = Nodes.__new__(Nodes)
    n.material, n.tree = material, material.node_tree
    end = next(x for x in n.tree.nodes if x.type == "OUTPUT_MATERIAL")
    before = end.inputs["Surface"].links[0].from_socket
    deep = n.math("SUBTRACT", n.math("MULTIPLY", height_of(n), -1.0), start)
    where = n.tree.nodes.new("ShaderNodeTexNoise")
    n.put(where.inputs["Vector"], geometry(n, "Position"))
    n.put(where.inputs["Scale"], 1 / 420)
    n.put(where.inputs["Detail"], 4)
    deep = n.math("MULTIPLY", n.math("MAXIMUM", deep, 0.0), n.fit(where.outputs[0], 0.3, 0.7, 0.55, 1.5))
    share = n.math("MULTIPLY", n.math("SUBTRACT", 1.0, n.math("POWER", 2.718, n.math("DIVIDE", deep, -long))), most)
    glow = n.tree.nodes.new("ShaderNodeEmission")
    # The haze itself is almost black. Violet light stands only at the EDGES of what hangs there, where one looks along its side.
    edge = n.tree.nodes.new("ShaderNodeLayerWeight")
    n.put(edge.inputs["Blend"], 0.5)
    rim = n.math("MULTIPLY", n.fit(edge.outputs["Facing"], 0.50, 1.0), n.math("MULTIPLY", n.fit(where.outputs[0], 0.38, 0.62, 0.15, 1.0), edges))
    n.put(glow.inputs[0], n.mix(n.mix((0.0045, 0.0028, 0.012), (0.015, 0.008, 0.045), n.fit(deep, 100, 1700)), (0.115, 0.042, 0.38), rim))
    n.put(glow.inputs[1], strength)
    both = n.tree.nodes.new("ShaderNodeMixShader")
    n.put(both.inputs[0], share)
    n.tree.links.new(before, both.inputs[1])
    n.tree.links.new(glow.outputs[0], both.inputs[2])
    n.tree.links.new(both.outputs[0], end.inputs["Surface"])
    return material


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


def earth():
    """The ground between the stones, and the torn sides of the plates: dust above, dark earth below it, then rock in layers."""
    n = Nodes("earth")
    up, high = height_of(n, "Normal"), height_of(n)
    wide, middle, fine = n.noise(130, 4, 0.6), n.noise(17, 6, 0.68), n.noise(2.6, 7, 0.72)
    dust = n.mix((0.062, 0.050, 0.040), (0.170, 0.146, 0.118), n.math("ADD", n.fit(wide, 0.34, 0.66, 0, 0.6), n.fit(middle, 0.32, 0.7, -0.1, 0.5)))
    dust = n.mix(dust, (0.034, 0.028, 0.023), n.fit(fine, 0.52, 0.72, 0, 0.75))
    layers = n.noise(34, 5, 0.6, (0.12, 0.12, 1.0))
    rock = n.mix((0.075, 0.068, 0.064), (0.235, 0.218, 0.200), n.math("ADD", n.fit(layers, 0.36, 0.64, 0, 0.75), n.fit(middle, 0.35, 0.7, -0.1, 0.3)))
    rock = n.mix(rock, (0.040, 0.034, 0.030), n.fit(fine, 0.52, 0.74, 0, 0.6))
    ragged = n.math("ADD", high, n.fit(middle, 0.3, 0.7, -16, 16))
    side = n.mix(rock, (0.036, 0.028, 0.022), n.fit(ragged, -92, -62))
    colour = n.mix(side, dust, n.fit(up, 0.45, 0.8))
    colour = n.mix(colour, tuple((0.30, 0.28, 0.26)), n.math("MULTIPLY", n.fit(geometry(n, "Pointiness"), 0.53, 0.62), n.math("SUBTRACT", 0.8, n.fit(up, 0.45, 0.8, 0, 0.8))))
    colour = n.mix(colour, (0.018, 0.014, 0.012), n.fit(ao(n, 40), 0.75, 0.2, 0, 0.8))
    normal = n.bump(fine, 0.55, n.bump(middle, 2.4))
    colour, rough, normal = grown_over(n, colour, 0.94, normal)
    n.set(Base_Color=colour, Roughness=rough, Normal=normal, Specular_IOR_Level=0.3)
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


def iron():
    n = Nodes("iron")
    rust = n.fit(n.noise(5, 6, 0.7), 0.42, 0.62)
    n.set(Base_Color=n.mix((0.055, 0.053, 0.055), (0.085, 0.043, 0.024), rust), Metallic=n.math("SUBTRACT", 0.85, n.math("MULTIPLY", rust, 0.7)),
          Roughness=n.fit(n.noise(2, 4), 0.3, 0.7, 0.42, 0.8), Normal=n.bump(n.noise(1.4, 5), 0.2))
    return n.material


def cloth():
    """A stall's cloth: faded stripes along its tone, dirt and light through it."""
    n = Nodes("cloth")
    tone = n.layer("tone")
    stripe = n.fit(n.math("SINE", n.math("MULTIPLY", tone, 44.0)), -0.12, 0.12)
    colour = n.mix((0.165, 0.150, 0.130), (0.046, 0.052, 0.062), stripe)
    colour = n.mix(colour, (0.036, 0.030, 0.025), n.fit(n.noise(38, 6, 0.65), 0.42, 0.72, 0, 0.85))
    weave = n.noise(0.9, 2, 0.5)
    n.set(Base_Color=colour, Roughness=0.95, Normal=n.bump(weave, 0.12, n.bump(n.noise(7, 4), 0.7)), Specular_IOR_Level=0.1)
    return n.material


def dry_grass():
    n = Nodes("dry_grass")
    colour = n.mix((0.085, 0.066, 0.036), (0.270, 0.222, 0.128), n.layer("tone"))
    n.set(Base_Color=n.mix(colour, (0.02, 0.014, 0.022), n.fit(n.layer("void"), 0.15, 0.45)), Roughness=0.85, Specular_IOR_Level=0.2)
    return n.material


def flesh(name="flesh", size=1.0):
    """The Void's own skin: one slimy black, wet, folded; violet light only deep in its folds."""
    n = Nodes(name)
    open_, pale = n.layer("open"), n.layer("pale")
    wide, middle, fine = n.noise(34 * size, 4, 0.55), n.noise(8 * size, 5, 0.6), n.noise(2.2 * size, 6, 0.68)
    colour = n.mix((0.0045, 0.0035, 0.0055), (0.021, 0.016, 0.023), n.fit(wide, 0.38, 0.68))
    colour = n.mix(colour, (0.060, 0.050, 0.060), n.math("MULTIPLY", n.fit(open_, 0.80, 1.0), n.fit(fine, 0.52, 0.76, 0, 0.45)))
    # THE SUCKERS are a little paler than the rest, never pink.
    colour = n.mix(colour, n.mix((0.052, 0.046, 0.055), (0.110, 0.100, 0.108), n.fit(middle, 0.35, 0.65)), n.math("MULTIPLY", pale, 0.8))
    veins = n.math("MULTIPLY", n.fit(n.cells(15 * size), 0.055, 0.0), n.fit(n.noise(30 * size, 2), 0.44, 0.60))
    colour = n.mix(colour, (0.030, 0.012, 0.055), n.math("MULTIPLY", veins, 0.8))
    n.set(Base_Color=colour, Roughness=n.fit(fine, 0.3, 0.72, 0.13, 0.46), Specular_IOR_Level=0.62)
    n.set(Emission_Color=VIOLET, Emission_Strength=n.math("MULTIPLY", n.fit(open_, 0.34, 0.02), n.fit(wide, 0.40, 0.66, 0.0, 0.55)))
    n.set(Normal=n.bump(veins, 0.5 * size, n.bump(fine, 0.35 * size, n.bump(middle, 1.5 * size))))
    return n.material


def dim_eye():
    """The eyes of the town: the Voidling's, but the white is dull and violet, so that a street full of them does not look painted."""
    n = Nodes("town_eye")
    r, slit, streaks = n.layer("tip"), n.layer("slit"), n.noise(0.5, 4)
    white = n.mix((0.120, 0.088, 0.110), (0.055, 0.016, 0.060), n.fit(n.cells(1.3), 0.11, 0.0))
    colour = n.mix(white, (0.016, 0.003, 0.020), n.fit(r, 0.47, 0.74))
    inside = n.fit(r, 0.46, 0.40)
    colour = n.mix(colour, n.mix((0.24, 0.07, 0.55), (0.03, 0.004, 0.09), n.fit(streaks, 0.40, 0.60)), inside)
    colour = n.mix(colour, (0.001, 0.001, 0.001), n.fit(slit, 1.05, 0.90))
    bright = n.math("MULTIPLY", n.fit(slit, 0.95, 1.25), n.fit(slit, 3.6, 1.1, 0.08, 1.0))
    n.set(Base_Color=colour, Roughness=0.06, Emission_Color=(0.62, 0.40, 1.0))
    n.set(Emission_Strength=n.math("MULTIPLY", inside, n.math("MULTIPLY", bright, n.fit(streaks, 0.62, 0.40, 0.25, 0.85))))
    return n.material


def far_below():
    """The bottom of the depth: almost black, with violet only in thin veins that branch and fade."""
    n = Nodes("far_below")

    def cloud(size, twist, detail=6):
        where = n.tree.nodes.new("ShaderNodeTexNoise")
        n.put(where.inputs["Vector"], geometry(n, "Position"))
        for key, value in (("Scale", 1 / size), ("Detail", detail), ("Roughness", 0.56), ("Distortion", twist)):
            n.put(where.inputs[key], value)
        return where.outputs[0]

    def vein(value, wide):
        return n.fit(n.math("ABSOLUTE", n.math("SUBTRACT", value, 0.5)), wide, 0.0)

    wide, open_ = cloud(1500, 1.6), n.fit(cloud(2600, 0.5, 3), 0.46, 0.64)
    share = n.math("MULTIPLY", n.math("ADD", n.math("MULTIPLY", vein(wide, 0.012), 0.85), n.math("MULTIPLY", vein(wide, 0.07), 0.16)), open_)
    base = n.mix((0.0022, 0.0014, 0.007), (0.011, 0.0055, 0.036), open_)
    n.set(Base_Color=(0, 0, 0), Specular_IOR_Level=0.0, Emission_Color=n.mix(base, (0.150, 0.050, 0.50), share), Emission_Strength=1.0)
    return n.material


def glow(name, colour, strength):
    n = Nodes(name)
    n.set(Base_Color=(0, 0, 0), Emission_Color=colour, Emission_Strength=strength)
    return n.material


def veil(size, share, colour=(0.10, 0.035, 0.32), strength=1.0, seed=0.0):
    """A flat layer of mist in the depth: light where its noise is thick, nothing where it is thin."""
    n = Nodes("veil")
    for node in [n.skin]:
        n.tree.nodes.remove(node)
    where = n.tree.nodes.new("ShaderNodeTexNoise")
    where.noise_dimensions = "4D"
    n.put(where.inputs["Vector"], geometry(n, "Position"))
    for key, value in (("W", seed), ("Scale", 1 / size), ("Detail", 7), ("Roughness", 0.6), ("Distortion", 0.9)):
        n.put(where.inputs[key], value)
    light, clear, both = (n.tree.nodes.new(f"ShaderNode{x}") for x in ("Emission", "BsdfTransparent", "MixShader"))
    n.put(light.inputs[0], colour)
    n.put(light.inputs[1], strength)
    n.put(both.inputs[0], n.fit(where.outputs[0], 0.44, 0.74, 0.0, share))
    n.tree.links.new(clear.outputs[0], both.inputs[1])
    n.tree.links.new(light.outputs[0], both.inputs[2])
    n.tree.links.new(both.outputs[0], n.end.inputs["Surface"])
    return n.material


def all_looks():
    """Every surface by the name of the heap it is for."""
    made = {
        "sett": stone("sett", (0.205, 0.192, 0.176), (0.430, 0.405, 0.365)),
        "flag": stone("flag", (0.100, 0.093, 0.084), (0.238, 0.223, 0.199), dirty=0.8),
        "wall": stone("wall", (0.220, 0.203, 0.180), (0.470, 0.438, 0.385), dirty=0.85, spots=0.7),
        "core": stone("core", (0.075, 0.064, 0.053), (0.135, 0.116, 0.096), grain=1.8, reach=20),
        "rubble": stone("rubble", (0.170, 0.158, 0.142), (0.400, 0.375, 0.335), dirty=0.8),
        "plaster": stone("plaster", (0.330, 0.305, 0.262), (0.480, 0.448, 0.392), dirty=0.95, grain=0.5, spots=0.9),
        "slate": stone("slate", (0.046, 0.050, 0.058), (0.130, 0.136, 0.150), dirt=(0.018, 0.016, 0.015), grain=0.7, spots=0.9, reach=7),
        "earth": earth(), "wood": wood(), "iron": iron(), "cloth": cloth(), "grass": dry_grass(),
        "sackcloth": wood("sackcloth", (0.120, 0.095, 0.065), (0.215, 0.178, 0.128)), "flesh": flesh(),
    }
    for name, material in made.items():
        mist(material, edges=1.0 if name == "flesh" else 0.12)
    return made


def clay():
    """For the grey layout: one pale grey for all that is of the town and one dark grey for all that is of the Void."""
    def one(name, value):
        n = Nodes(name)
        n.set(Base_Color=(value,) * 3, Roughness=0.9)
        return n.material

    pale, dark, middle = one("clay_town", 0.42), one("clay_void", 0.035), one("clay_wood", 0.20)
    return {"flesh": dark, "egg": dark, "wood": middle, "slate": middle, "cloth": middle, "grass": middle, "iron": middle, "sackcloth": middle, "*": pale}


__all__ = ["all_looks", "bpy", "clay", "glow", "mist", "veil"]
