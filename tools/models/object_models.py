"""The things that dungeon modifiers put into the world, in Blender: a look at them, and the files for the game.

    blender --background --factory-startup -t 4 --python object_models.py -- look <pictures> <folder> <thing> ... [near|game|room|room_grey|game_grey|five|five_grey|grey|close|alone] [<state> ...]
    blender --background --factory-startup -t 4 --python object_models.py -- export <pictures> <folder> [<thing> ...]

`<pictures>` holds the three shared pictures of each Cataclysm: `war_surfaces.py` and `demon_surfaces.py` write them.
A thing is made as numbers in its own file and stands in `THINGS`; each of its states is a few parts, and each part a `Pile`
with the place it stands at and how it is turned there. NOTHING HERE USES AN ART PACK, so the models may go into git.
"""

from __future__ import annotations

import importlib
import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import bmesh  # noqa: E402
import numpy as np  # noqa: E402
from mathutils import Matrix, Vector  # noqa: E402

bpy = kit.bpy

#: A thing: the name its files begin with, the file here that makes it and the name of its states there, the pictures it wears,
#: how far apart its states stand in the picture from the game's camera, and how they are turned there.
#: Each state is what makes its parts and how much LIFE it shows, 0 to 1. A part with the same name in two states is the same model.
THINGS = {
    "wagon": ("War_SupplyWagon", "wagon_shapes", "STATES", "wagon", 390, -68),
    "rift": ("Demonic_RiftAltar", "altar_shapes", "RIFT", "demon", 390, -70),
    "pact": ("Demonic_PactAltar", "altar_shapes", "PACT", "demon", 340, -70),
    "blood": ("Demonic_BloodAltar", "altar_shapes", "BLOOD", "demon", 340, -58),
    "abyss": ("Demonic_AbyssalRift", "gate_shapes", "ABYSS", "demon", 560, -90),
    "beacon": ("Demonic_InfernalBeacon", "gate_shapes", "BEACON", "demon", 300, -75),
    "gates": ("Demonic_BloodGates", "gate_shapes", "GATES", "demon", 470, -90),
    "seal": ("Demonic_InfernalSeal", "gate_shapes", "SEAL", "demon", 390, -84),
    "fury": ("War_RelicFury", "relic_shapes", "FURY", "war_things", 340, -75),
    "haste": ("War_RelicHaste", "relic_shapes", "HASTE", "war_things", 340, -75),
    "bulwark": ("War_RelicBulwark", "relic_shapes", "BULWARK", "war_things", 340, -75),
    "arms": ("Death", "death_arms_shapes", "STATES", "death_arms", 210, -60),
    "reach": ("Death", "death_reach_shapes", "STATES", "death_reach", 210, -50),
    "fist": ("Death", "death_grips_shapes", "FIST", "death_grips", 210, -50),
    "whip": ("Death", "death_grips_shapes", "WHIP", "death_grips", 400, -50),
    "far": ("Death", "death_far_shapes", "FAR", "death_far", 260, -50),
    "totem": ("Death_GrimTotem", "death_placed_shapes", "TOTEM", "death_things", 330, -80),
    "bloom": ("Death_NecroticBloom", "death_placed_shapes", "BLOOM", "death_things", 340, -80),
    "coffin": ("Death_ObsidianSarcophagus", "death_placed_shapes", "SARCOPHAGUS", "death_things", 500, -78),
    "pyre": ("Death_BonePyre", "death_placed_shapes", "PYRE", "death_things", 430, -80),
    "banner": ("War_WarBanner", "banner_shapes", "BANNER", "war_things", 330, -80),
    "portal": ("Void_Portal", "portal_shapes", "PORTAL", "void_arch", 460, -86),
    "crack": ("Void_GraspingTentacles", "crack_shapes", "CRACK", "void_things", 300, 0),
    "anchor": ("Demonic_SoulAnchor", "psyker_shapes", "ANCHOR", "demon", 390, -80),
    "darkseal": ("Void_dark_seal", "dark_seal", "STATES", "void_seal", 480, -90),
    "threads": ("Void_stair_threads", "stair_threads", "STATES", "void_threads", 560, -70),
    "conduit": ("Demonic_PsychicConduit", "psyker_shapes", "CONDUIT", "demon", 390, -80),
    "pillar": ("Demonic_StonePillar", "psyker_shapes", "PILLAR", "demon", 340, -80),
}


#: Where the parts of each exported thing belong in each of its states: from its zero on the floor, in cm, left is +y; the turn about x, then y, then z, in degrees.
PLACES = pathlib.Path(__file__).resolve().with_name("object_places.json")

