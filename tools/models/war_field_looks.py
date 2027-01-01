"""The surfaces of War's battlefield: mud, water, fresh and burnt earth, bark, cut wood, wickerwork, dented steel, blue-grey cloth.

Every colour is worked out from noise in Blender's own nodes; no picture is read. Iron grey, mud and old wood; the only colour is the cloth.
"""

from __future__ import annotations

from blender_kit import Nodes, bpy
from void_town_looks import ao, geometry, glow, height_of, stone, wood

CLOTH = ((0.044, 0.055, 0.074), (0.150, 0.180, 0.220))
MUD = ((0.0185, 0.0170, 0.0155), (0.055, 0.0505, 0.0455), (0.140, 0.131, 0.119))


def by_place(n: Nodes, size, detail=5, rough=0.6, twist=0.0):
    """Noise by the place in the world, for things of which many are set down."""
    node = n.tree.nodes.new("ShaderNodeTexNoise")
    n.put(node.inputs["Vector"], geometry(n, "Position"))
    for key, value in (("Scale", 1 / size), ("Detail", detail), ("Roughness", rough), ("Distortion", twist)):
        n.put(node.inputs[key], value)
    return node.outputs[0]


def soiled(material, to=26.0, most=0.88, burnt=True):
    """Mud splashed up from the ground, thick below and in drops above; and soot where the ground has burnt."""
    n = Nodes.__new__(Nodes)
    n.material, n.tree = material, material.node_tree
    end = next(x for x in n.tree.nodes if x.type == "OUTPUT_MATERIAL")
    before = end.inputs["Surface"].links[0].from_socket
    high, wide, fine = height_of(n), by_place(n, 22, 6, 0.7), by_place(n, 3.2, 5, 0.7)
    share = n.math("ADD", n.math("DIVIDE", n.math("SUBTRACT", to, high), to), n.math("ADD", n.fit(wide, 0.3, 0.7, -0.75, 0.55), n.fit(fine, 0.3, 0.7, -0.35, 0.35)))
    share = n.math("MULTIPLY", n.fit(share, 0.28, 0.62), most)
    mud = n.tree.nodes.new("ShaderNodeBsdfPrincipled")
    n.put(mud.inputs["Base Color"], n.mix(MUD[0], tuple(c * 1.25 for c in MUD[1]), n.fit(fine, 0.35, 0.65)))
    n.put(mud.inputs["Roughness"], n.fit(wide, 0.4, 0.6, 0.45, 0.9))
    n.put(mud.inputs["Normal"], n.bump(fine, 0.9))
    both = n.tree.nodes.new("ShaderNodeMixShader")
    n.put(both.inputs[0], share)
    n.tree.links.new(before, both.inputs[1])
    n.tree.links.new(mud.outputs[0], both.inputs[2])
    last = both
    if burnt:
        black = n.tree.nodes.new("ShaderNodeBsdfPrincipled")
        n.put(black.inputs["Base Color"], n.mix((0.006, 0.0055, 0.005), (0.050, 0.048, 0.046), n.fit(fine, 0.52, 0.72)))
        n.put(black.inputs["Roughness"], 0.75)
        last = n.tree.nodes.new("ShaderNodeMixShader")
        n.put(last.inputs[0], n.math("MULTIPLY", n.fit(n.math("ADD", n.layer("burn"), n.fit(wide, 0.3, 0.7, -0.22, 0.22)), 0.30, 0.62), 0.92))
        n.tree.links.new(both.outputs[0], last.inputs[1])
        n.tree.links.new(black.outputs[0], last.inputs[2])
    n.tree.links.new(last.outputs[0], end.inputs["Surface"])
    return material