#: What is looked at from 1.5 m: in which state, which place, and from which side.
CLOSE = {
    "anchor": {"whole": (((-2, 0, 190), (1, 0.3, 0.7)), ((60, 8, 130), (0.8, -0.8, 0.8)))},
    "beacon": {"lit": (((3, -2, 222), (1, 0.4, 0.9)), ((55, 14, 10), (1, 0.6, 0.9)))},
    "gates": {"full": (((8, 58, 28), (0.9, 0.2, 1)), ((-120, 10, 30), (0.8, 0.6, 1)))},
    "seal": {"four": (((95, 95, 24), (0.9, 0.5, 0.9)), ((30, 60, 24), (0.7, 0.2, 1)))},
    "abyss": {"wide": (((40, 130, 150), (1, -0.6, 0.5)),)},
    "totem": {"stands": (((2, -4, 212), (1, -0.35, 0.45)),), "cleansed": (((20, 40, 20), (1, 0.2, 0.7)),)},
    "bloom": {"closed": (((0, 0, 96), (1, -0.4, 0.6)),), "open": (((4, 0, 82), (1, -0.3, 0.9)),), "flat": (((30, 0, 10), (1, -0.4, 1)),)},
    "coffin": {"sealed": (((40, 70, 78), (1, 0.7, 0.8)),), "three_broken": (((55, -20, 45), (1, -0.5, 0.8)),), "open": (((0, -50, 80), (0.8, -0.5, 1)),)},
    "pyre": {"loose": (((60, 40, 10), (1, 0.3, 0.8)),), "gathered": (((5, 0, 62), (1, -0.3, 0.6)),)},
    "banner": {"rolled": (((12, 0, 325), (1, -0.4, 0.3)),), "planted": (((12, 20, 170), (1, 0.4, 0.3)),), "held": (((20, 0, 210), (1, -0.4, 0.3)),), "flag": (((0, 20, 100), (1, -0.3, 0.5)),)},
    "portal": {"rests": (((10, 60, 235), (1, -0.3, 0.3)),), "eye": (((10, 0, 164), (1, -0.25, 0.3)),), "arms": (((10, 48, 165), (1, -0.35, 0.35)),)},
    "crack": {"there": (((10, 0, 4), (1, -0.4, 1.1)),)},
    "reach": {"dead_arm": (((2, 0, 48), (1, -0.35, 0.45)),), "dead_arm_shut": (((-12, 0, 25), (0.7, -0.8, 0.7)),), "wraith": (((8, 0, 132), (1, -0.4, 0.55)),), "icicles": (((-22, 0, 94), (0.2, -1, 0.35)),)},
}

#: What a thing may have in one state, all its parts together (the coordinator's limits of 2026-12-23, 18:02): one wagon walks through a dungeon, the others
#: stand once or twice on a floor. The last six (2026-12-24, 21:08): 8,000, and 3,000 for the pyre, which stands there more often.
MOST, MORE = 15000, {"wagon": 25000, "anchor": 20000, "pyre": 3000, "crack": 3000} | dict.fromkeys(("totem", "bloom", "coffin", "banner", "portal"), 8000)

#: Of these things only these states are written to files; the others are for the pictures.
WRITTEN = {"threads": ("whole", "torn"), "darkseal": ("shut",), "arms": ("bell", "stone1", "stone2", "stone3", "ridge", "ridge_skull", "slab", "slab_broken")}
#: Which pictures have a second set beside them: the word in a part's name that says it wears that one, and how its files begin.
SECOND = {"war_things": ("cloth", "war_flags"), "wagon": ("cloth", "wagon_cloth"), "demon": ("head", "rift"), "void_seal": ("eye", "void_eye"), "void_things": ("eye", "void_eye"), "void_arch": ("eye", "void_eye")}
#: Picture sets without metal, whose third picture's blue is their cover: 0 where cloth has a hole.
COVERED = ("death_reach", "death_grips", "death_far")

#: Fresh blood as `object_import.py` has it, which says why: rougher than its picture, wet blood smoother, how much of the light it
#: takes in, and how much of that the wettest gives back.
BLOOD_ROUGHER, WET_SMOOTHER, BLOOD_TAKES, WET_GIVES_BACK = 0.13, 0.02, 0.46, 0.03

#: What a set's light looks like where it is weakest and strongest, as `object_import.py` has it, which says why.
COLD, PALE, EMBERS = ((0.075, 0.150, 0.100), (0.560, 0.760, 0.610)), ((0.78, 0.86, 1.0), (0.78, 0.86, 1.0)), ((0.55, 0.018, 0.002), (1.0, 0.26, 0.040))

#: As `object_import.py` has them, which says why: how bright a set's full heat is, which set wears another's pictures, what is changed there, what
#: is wet, the light out of the portal's tear, and how much of a set's colour is taken out.
GLOWS = {"void_eye": 9.0}
SAME_PICTURES = {"void_arch": "void_things"}
LIGHTER = {"void_arch": ((0.08, 0.20, (1.8, 1.8, 1.8), 0.25), (0.28, 0.62, (0.48, 0.54, 0.68), 0.0), (0.62, 1.0, (1.8, 1.8, 1.8), 0.22))}
WET = {"void_arch": (0.28, 0.62, 0.24, 0.38, 0.13, (0.46, 0.50, 0.60))}
SEAM = {"void_arch": ((0.40, 0.20, 0.85), 2.4)}
FADED = {"war_flags": 0.5}

#: What the player stands ON, and where: in the pictures the figure stands there and not beside it.
STOOD_ON = {"darkseal": (-62, -42, 3)}

#: So many centimetres of the floor the game's camera sees from side to side, 8 m away.
IN_A_ROW = 1580


def stone_floor(light):
    """Worn slabs, dark or light, so that a black thing is judged against something and not against plain grey."""
    n = kit.Nodes("floor")
    wide, fine, cracks = n.noise(90, 6, 0.6), n.noise(7, 6, 0.65), n.fit(n.cells(120), 0.030, 0.012)
    low, high = ((0.105, 0.098, 0.090), (0.23, 0.215, 0.195)) if light else ((0.020, 0.018, 0.019), (0.050, 0.046, 0.045))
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