def ground(lighter=1.0):
    """Trampled earth. Its wetness, its water, its hollows, its burnt and its freshly dug places come from the mesh."""
    n = Nodes("mud")
    wet, water, hollow, burn, fresh = (n.layer(k) for k in ("wet", "water", "hollow", "burn", "fresh"))
    wide, middle, fine, grit = n.noise(140, 5, 0.62), n.noise(24, 6, 0.66), n.noise(3.6, 6, 0.70), n.noise(0.95, 4, 0.7)
    dry = n.mix(MUD[1], MUD[2], n.math("ADD", n.fit(wide, 0.34, 0.66, 0, 0.55), n.fit(middle, 0.32, 0.68, -0.15, 0.55)))
    dry = n.mix(dry, tuple(c * 0.62 for c in MUD[1]), n.fit(fine, 0.53, 0.72, 0, 0.75))
    dry = n.mix(dry, (0.205, 0.192, 0.172), n.math("MULTIPLY", n.fit(grit, 0.60, 0.70), 0.5))
    # FRESH EARTH from the trenches is browner and darker, with small pale stones in it.
    dug = n.mix((0.038, 0.029, 0.021), (0.108, 0.085, 0.062), n.math("ADD", n.fit(middle, 0.35, 0.65, 0, 0.6), n.fit(fine, 0.35, 0.65, -0.1, 0.4)))
    dug = n.mix(dug, (0.24, 0.215, 0.185), n.fit(n.cells(6.5, "F1"), 0.17, 0.10))
    colour = n.mix(dry, dug, n.math("MULTIPLY", fresh, 0.85))
    # HIGH EDGES DRY FIRST and are pale, hollows stay dark.
    colour = n.mix(colour, tuple(min(1, c * 1.45) for c in MUD[2]), n.math("MULTIPLY", n.fit(hollow, 0.15, 1.1), 0.34))
    colour = n.mix(colour, MUD[0], n.math("MULTIPLY", n.fit(hollow, -0.06, -0.70), 0.72))
    damp = n.fit(n.math("ADD", wet, n.math("ADD", n.fit(middle, 0.3, 0.7, -0.20, 0.20), n.fit(fine, 0.3, 0.7, -0.10, 0.10))), 0.22, 0.78)
    colour = n.mix(colour, n.mix(tuple(c * 0.80 for c in MUD[0]), MUD[1], n.fit(middle, 0.35, 0.68, 0, 0.5)), damp)
    # BURNT: black crust, grey ash in the hollows.
    ragged = n.fit(n.math("ADD", burn, n.math("ADD", n.fit(middle, 0.3, 0.7, -0.26, 0.26), n.fit(fine, 0.3, 0.7, -0.12, 0.12))), 0.34, 0.62)
    coal = n.mix((0.0065, 0.006, 0.0055), (0.034, 0.031, 0.029), n.fit(fine, 0.42, 0.68))
    coal = n.mix(coal, (0.215, 0.208, 0.200), n.math("MULTIPLY", n.fit(n.noise(17, 6, 0.72), 0.555, 0.66), 0.75))
    colour = n.mix(colour, coal, n.math("MULTIPLY", ragged, 0.93))
    # WATER is brown and thick; where it is a hand deep one no longer sees the ground.
    deep = n.fit(water, 0.0, 3.0)
    is_water = n.fit(water, 0.02, 0.22)
    pool = n.mix((0.060, 0.049, 0.038), (0.021, 0.018, 0.0155), deep)
    pool = n.mix(pool, (0.125, 0.113, 0.098), n.math("MULTIPLY", n.fit(n.noise(11, 6, 0.7, (1, 1, 1), 1.0), 0.58, 0.66), 0.30))
    colour = n.mix(colour, pool, is_water)
    rough = n.math("ADD", n.math("MULTIPLY", n.fit(fine, 0.3, 0.7, 0.78, 1.0), n.math("SUBTRACT", 1.0, damp)), n.math("MULTIPLY", n.fit(fine, 0.32, 0.68, 0.24, 0.58), damp))
    rough = n.math("ADD", n.math("MULTIPLY", rough, n.math("SUBTRACT", 1.0, is_water)), n.math("MULTIPLY", n.fit(n.noise(60, 3), 0.4, 0.7, 0.035, 0.11), is_water))
    solid = n.math("SUBTRACT", 1.0, is_water)
    normal = n.bump(n.math("MULTIPLY", grit, solid), 0.22, n.bump(n.math("MULTIPLY", fine, solid), 1.15, n.bump(n.math("MULTIPLY", n.noise(7, 2), is_water), 0.05)))
    if lighter != 1.0:
        up = n.tree.nodes.new("ShaderNodeVectorMath")
        up.operation = "SCALE"
        n.put(up.inputs[0], colour)
        up.inputs["Scale"].default_value = lighter
        colour = up.outputs[0]
    n.set(Base_Color=colour, Roughness=rough, Normal=normal, Specular_IOR_Level=n.math("ADD", 0.28, n.math("ADD", n.math("MULTIPLY", damp, 0.30), n.math("MULTIPLY", is_water, 0.42))))
    return n.material


def bark():
    n = Nodes("bark")
    tone, wide, fine = n.layer("tone"), n.noise(30, 4), n.noise(1.9, 5, 0.7)
    own, lines = n.tree.nodes.new("ShaderNodeAttribute"), n.tree.nodes.new("ShaderNodeTexNoise")
    own.attribute_name = "grain"
    n.tree.links.new(own.outputs["Vector"], lines.inputs["Vector"])
    for key, value in (("Scale", 1 / 3.4), ("Detail", 5), ("Roughness", 0.62), ("Distortion", 0.8)):
        n.put(lines.inputs[key], value)
    crack = n.fit(lines.outputs[0], 0.40, 0.56)
    colour = n.mix((0.024, 0.019, 0.015), n.mix((0.085, 0.068, 0.054), (0.165, 0.145, 0.122), tone), crack)
    # Bark has come off in places; the wood below is grey.
    bare = n.fit(n.math("ADD", wide, n.math("MULTIPLY", tone, 0.16)), 0.60, 0.65)
    colour = n.mix(colour, n.mix((0.120, 0.100, 0.080), (0.235, 0.205, 0.170), n.fit(lines.outputs[0], 0.35, 0.65)), bare)
    colour = n.mix(colour, (0.016, 0.013, 0.011), n.fit(fine, 0.56, 0.74, 0, 0.6))
    colour = n.mix(colour, (0.012, 0.010, 0.008), n.fit(ao(n, 11), 0.8, 0.3, 0, 0.85))
    n.set(Base_Color=colour, Roughness=0.9, Normal=n.bump(crack, 1.1, n.bump(fine, 0.3)), Specular_IOR_Level=0.25)
    return n.material


def wicker():
    n = Nodes("wicker")
    tone, fine = n.layer("tone"), n.noise(1.4, 5, 0.7)
    colour = n.mix((0.070, 0.050, 0.034), (0.235, 0.182, 0.125), n.math("ADD", n.math("MULTIPLY", tone, 0.8), n.fit(n.noise(34, 4), 0.35, 0.65, -0.2, 0.3)))
    colour = n.mix(colour, (0.026, 0.019, 0.014), n.fit(fine, 0.54, 0.72, 0, 0.7))
    colour = n.mix(colour, (0.010, 0.008, 0.006), n.fit(ao(n, 5), 0.85, 0.35, 0, 0.9))
    n.set(Base_Color=colour, Roughness=0.8, Normal=n.bump(fine, 0.2), Specular_IOR_Level=0.3)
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


def paper():
    n = Nodes("paper")
    colour = n.mix((0.105, 0.082, 0.052), (0.285, 0.238, 0.162), n.fit(n.noise(16, 6, 0.65), 0.3, 0.68))
    ink = n.math("MULTIPLY", n.fit(n.math("ABSOLUTE", n.math("SUBTRACT", n.noise(21, 3), 0.5)), 0.012, 0.004), n.fit(n.noise(40, 2), 0.42, 0.5))
    n.set(Base_Color=n.mix(colour, (0.03, 0.025, 0.022), n.math("MULTIPLY", ink, 0.8)), Roughness=0.9, Normal=n.bump(n.noise(3, 4), 0.2))
    return n.material