def states_of(thing, only=()):
    _, module, table, *_ = THINGS[thing]
    made = {}
    for name, (make, life) in getattr(importlib.import_module(module), table).items():
        if not only or name in only:
            made[name] = (make(), life)
            each = {part: one[0].triangles() for part, one in made[name][0].items()}
            print("OM2 made", thing, name, sum(each.values()), each)
    return made


def tinted(n, a, b, how="MULTIPLY"):
    node = n.tree.nodes.new("ShaderNodeMix")
    node.data_type, node.blend_type = "RGBA", how
    for k, v in ((0, 1.0), (6, a), (7, b)):
        n.put(node.inputs[k], v)
    return node.outputs[2]


def shone_on(n, colour, light, share):
    """What a light that is stronger than 1 may be gives back from this colour."""
    node, both = n.tree.nodes.new("ShaderNodeVectorMath"), n.tree.nodes.new("ShaderNodeVectorMath")
    node.operation, both.operation = "MULTIPLY", "SCALE"
    n.put(node.inputs[0], colour)
    node.inputs[1].default_value = light
    n.put(both.inputs[0], node.outputs[0])
    n.put(both.inputs["Scale"], share)
    return both.outputs[0]


def wears(folder, first, both_sides=False, life=1.0):
    """The preview's material. In Unreal it is made anew from the same three pictures and the same corner colours.

    `<first>_colour`, `<first>_normal` (Unreal's way round) and `<first>_orm`: open, rough, metal. The corner colour: red sway (on Demonic stone: old blood), green a worn edge (on
    fresh blood, which is far redder than green in the picture: how wet it is),
    blue the part's own shade. Where alpha is below 1 the third picture's blue is heat instead of metal, and it glows by 1 minus alpha, times `life`:
    the one number that the game sets for each thing."""
    n = kit.Nodes(first + ("_cloth" if both_sides else ""))
    war = first.startswith(("war", "wagon"))
    if both_sides:
        first = SECOND.get(first, ("", first))[1]

    def shown(name, plain):
        node = n.tree.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(folder / f"{SAME_PICTURES.get(first, first)}_{name}.png"), check_existing=True)
        node.image.colorspace_settings.name = "Non-Color" if plain else "sRGB"
        if first == "void_eye":
            node.extension = "EXTEND"
        return node.outputs[0]

    def split(socket):
        node = n.tree.nodes.new("ShaderNodeSeparateColor")
        n.put(node.inputs[0], socket)
        return node.outputs

    corner = n.tree.nodes.new("ShaderNodeVertexColor")
    corner.layer_name = "Color"
    old, worn, shade = split(corner.outputs[0])[:3]
    open_, rough, metal = split(shown("orm", True))[:3]
    if first in COVERED:
        # NOTHING OF THIS SET IS METAL: its blue says where there is cloth and where it has a hole.
        n.set(Alpha=n.math("GREATER_THAN", metal, 0.5))
        metal = n.math("MULTIPLY", metal, 0.0)
    cold = corner.outputs["Alpha"]
    heat, metal = n.math("MULTIPLY", n.math("MULTIPLY", metal, n.math("SUBTRACT", 1.0, cold)), life), n.math("MULTIPLY", metal, cold)
    lit = n.mix((0.62, 0.62, 0.64), (1.22, 1.18, 1.12), shade) if war else n.mix((0.22, 0.22, 0.23), (1.35, 1.30, 1.26), shade)
    multiply = n.tree.nodes.new("ShaderNodeMix")
    multiply.data_type, multiply.blend_type = "RGBA", "MULTIPLY"
    for k, v in ((0, 1.0), (6, shown("colour", False)), (7, lit)):
        n.put(multiply.inputs[k], v)
    fresh = 0.0
    if first == "demon":
        red, green = split(shown("colour", False))[:2]
        fresh = n.fit(n.math("SUBTRACT", red, n.math("MULTIPLY", green, 4.0)), 0.002, 0.010)
        # WET BLOOD is not worn: it is as red as before and a little smoother. It lies flat and must not mirror the sun.
        wet = n.math("MULTIPLY", worn, fresh)
        rough = n.math("SUBTRACT", n.math("ADD", rough, n.math("MULTIPLY", fresh, BLOOD_ROUGHER)), n.math("MULTIPLY", wet, WET_SMOOTHER))
        worn = n.math("MULTIPLY", worn, n.math("SUBTRACT", 1.0, fresh))
    wear = n.math("MULTIPLY", worn, n.fit(n.noise(5, 4), 0.42, 0.62))
    bright = n.mix((0.165, 0.128, 0.092) if war else (0.085, 0.078, 0.074), (0.27, 0.265, 0.26), metal)
    skin, dull = n.mix(multiply.outputs[2], bright, n.math("MULTIPLY", wear, 0.62)), n.math("SUBTRACT", rough, n.math("MULTIPLY", wear, n.math("MULTIPLY", metal, 0.16)))
    if first in LIGHTER or first in FADED:
        own = 0.0
        change = n.tree.nodes.new("ShaderNodeHueSaturation")
        n.put(change.inputs["Color"], skin)
        n.put(change.inputs["Saturation"], 1.0 - FADED.get(first, 0.0))
        if first in LIGHTER:
            place = n.tree.nodes.new("ShaderNodeSeparateXYZ")
            n.put(place.inputs[0], n.tree.nodes.new("ShaderNodeUVMap").outputs[0])
            down = n.math("SUBTRACT", 1.0, place.outputs[1])
            within = lambda top, bottom: n.math("MULTIPLY", n.math("GREATER_THAN", down, top), n.math("LESS_THAN", down, bottom))  # noqa: E731
        skin = change.outputs[0]
        for top, bottom, more, gives in LIGHTER.get(first, ()):
            inside = within(top, bottom)
            skin, own = tinted(n, skin, n.mix((1, 1, 1), more, inside)), n.math("ADD", own, n.math("MULTIPLY", inside, gives))
    if first == "demon":
        # OLD BLOOD has dried into the stone: its edge is uneven, and it is as dull as the stone.
        dried = n.math("MULTIPLY", n.fit(n.math("ADD", old, n.math("MULTIPLY", n.math("SUBTRACT", n.noise(9, 5), 0.5), 0.9)), 0.30, 0.62), 0.90)
        skin = n.mix(skin, (0.0135, 0.0040, 0.0032), dried)
        dull = n.math("ADD", n.math("MULTIPLY", dull, n.math("SUBTRACT", 1.0, dried)), n.math("MULTIPLY", dried, 0.90))
        # IT TAKES THE LIGHT IN: without this its own skin is lighter than its colour.
        # FRESH BLOOD reflects little of the sky too, and wet blood hardly more.
        n.set(Specular_IOR_Level=n.math("SUBTRACT", 0.5, n.math("MULTIPLY", n.math("SUBTRACT", n.math("MAXIMUM", dried, fresh), n.math("MULTIPLY", wet, WET_GIVES_BACK)), BLOOD_TAKES)))
    shines, strong = n.mix(*{"death": COLD, "void": PALE}.get(first.split("_")[0], EMBERS), heat), n.math("MULTIPLY", n.math("POWER", heat, 1.3), GLOWS.get(first, 3.0))
    if first in WET:
        top, bottom, wettest, driest, *_ = WET[first]
        dry = n.fit(rough, 0.50, 0.74)
        dull = n.mix(dull, n.mix(wettest, driest, dry), within(top, bottom))
    n.set(Base_Color=skin, Metallic=metal, Roughness=dull, Emission_Color=shines, Emission_Strength=strong)
    turned = split(shown("normal", True))
    back = n.tree.nodes.new("ShaderNodeCombineColor")
    for k, v in enumerate((turned[0], n.math("SUBTRACT", 1.0, turned[1]), turned[2])):
        n.put(back.inputs[k], v)
    node = n.tree.nodes.new("ShaderNodeNormalMap")
    n.put(node.inputs["Color"], back.outputs[0])
    n.set(Normal=node.outputs[0])
    if first in WET:
        # Nothing of these pictures is hot, so this is all the light they give.
        mirrored, facing = n.tree.nodes.new("ShaderNodeVectorMath"), n.tree.nodes.new("ShaderNodeNewGeometry")
        mirrored.operation = "REFLECT"
        away = n.tree.nodes.new("ShaderNodeVectorMath")
        away.operation = "SCALE"
        n.put(away.inputs[0], facing.outputs["Incoming"])
        away.inputs["Scale"].default_value = -1.0
        n.put(mirrored.inputs[0], away.outputs[0])
        n.put(mirrored.inputs[1], node.outputs[0])
        height = n.tree.nodes.new("ShaderNodeSeparateXYZ")
        n.put(height.inputs[0], mirrored.outputs[0])
        shine = n.math("POWER", n.fit(n.math("ADD", n.math("MULTIPLY", height.outputs[2], 0.5), 0.6), 0, 1), 7.0)
        shine = n.math("MULTIPLY", n.math("MULTIPLY", shine, n.math("SUBTRACT", 1.0, n.math("MULTIPLY", dry, 0.8))), n.math("MULTIPLY", open_, within(top, bottom)))
        near = n.math("MULTIPLY", n.math("POWER", n.math("SUBTRACT", 1.0, cold), 2.0), n.math("MULTIPLY", open_, life))
        lights = [tinted(n, skin, n.mix((0, 0, 0), (1, 1, 1), n.math("MULTIPLY", open_, own))),
                  n.mix((0, 0, 0), WET[first][5], n.math("MULTIPLY", shine, WET[first][4])), shone_on(n, shown("colour", False), [one * SEAM[first][1] for one in SEAM[first][0]], near)]
        n.set(Emission_Color=tinted(n, tinted(n, lights[0], lights[1], "ADD"), lights[2], "ADD"), Emission_Strength=n.math("ADD", 1.0, 0.0))  # a node, so that it takes the other's place
    return n.material