def leather():
    n = Nodes("leather")
    colour = n.mix((0.030, 0.020, 0.013), (0.110, 0.074, 0.048), n.fit(n.noise(9, 6, 0.7), 0.35, 0.68))
    n.set(Base_Color=n.mix(colour, (0.008, 0.006, 0.005), n.fit(ao(n, 6), 0.8, 0.3, 0, 0.8)), Roughness=n.fit(n.noise(3, 4), 0.35, 0.65, 0.42, 0.75), Normal=n.bump(n.noise(1.3, 5), 0.2))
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


def clouds(open_at, covered=False, through=0.50):
    """Broken cloud between the sun and the ground: seen by nothing, it only takes light away in large soft patches; `open_at` lies in the sun.

    `through` is how much of the sun a cloud lets through."""
    n = Nodes("clouds")
    n.tree.nodes.remove(n.skin)
    drift = by_place(n, 1050, 4, 0.55, 0.6)
    away = n.tree.nodes.new("ShaderNodeVectorMath")
    away.operation = "DISTANCE"
    n.put(away.inputs[0], geometry(n, "Position"))
    away.inputs[1].default_value = tuple(open_at)
    share = n.math("MAXIMUM", n.fit(drift, 0.40, 0.60), n.fit(n.math("ADD", away.outputs["Value"], n.fit(drift, 0.3, 0.7, 260, -260)), 820, 420))
    if covered:
        share = 0.0
    clear = n.tree.nodes.new("ShaderNodeBsdfTransparent")
    n.put(clear.inputs[0], n.mix((through, through + 0.005, through + 0.02), (1, 1, 1), share))
    n.tree.links.new(clear.outputs[0], n.end.inputs["Surface"])
    return n.material


def dead_grass():
    n = Nodes("dead_grass")
    colour = n.mix((0.060, 0.046, 0.028), (0.225, 0.188, 0.118), n.layer("tone"))
    n.set(Base_Color=colour, Roughness=0.85, Specular_IOR_Level=0.2)
    return n.material


def coals():
    """Burnt wood with fire left in its cracks: most of it black, the heat only in thin uneven lines."""
    n = Nodes("coals")
    crack, wide, fine = n.noise(3.4, 5, 0.7, (1, 1, 1), 1.6), n.noise(11, 3), n.noise(1.0, 4, 0.7)
    line = n.fit(n.math("ABSOLUTE", n.math("SUBTRACT", crack, 0.5)), 0.034, 0.002)
    heat = n.math("MULTIPLY", line, n.fit(wide, 0.42, 0.62))
    heat = n.math("ADD", heat, n.math("MULTIPLY", n.fit(ao(n, 5), 0.42, 0.06), n.fit(wide, 0.46, 0.64)), clamp=True)
    n.set(Base_Color=n.mix((0.006, 0.0055, 0.005), (0.085, 0.080, 0.076), n.fit(fine, 0.55, 0.72)), Roughness=0.95, Normal=n.bump(fine, 0.4),
          Emission_Color=n.mix((0.60, 0.060, 0.003), (1.0, 0.34, 0.020), heat), Emission_Strength=n.math("MULTIPLY", heat, 1.7))
    return n.material