#: What is forged or plaited: there the light runs over an edge up to `ROUNDED` degrees sharp, so that a cut edge looks filed round and not folded.
FORGED, ROUNDED = ("iron", "worn", "rust", "steel", "rope", "leather", "horn", "oak", "mud", "tyre", "strand", "paint", "bark"), 62


def edges_rounded(mesh, pile, places):
    """Blender's sharp edges are taken back between two faces of iron that meet flatter than `ROUNDED`, and everywhere on round iron."""
    strips = getattr(sys.modules[type(pile).__module__], "STRIPS", {})
    forged = [strips[one] for one in FORGED if one in strips]
    high = np.array([np.mean(spot[:, 1]) for spot in places])
    iron = np.any([(high > low) & (high < up) for low, up in forged], 0) if forged else np.zeros(len(high), bool)
    whole = np.zeros(len(high), bool)
    whole[list(getattr(pile, "round", ()))] = True
    work = bmesh.new()
    work.from_mesh(mesh)
    for edge in work.edges:
        if len(edge.link_faces) == 2:
            one, two = (face.index for face in edge.link_faces)
            if (whole[one] and whole[two]) or (iron[one] and iron[two] and edge.calc_face_angle(0) < np.radians(ROUNDED)):
                edge.smooth = True
    work.to_mesh(mesh)
    work.free()


def built(name, pile, material, sharp=38):
    """A Blender model of one part, its own zero at the point it turns about."""
    corners, faces, places, colours = pile.done()
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(corners.tolist(), [], faces)
    if len(mesh.polygons) != len(faces):
        raise RuntimeError(f"{name}: Blender dropped a face, so its picture places no longer fit")
    mesh.uv_layers.new(name="UVMap").data.foreach_set("uv", np.vstack(places).astype(np.float32).ravel())
    if getattr(pile, "second", None) is not None:
        # HOW FAR FROM ITS FIXED END and the number of its piece, for a material that moves the pieces.
        mesh.uv_layers.new(name="Piece").data.foreach_set("uv", pile.second[np.concatenate([list(f) for f in faces])].astype(np.float32).ravel())
        mesh.uv_layers.active_index = 0
    layer = mesh.color_attributes.new("Color", "BYTE_COLOR", "CORNER")
    # Blender keeps these as sRGB; the numbers are meant as they are.
    layer.data.foreach_set("color_srgb", np.vstack(colours).astype(np.float32).ravel())
    looks = getattr(pile, "looks", ())
    if "cloth" in name and not looks:
        work = bmesh.new()
        work.from_mesh(mesh)
        bmesh.ops.remove_doubles(work, verts=work.verts, dist=0.02)
        work.to_mesh(mesh)
        work.free()
    mesh.shade_smooth()
    if looks:
        mesh.normals_split_custom_set_from_vertices(np.vstack(looks).tolist())
    else:
        mesh.set_sharp_from_angle(angle=np.radians(sharp))
    if "cloth" not in name:
        edges_rounded(mesh, pile, places)
    thing = bpy.data.objects.new(name, mesh)
    thing.data.materials.append(material)
    bpy.context.scene.collection.objects.link(thing)
    if "cloth" not in name and not looks:
        # BIG FACES STAY FLAT and only the narrow ones between them bend the light.
        change = thing.modifiers.new("light", "WEIGHTED_NORMAL")
        change.keep_sharp, change.weight = True, 60
        bpy.context.view_layer.objects.active = thing
        bpy.ops.object.modifier_apply(modifier=change.name)
    return thing


def grey(folder, first, cloth=False):
    """The fine surface without its colours, its metal and its heat: whether a FORM is right is seen on this."""
    n = kit.Nodes("grey")
    if cloth:
        first = SECOND.get(first, ("", first))[1]
    if first in COVERED:
        holes = n.tree.nodes.new("ShaderNodeTexImage")
        holes.image = bpy.data.images.load(str(folder / f"{first}_orm.png"), check_existing=True)
        holes.image.colorspace_settings.name = "Non-Color"
        blue = n.tree.nodes.new("ShaderNodeSeparateColor")
        n.put(blue.inputs[0], holes.outputs[0])
        n.set(Alpha=n.math("GREATER_THAN", blue.outputs[2], 0.5))
    node = n.tree.nodes.new("ShaderNodeTexImage")
    node.image = bpy.data.images.load(str(folder / f"{SAME_PICTURES.get(first, first)}_normal.png"), check_existing=True)
    node.image.colorspace_settings.name = "Non-Color"
    if first == "void_eye":
        node.extension = "EXTEND"
    parted, back, bent = (n.tree.nodes.new(f"ShaderNode{kind}") for kind in ("SeparateColor", "CombineColor", "NormalMap"))
    n.put(parted.inputs[0], node.outputs[0])
    for k, v in enumerate((parted.outputs[0], n.math("SUBTRACT", 1.0, parted.outputs[1]), parted.outputs[2])):
        n.put(back.inputs[k], v)
    n.put(bent.inputs["Color"], back.outputs[0])
    n.set(Base_Color=(0.20, 0.20, 0.20), Roughness=0.5, Metallic=0.0, Normal=bent.outputs[0])
    return n.material


def under(thing, state):
    """The blocks of the game that a thing stands on in this state: its file's `UNDER`, one for all states or a table of them."""
    blocks = getattr(importlib.import_module(THINGS[thing][1]), "UNDER", ())
    return blocks.get(state, ()) if isinstance(blocks, dict) else blocks