def fire(name, at, high=46.0, wide=17.0, top=250.0, lean=(0.42, 0.16)):
    """What burns above the coals at `at`: a few thin tongues one can look through, and dark smoke that takes light from below.

    A material for the inside of a box; the smoke leans with the wind by `lean` for each centimetre of height."""
    n = Nodes(name)
    n.tree.nodes.remove(n.skin)
    apart = n.tree.nodes.new("ShaderNodeSeparateXYZ")
    n.put(apart.inputs[0], geometry(n, "Position"))
    h = n.math("SUBTRACT", apart.outputs[2], float(at[2]))
    up = n.math("MAXIMUM", h, 0.0)

    def beside(axis, slope, bend):
        drift = n.math("MULTIPLY", n.math("POWER", n.math("DIVIDE", up, 100.0), bend), 100.0 * slope)
        return n.math("SUBTRACT", n.math("SUBTRACT", apart.outputs[axis], float(at[axis])), drift)

    def cloud(x, y, z, size, stretch, detail, twist, seed):
        where, node = n.tree.nodes.new("ShaderNodeCombineXYZ"), n.tree.nodes.new("ShaderNodeTexNoise")
        node.noise_dimensions = "4D"
        for k, v in enumerate((x, y, n.math("MULTIPLY", z, stretch))):
            n.put(where.inputs[k], v)
        n.tree.links.new(where.outputs[0], node.inputs["Vector"])
        for key, value in (("W", seed), ("Scale", 1 / size), ("Detail", detail), ("Roughness", 0.55), ("Distortion", twist)):
            n.put(node.inputs[key], value)
        return node.outputs[0]

    def round_(x, y):
        return n.math("SQRT", n.math("ADD", n.math("MULTIPLY", x, x), n.math("MULTIPLY", y, y)))

    seed = float(at[0]) * 0.013 + float(at[1]) * 0.007
    x, y = beside(0, lean[0] * 0.8, 1.4), beside(1, lean[1] * 0.8, 1.4)
    t = n.math("DIVIDE", h, high)
    # TONGUES: tall narrow noise, cut away more and more towards the top and the sides.
    tongue = cloud(x, y, h, 8.5, 0.30, 2.5, 0.9, seed)
    keep = n.math("ADD", n.math("MULTIPLY", n.math("POWER", n.math("DIVIDE", round_(x, y), wide), 2.0), 0.20), n.math("MULTIPLY", t, 0.22))
    body = n.math("MULTIPLY", n.fit(n.math("SUBTRACT", tongue, keep), 0.355, 0.555), n.fit(h, -5.0, 3.0))
    colour = n.mix((1.0, 0.43, 0.040), (0.90, 0.170, 0.006), n.fit(t, 0.05, 0.85))
    # SMOKE: begins where the tongues end and grows wider.
    x, y = beside(0, lean[0], 1.25), beside(1, lean[1], 1.25)
    girth = n.math("ADD", 9.0, n.math("MULTIPLY", up, 0.17))
    column = n.math("MULTIPLY", n.fit(n.math("DIVIDE", round_(x, y), girth), 1.25, 0.25), n.math("MULTIPLY", n.fit(h, 6.0, 75.0), n.fit(h, top, 0.40 * top)))
    smoke_ = n.math("MULTIPLY", column, n.fit(cloud(x, y, h, 21.0, 0.62, 6, 1.2, seed + 5), 0.42, 0.62))
    below = n.math("POWER", n.fit(h, 120.0, 12.0), 1.6)
    shine, soot, grey, first, both = (n.tree.nodes.new(f"ShaderNode{k}") for k in ("Emission", "VolumeAbsorption", "VolumeScatter", "AddShader", "AddShader"))
    hot = n.math("MULTIPLY", body, 0.12)
    warm = n.math("MULTIPLY", n.math("MULTIPLY", smoke_, below), 0.0100)
    n.put(shine.inputs[0], n.mix(colour, (1.0, 0.27, 0.055), n.math("DIVIDE", warm, n.math("ADD", n.math("ADD", hot, warm), 1e-5))))
    n.put(shine.inputs[1], n.math("ADD", hot, warm))
    n.put(soot.inputs["Color"], (0.12, 0.12, 0.12))
    n.put(soot.inputs["Density"], n.math("MULTIPLY", smoke_, 0.075))
    n.put(grey.inputs["Color"], (0.42, 0.42, 0.44))
    n.put(grey.inputs["Density"], n.math("MULTIPLY", smoke_, 0.055))
    for a, b in ((shine, first.inputs[0]), (soot, first.inputs[1]), (first, both.inputs[0]), (grey, both.inputs[1])):
        n.tree.links.new(a.outputs[0], b)
    n.tree.links.new(both.outputs[0], n.end.inputs["Volume"])
    return n.material