def stand(pictures, first, name, parts, life=1.0, place=(0, 0, 0), degrees=0.0, plain=False, under=()):
    """One state of a thing with all its parts where they belong. `plain`: in grey, to judge its form. `under`: blocks of the game that it stands on."""
    whole = bpy.data.objects.new(name, None)
    bpy.context.scene.collection.objects.link(whole)
    wood, cloth = (grey(pictures, first), grey(pictures, first, True)) if plain else (wears(pictures, first, life=life), wears(pictures, first, True, life))
    for part, (pile, at, tilt, *size) in parts.items():
        skin = cloth if SECOND.get(first, ("cloth",))[0] in part else wood
        thing = built(f"{name}_{part}", pile, skin)
        thing.location, thing.rotation_euler, thing.parent = at, np.radians(tilt), whole
        thing.scale = size[0] if size else (1, 1, 1)
    for low, high in under:
        spots = np.array([(x, y, z) for z in (low[2], high[2]) for x, y in ((low[0], low[1]), (high[0], low[1]), (high[0], high[1]), (low[0], high[1]))], float)
        block = kit.new_mesh("block", spots, [(3, 2, 1, 0), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)])
        for face in block.data.polygons:
            face.use_smooth = False
        block.data.materials.append(kit.plain("block", (0.075, 0.072, 0.070), 0.85))
        block.parent = whole
    whole.location, whole.rotation_euler = place, (0, 0, np.radians(degrees))
    return whole


#: The project's stand-in of the player, 180 cm, zero on the floor. It is no file of this repository: where it is missing a grey puppet stands in for it.
PERSON = pathlib.Path("C:/sp1_shots/person/person_stands.blend")


def figure(place):
    """The player's size beside a thing."""
    if PERSON.is_file():
        with bpy.data.libraries.load(str(PERSON), link=False) as (_, want):
            want.collections = ["person"]
        group = want.collections[0]
        bpy.context.scene.collection.children.link(group)
        bpy.context.view_layer.update()
        for thing in group.all_objects:
            thing.matrix_world = Matrix.Translation(place) @ thing.matrix_world
        return
    material = kit.plain("figure", (0.034, 0.034, 0.036), 0.85)
    for a, b, low, high in (((-9, 0, 92), (-11, 0, 7), 9, 6), ((9, 0, 92), (11, 0, 7), 9, 6), ((0, 0, 100), (0, 0, 132), 14, 17), ((-20, 0, 140), (-27, 0, 88), 6.5, 5), ((20, 0, 140), (27, 0, 88), 6.5, 5), ((0, 0, 163), (0, 0, 169), 10, 10.5)):
        a, b = np.array(a, float), np.array(b, float)
        ahead = (b - a) / np.linalg.norm(b - a)
        turn = np.linspace(0, np.pi / 2, 8)
        # BOTH ENDS ARE HALF BALLS.
        rows = [(a - ahead * low * np.cos(t), low * np.sin(t)) for t in turn] + [(b + ahead * high * np.sin(t), high * np.cos(t)) for t in turn]
        one = np.cross(ahead, (0, 1, 0))
        one /= np.linalg.norm(one)
        round_ = np.linspace(0, 2 * np.pi, 28, endpoint=False)
        ring = np.cos(round_)[:, None] * one + np.sin(round_)[:, None] * np.cross(ahead, one)
        corners = np.vstack([at + max(r, 0.01) * ring for at, r in rows])
        faces = [(i * 28 + j, i * 28 + (j + 1) % 28, (i + 1) * 28 + (j + 1) % 28, (i + 1) * 28 + j) for i in range(len(rows) - 1) for j in range(28)]
        part = kit.new_mesh("figure", corners, faces)
        part.data.materials.append(material)
        part.location = place


def alone(pictures, folder, thing, only=()):
    """Each piece of a thing by itself, from 1.5 m: in grey and in its colours. The thing's own file has the table `PIECES`: what makes a piece, which place is looked at, from where."""
    _, module, _, first, *_ = THINGS[thing]
    for name, (make, at, way) in importlib.import_module(module).PIECES.items():
        if only and name not in only:
            continue
        parts = make()
        print("OM2 piece", thing, name, sum(one[0].triangles() for one in parts.values()))
        for plain in (True, False):
            stage(False)
            stand(pictures, first, name, parts, plain=plain)
            spot, seen = Vector(at), Vector(way).normalized()
            kit.lamp(spot + seen * 200 + Vector((-190, -60, 170)), spot, 90, 120, (1.0, 0.93, 0.85)).data.shape = "DISK"
            kit.camera(spot + seen * 150, spot, 50)
            kit.picture(folder / f"{thing}_piece_{name}_{'grey' if plain else 'colour'}.png", (1200, 900))


#: The dungeon as the game lights it: its floor, a wall, its sun, its sky and its camera 8 m away, in metres. It is no file of this repository.
ROOM = pathlib.Path("C:/dl_light/blender_room.blend")
#: So far before the wall's shadow a row stands there, in centimetres.
SUNNY = -150
#: So bright, of 255, is that floor in the sun. A thing is seen on it when its lightest planes are 30 brighter, or its outline is clearly darker.
SUNLIT, BRIGHTER, DARKER = 67, 30, 25


def seen_in(groups, wide, high, step=4):
    """Which group of objects the camera sees at every `step`th pixel, as numbers in rows from the picture's top; -1 is none of them."""
    scene, graph = bpy.context.scene, bpy.context.evaluated_depsgraph_get()
    camera = scene.camera
    corners = [camera.matrix_world @ c for c in camera.data.view_frame(scene=scene)]
    right, low, left = corners[0], corners[1], corners[3]
    of = {one.name: k for k, group in enumerate(groups) for one in group}
    out = np.full((high // step, wide // step), -1)
    for j in range(out.shape[0]):
        for i in range(out.shape[1]):
            spot = left + (right - left) * ((i + 0.5) * step / wide) + (low - right) * ((j + 0.5) * step / high)
            hit, *_, one, _ = scene.ray_cast(graph, camera.location, spot - camera.location)
            if hit:
                out[j, i] = of.get(one.name, -1)
    return out


def in_the_room(pictures, folder, thing, states, plain=False, wide=2560, high=1080):
    """Every state in a row in the game's own light, and how much of each stands out from the sunlit floor."""
    *_, first, apart, degrees = THINGS[thing]
    rows = [[name] for name in states] if len(states) * apart > 1.25 * IN_A_ROW else [list(states)]
    for row in rows:
        bpy.ops.wm.open_mainfile(filepath=str(ROOM))
        for one in [o for o in bpy.data.objects if o.name.startswith("Grey ball")]:
            bpy.data.objects.remove(one)
        groups = []
        for k, name in enumerate(row):
            x = (k - (len(row) - 1) / 2) * apart
            before = set(bpy.data.objects)
            stand(pictures, first, name, *states[name], (x, SUNNY, 0), degrees, plain, under(thing, name))
            groups.append([o for o in bpy.data.objects if o not in before and o.type == "MESH"])
            at = STOOD_ON.get(thing, (x - apart * (0.36 if len(row) > 1 else 0.56), -70, 0))
            figure((at[0], at[1] + SUNNY, at[2]))
            bpy.context.view_layer.update()
            # CENTIMETRES into the room's metres.
            for one in [o for o in bpy.data.objects if o not in before and o.parent is None]:
                one.matrix_world = Matrix.Scale(0.01, 4) @ one.matrix_world
        bpy.context.view_layer.update()
        kit.use_graphics_card(64)
        scene, path = bpy.context.scene, folder / f"{thing}_room{'_grey' if plain else ''}{'_' + row[0] if len(rows) > 1 else ''}.png"
        scene.render.resolution_x, scene.render.resolution_y, scene.render.resolution_percentage = wide, high, 100
        scene.render.image_settings.file_format, scene.render.filepath = "PNG", str(path)
        bpy.ops.render.render(write_still=True)
        picture = bpy.data.images.load(str(path))
        picture.colorspace_settings.name = "Non-Color"
        shown = np.array(picture.pixels[:]).reshape(high, wide, -1)[::-1, :, :3] @ (0.299, 0.587, 0.114) * 255
        which = seen_in(groups, wide, high)
        for k, name in enumerate(row):
            light = shown[2::4, 2::4][: which.shape[0], : which.shape[1]][which == k]
            if len(light):
                print(f"OM2 seen {thing} {name}: half of it below {np.median(light):.0f}, its lightest twentieth above {np.percentile(light, 95):.0f}; "
                      f"{np.mean(light >= SUNLIT + BRIGHTER):.0%} brighter and {np.mean(light <= SUNLIT - DARKER):.0%} darker than the floor in the sun")


def look(pictures, folder, thing, how=("near", "game"), only=()):
    """From the game's camera on a dark and on a light floor with every state side by side, each state once from near, once in grey, and what it is made of from 1.5 m."""
    _, module, _, first, apart, degrees = THINGS[thing]
    if "paint" in how:
        importlib.import_module(module).main(pictures)
    states = states_of(thing, only)
    if not states:
        raise SystemExit(f"{thing} has no state named {only}")
    for plain in (False, True):
        if ("room_grey" if plain else "room") in how:
            in_the_room(pictures, folder, thing, states, plain)
    # A THING too wide for a row of all its states before the camera stands there state by state.
    one_each = len(states) * apart > IN_A_ROW
    if "game" in how and not only:
        # WHERE EACH STATE STANDS in the row, for `object_sheet.py`.
        (folder / f"{thing}_game.json").write_text(json.dumps([list(states), 0 if one_each else apart]), encoding="utf-8")
    views = [("game", floor, 800, False) for floor in ("dark", "light") if "game" in how]
    views += [(way, "dark", 500 if "five" in way else 800, "grey" in way) for way in ("game_grey", "five", "five_grey") if way in how]
    for way, floor, far, plain in views:
        for row in [[name] for name in states] if one_each or far < 800 else [list(states)]:
            stage(floor == "light")
            for k, name in enumerate(row):
                x = (k - (len(row) - 1) / 2) * apart
                stand(pictures, first, name, *states[name], (x, 0, 0), degrees, plain, under(thing, name))
                figure(STOOD_ON.get(thing, (x - apart * (0.36 if len(row) > 1 else 0.56), -70, 0)))
                # LAMPS ALONG THE ROW, so that the outer states are lit as the middle one is.
                kit.lamp((x - 200, -260, 620), (x, 0, 40), 90, 230, (1.0, 0.95, 0.9)).data.shape = "DISK"
            kit.game_camera(far, (0, 0, 60))
            kit.picture(folder / f"{thing}_{way}_{floor}{'_' + row[0] if len(row) == 1 else ''}.png", (2560, 1440), (0.02, 0.16, 0.98, 0.94 if len(row) == 1 else 0.84))
    for name, (parts, life) in states.items() if "close" in how else ():
        # WHAT IT IS MADE OF, from 1.5 m: in its colours and in grey.
        for k, (at, way) in enumerate(CLOSE.get(thing, {}).get(name, ())):
            for plain in (False, True):
                stage(False)
                whole = stand(pictures, first, name, parts, life, degrees=degrees, plain=plain, under=under(thing, name))
                bpy.context.view_layer.update()
                spot, seen = whole.matrix_world @ Vector(at), (whole.matrix_world.to_3x3() @ Vector(way)).normalized()
                kit.lamp(spot + seen * 260 + Vector((-160, 0, 160)), spot, 90, 90, (1.0, 0.93, 0.85)).data.shape = "DISK"
                kit.camera(spot + seen * 150, spot, 50)
                kit.picture(folder / f"{thing}_{'grey' if plain else 'close'}{k}_{name}.png", (1200, 900))
    for name, plain in [(name, plain) for name in states for plain in (False, True) if ("grey" if plain else "near") in how]:
        parts, life = states[name]
        stage(False)
        stand(pictures, first, name, parts, life, degrees=degrees, plain=plain, under=under(thing, name))
        figure(STOOD_ON.get(thing, (-190, 30, 0)))
        kit.lamp((-380, -420, 520), (0, 0, 60), 160, 700, (1.0, 0.93, 0.85)).data.shape = "DISK"
        far = max(250.0, *np.ptp(np.vstack([np.vstack(p.corners) + at for p, at, *_ in parts.values()]), axis=0))
        high = max((np.vstack(p.corners) + at)[:, 2].max() for p, at, *_ in parts.values())
        far = max(far, 1.75 * high)
        middle = max(50.0, 0.42 * high)
        kit.camera((-0.75 * far, -1.15 * far, 0.95 * far), (0, 0, middle), 50 if middle == 50 else 42)
        kit.picture(folder / f"{thing}_{'grey' if plain else 'near'}_{name}.png", (1600, 1150))


def export(pictures, folder, things):
    """One file for each part of each state, its own zero at the file's zero. Where the parts belong in each state goes into `PLACES`, which the game's tables are held against."""
    for thing in things or THINGS:
        name, _, _, first, *_ = THINGS[thing]
        done, places = {}, {}
        for state, (parts, life) in states_of(thing, WRITTEN.get(thing, ())).items():
            if sum(one[0].triangles() for one in parts.values()) > MORE.get(thing, MOST):
                raise SystemExit(f"{thing} {state} has more than {MORE.get(thing, MOST)} triangles: nothing of it is written")
            places[state] = {"life": life, "parts": {part: {"at": np.round(at, 1).tolist(), "turned": np.round(tilt, 1).tolist(), "size": list(size[0]) if size else [1, 1, 1], "triangles": pile.triangles()} for part, (pile, at, tilt, *size) in parts.items()}}
            for part, (pile, *_) in parts.items():
                corners, _, _, colours = pile.done()
                made = np.vstack((np.asarray(corners, float).reshape(-1, 1), np.vstack(colours).reshape(-1, 1)))
                if part in done:
                    # THE SAME NAME IS THE SAME FILE: another model under it would be lost without a word.
                    if done[part].shape != made.shape or not np.allclose(done[part], made):
                        raise SystemExit(f"{thing} {state}: {part} is another model than in the state before, and needs a name of its own")
                    continue
                done[part] = made
                kit.fresh_scene()
                # ITS MATERIAL SLOT is named after the pictures it wears.
                word, second = SECOND.get(first, ("cloth", f"{first}_cloth"))
                one = built(f"{name}_{part}", pile, kit.plain(second if word in part else first, (0.1, 0.1, 0.1)))
                # UNREAL DROPS A CORNER THAT NO FACE USES, and its import refuses a model that came in smaller than its file.
                if loose := len(one.data.vertices) - len({k for face in one.data.polygons for k in face.vertices}):
                    raise SystemExit(f"{one.name}: {loose} of its corners belong to no face")
                one.select_set(True)
                bpy.ops.export_scene.fbx(filepath=str(folder / f"{one.name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False,
                                         mesh_smooth_type="FACE", colors_type="LINEAR", apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE")
        known = json.loads(PLACES.read_text(encoding="utf-8")) if PLACES.is_file() else {}
        known[f"{name}_{thing}" if name in ("Death",) else name] = places
        PLACES.write_text(json.dumps(dict(sorted(known.items())), indent=1) + "\n", encoding="utf-8", newline="\n")
        print("OM2 written", name, len(done), "files", flush=True)


def main():
    what, pictures, folder, *names = sys.argv[sys.argv.index("--") + 1 :]
    pictures, folder = pathlib.Path(pictures).resolve(), pathlib.Path(folder).resolve()
    folder.mkdir(parents=True, exist_ok=True)
    if what == "export":
        export(pictures, folder, names)
    else:
        kinds = ("near", "game", "room", "room_grey", "game_grey", "five", "five_grey", "grey", "close", "alone")
        how = [n for n in names if n in kinds] or ("near", "game")
        for thing in [n for n in names if n in THINGS]:
            only = [n for n in names if n not in (*kinds, *THINGS)]
            if "alone" in how:
                alone(pictures, folder, thing, only)
            if set(how) - {"alone"}:
                look(pictures, folder, thing, how, only)


if __name__ == "__main__":
    main()