def embers_glow(name, strength, share, size, seed):
    """Light of a fire one does not see itself, on the ground between houses or in the haze above them."""
    return smoke(name, share, (1.0, 0.140, 0.012), size, seed, strength, (0.30, 0.76))


def soot_black():
    """What the enemy's army wears: cloth black with soot, and steel that was blackened in the fire and is bare only at its worn edges."""
    dye = ((0.0085, 0.0082, 0.0080), (0.0270, 0.0262, 0.0255))
    worn = {"cloth": war_cloth("black_cloth", dye=dye), "sign": war_cloth("black_sign", True, dye),
            # Warmer than bare steel: the sky it mirrors is blue, and under it soot must still look black.
            "steel": steel("black_steel", (0.0125, 0.0112, 0.0100), (0.0400, 0.0366, 0.0330), 0.30, soot=0.9), "iron": steel("black_iron", (0.0118, 0.0106, 0.0095), (0.0370, 0.0340, 0.0305), 0.4, soot=0.9), "leather": leather(),
            # Rolled edges, rivets and the blade's edge are rubbed bare: they catch the light.
            "edge": steel("black_edge", (0.062, 0.062, 0.064), (0.185, 0.187, 0.194), 0.22, 0.4)}
    for material in worn.values():
        soiled(material, 26.0, burnt=False)
    return worn


def all_looks(lighter=1.0):
    made = {
        "wood": wood("wood", (0.052, 0.042, 0.033), (0.168, 0.144, 0.118)), "cut": wood("cut", (0.135, 0.104, 0.070), (0.330, 0.268, 0.188)), "bark": bark(), "wicker": wicker(),
        "rope": rope(), "iron": steel("iron", (0.040, 0.041, 0.044), (0.120, 0.122, 0.130), 0.75), "steel": steel(), "great": steel("great", (0.050, 0.051, 0.055), (0.125, 0.128, 0.137), 0.62, 0.55, True, 64.0),
        "gun": steel("gun", (0.034, 0.035, 0.038), (0.098, 0.100, 0.108), 0.55, 0.8),
        "cloth": war_cloth(), "sign": war_cloth("war_sign", True), "leather": leather(), "sackcloth": wood("sackcloth", (0.095, 0.080, 0.060), (0.195, 0.168, 0.130)),
        "ball": stone("ball", (0.105, 0.102, 0.098), (0.255, 0.248, 0.236), dirty=0.7), "rubble": stone("rubble", (0.085, 0.078, 0.070), (0.235, 0.220, 0.200), dirty=0.8), "grass": dead_grass(), "paper": paper(),
    }
    for name, material in made.items():
        soiled(material, {"great": 13.0, "grass": 5.0, "rubble": 7.0, "ball": 11.0, "steel": 22.0}.get(name, 26.0), burnt=name != "grass")
    made["mud"] = ground(lighter)
    made["ember"], made["spark"] = coals(), glow("spark", (1.0, 0.33, 0.05), 5.0)
    return made


def clay():
    def one(name, value):
        n = Nodes(name)
        n.set(Base_Color=(value,) * 3, Roughness=0.9)
        return n.material

    earth, timber, metal, cloth = one("clay_mud", 0.36), one("clay_wood", 0.20), one("clay_steel", 0.07), one("clay_cloth", 0.12)
    return {"mud": earth, "steel": metal, "gun": metal, "great": metal, "iron": metal, "cloth": cloth, "sign": cloth, "ball": earth, "rubble": earth, "*": timber}


__all__ = ["all_looks", "bpy", "clay", "clouds", "ground", "smoke", "soiled", "soot_black"]
