"""The things that dungeon modifiers put into the world, in Blender: a look at them, and the files for the game.

    blender --background --factory-startup -t 4 --python object_models.py -- look <pictures> <folder> <thing> ... [near|game|grey|close] [<state> ...]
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
import skill_models  # noqa: E402
from mathutils import Vector  # noqa: E402

bpy = kit.bpy

#: A thing: the name its files begin with, the file here that makes it and the name of its states there, the pictures it wears,
#: how far apart its states stand in the picture from the game's camera, and how they are turned there.
#: Each state is what makes its parts and how much LIFE it shows, 0 to 1. A part with the same name in two states is the same model.
THINGS = {
    "wagon": ("War_SupplyWagon", "wagon_shapes", "STATES", "war_things", 390, -68),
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
    "anchor": ("Demonic_SoulAnchor", "psyker_shapes", "ANCHOR", "demon", 390, -80),
    "conduit": ("Demonic_PsychicConduit", "psyker_shapes", "CONDUIT", "demon", 390, -80),
    "pillar": ("Demonic_StonePillar", "psyker_shapes", "PILLAR", "demon", 340, -80),
}


#: What is looked at from 1.5 m: in which state, which place, and from which side.
CLOSE = {
    "anchor": {"whole": (((-2, 0, 190), (1, 0.3, 0.7)), ((60, 8, 130), (0.8, -0.8, 0.8)))},
    "beacon": {"lit": (((3, -2, 222), (1, 0.4, 0.9)), ((55, 14, 10), (1, 0.6, 0.9)))},
    "gates": {"full": (((8, 58, 28), (0.9, 0.2, 1)), ((-120, 10, 30), (0.8, 0.6, 1)))},
    "seal": {"four": (((95, 95, 24), (0.9, 0.5, 0.9)), ((30, 60, 24), (0.7, 0.2, 1)))},
    "abyss": {"wide": (((40, 130, 150), (1, -0.6, 0.5)),)},
}

#: What a thing may have in one state, all its parts together (the order of 2026-12-23).
MOST = 6000

#: So many centimetres of the floor the game's camera sees from side to side, 8 m away.
IN_A_ROW = 1580


def states_of(thing, only=()):
    _, module, table, *_ = THINGS[thing]
    made = {}
    for name, (make, life) in getattr(importlib.import_module(module), table).items():
        if not only or name in only:
            made[name] = (make(), life)
            each = {part: one[0].triangles() for part, one in made[name][0].items()}
            print("OM2 made", thing, name, sum(each.values()), each)
    return made


def wears(folder, first, both_sides=False, life=1.0):
    """The preview's material. In Unreal it is made anew from the same three pictures and the same corner colours.

    `<first>_colour`, `<first>_normal` (Unreal's way round) and `<first>_orm`: open, rough, metal. The corner colour: red sway, green a worn edge,
    blue the part's own shade. Where alpha is below 1 the third picture's blue is heat instead of metal, and it glows by 1 minus alpha, times `life`:
    the one number that the game sets for each thing."""
    n = kit.Nodes(first + ("_cloth" if both_sides else ""))

    def shown(name, plain):
        node = n.tree.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(folder / f"{first}_{name}.png"), check_existing=True)
        node.image.colorspace_settings.name = "Non-Color" if plain else "sRGB"
        return node.outputs[0]

    def split(socket):
        node = n.tree.nodes.new("ShaderNodeSeparateColor")
        n.put(node.inputs[0], socket)
        return node.outputs

    corner = n.tree.nodes.new("ShaderNodeVertexColor")
    corner.layer_name = "Color"
    _, worn, shade = split(corner.outputs[0])[:3]
    _, rough, metal = split(shown("orm", True))[:3]
    cold = corner.outputs["Alpha"]
    heat, metal = n.math("MULTIPLY", n.math("MULTIPLY", metal, n.math("SUBTRACT", 1.0, cold)), life), n.math("MULTIPLY", metal, cold)
    lit = n.mix((0.62, 0.62, 0.64), (1.22, 1.18, 1.12), shade) if first.startswith("war") else n.mix((0.22, 0.22, 0.23), (1.35, 1.30, 1.26), shade)
    multiply = n.tree.nodes.new("ShaderNodeMix")
    multiply.data_type, multiply.blend_type = "RGBA", "MULTIPLY"
    for k, v in ((0, 1.0), (6, shown("colour", False)), (7, lit)):
        n.put(multiply.inputs[k], v)
    wear = n.math("MULTIPLY", worn, n.fit(n.noise(5, 4), 0.42, 0.62))
    bright = n.mix((0.165, 0.128, 0.092) if first.startswith("war") else (0.085, 0.078, 0.074), (0.27, 0.265, 0.26), metal)
    n.set(Base_Color=n.mix(multiply.outputs[2], bright, n.math("MULTIPLY", wear, 0.62)), Metallic=metal,
          Roughness=n.math("SUBTRACT", rough, n.math("MULTIPLY", wear, n.math("MULTIPLY", metal, 0.16))),
          Emission_Color=n.mix((0.55, 0.018, 0.002), (1.0, 0.26, 0.040), heat), Emission_Strength=n.math("MULTIPLY", n.math("POWER", heat, 1.3), 3.0))
    turned = split(shown("normal", True))
    back = n.tree.nodes.new("ShaderNodeCombineColor")
    for k, v in enumerate((turned[0], n.math("SUBTRACT", 1.0, turned[1]), turned[2])):
        n.put(back.inputs[k], v)
    node = n.tree.nodes.new("ShaderNodeNormalMap")
    n.put(node.inputs["Color"], back.outputs[0])
    n.set(Normal=node.outputs[0])
    return n.material


#: What is forged or plaited: there the light runs over an edge up to `ROUNDED` degrees sharp, so that a cut edge looks filed round and not folded.
FORGED, ROUNDED = ("iron", "worn", "rust", "steel", "rope", "leather", "horn"), 62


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
    layer = mesh.color_attributes.new("Color", "BYTE_COLOR", "CORNER")
    # Blender keeps these as sRGB; the numbers are meant as they are.
    layer.data.foreach_set("color_srgb", np.vstack(colours).astype(np.float32).ravel())
    if "cloth" in name:
        work = bmesh.new()
        work.from_mesh(mesh)
        bmesh.ops.remove_doubles(work, verts=work.verts, dist=0.02)
        work.to_mesh(mesh)
        work.free()
    mesh.shade_smooth()
    mesh.set_sharp_from_angle(angle=np.radians(sharp))
    if "cloth" not in name:
        edges_rounded(mesh, pile, places)
    thing = bpy.data.objects.new(name, mesh)
    thing.data.materials.append(material)
    bpy.context.scene.collection.objects.link(thing)
    if "cloth" not in name:
        # BIG FACES STAY FLAT and only the narrow ones between them bend the light.
        change = thing.modifiers.new("light", "WEIGHTED_NORMAL")
        change.keep_sharp, change.weight = True, 60
        bpy.context.view_layer.objects.active = thing
        bpy.ops.object.modifier_apply(modifier=change.name)
    return thing


def grey(folder, first):
    """The fine surface without its colours, its metal and its heat: whether a FORM is right is seen on this."""
    n = kit.Nodes("grey")
    node = n.tree.nodes.new("ShaderNodeTexImage")
    node.image = bpy.data.images.load(str(folder / f"{first}_normal.png"), check_existing=True)
    node.image.colorspace_settings.name = "Non-Color"
    parted, back, bent = (n.tree.nodes.new(f"ShaderNode{kind}") for kind in ("SeparateColor", "CombineColor", "NormalMap"))
    n.put(parted.inputs[0], node.outputs[0])
    for k, v in enumerate((parted.outputs[0], n.math("SUBTRACT", 1.0, parted.outputs[1]), parted.outputs[2])):
        n.put(back.inputs[k], v)
    n.put(bent.inputs["Color"], back.outputs[0])
    n.set(Base_Color=(0.20, 0.20, 0.20), Roughness=0.5, Metallic=0.0, Normal=bent.outputs[0])
    return n.material


def stand(pictures, first, name, parts, life=1.0, place=(0, 0, 0), degrees=0.0, plain=False):
    """One state of a thing with all its parts where they belong. `plain`: in grey, to judge its form."""
    whole = bpy.data.objects.new(name, None)
    bpy.context.scene.collection.objects.link(whole)
    wood, cloth = (grey(pictures, first),) * 2 if plain else (wears(pictures, first, life=life), wears(pictures, first, True, life))
    for part, (pile, at, tilt, *size) in parts.items():
        thing = built(f"{name}_{part}", pile, cloth if "cloth" in part else wood)
        thing.location, thing.rotation_euler, thing.parent = at, np.radians(tilt), whole
        thing.scale = size[0] if size else (1, 1, 1)
    whole.location, whole.rotation_euler = place, (0, 0, np.radians(degrees))
    return whole


def look(pictures, folder, thing, how=("near", "game"), only=()):
    """From the game's camera on a dark and on a light floor with every state side by side, each state once from near, once in grey, and what it is made of from 1.5 m."""
    *_, first, apart, degrees = THINGS[thing]
    states = states_of(thing, only)
    # A THING too wide for a row of all its states before the camera stands there state by state.
    alone = len(states) * apart > IN_A_ROW
    if "game" in how and not only:
        # WHERE EACH STATE STANDS in the row, for `object_sheet.py`.
        (folder / f"{thing}_game.json").write_text(json.dumps([list(states), 0 if alone else apart]), encoding="utf-8")
    for floor in ("dark", "light") if "game" in how else ():
        for row in [[name] for name in states] if alone else [list(states)]:
            skill_models.stage(floor == "light")
            for k, name in enumerate(row):
                x = (k - (len(row) - 1) / 2) * apart
                stand(pictures, first, name, *states[name], (x, 0, 0), degrees)
                kit.person(place=(x - apart * (0.56 if alone else 0.36), -70, 0))
                # LAMPS ALONG THE ROW, so that the outer states are lit as the middle one is.
                kit.lamp((x - 200, -260, 620), (x, 0, 40), 90, 230, (1.0, 0.95, 0.9)).data.shape = "DISK"
            kit.game_camera(800, (0, 0, 60))
            kit.picture(folder / f"{thing}_game_{floor}{'_' + row[0] if alone else ''}.png", (2560, 1440), (0.02, 0.16, 0.98, 0.94 if alone else 0.84))
    for name, (parts, life) in states.items() if "close" in how else ():
        # WHAT IT IS MADE OF, from 1.5 m: in its colours and in grey.
        for k, (at, way) in enumerate(CLOSE.get(thing, {}).get(name, ())):
            for plain in (False, True):
                skill_models.stage(False)
                whole = stand(pictures, first, name, parts, life, degrees=degrees, plain=plain)
                bpy.context.view_layer.update()
                spot, seen = whole.matrix_world @ Vector(at), (whole.matrix_world.to_3x3() @ Vector(way)).normalized()
                kit.lamp(spot + seen * 260 + Vector((-160, 0, 160)), spot, 90, 90, (1.0, 0.93, 0.85)).data.shape = "DISK"
                kit.camera(spot + seen * 150, spot, 50)
                kit.picture(folder / f"{thing}_{'grey' if plain else 'close'}{k}_{name}.png", (1200, 900))
    for name, plain in [(name, plain) for name in states for plain in (False, True) if ("grey" if plain else "near") in how]:
        parts, life = states[name]
        skill_models.stage(False)
        stand(pictures, first, name, parts, life, degrees=degrees, plain=plain)
        kit.person(place=(-190, 30, 0))
        kit.lamp((-380, -420, 520), (0, 0, 60), 160, 700, (1.0, 0.93, 0.85)).data.shape = "DISK"
        far = max(250.0, *np.ptp(np.vstack([np.vstack(p.corners) + at for p, at, *_ in parts.values()]), axis=0))
        high = max((np.vstack(p.corners) + at)[:, 2].max() for p, at, *_ in parts.values())
        far = max(far, 1.75 * high)
        middle = max(50.0, 0.42 * high)
        kit.camera((-0.75 * far, -1.15 * far, 0.95 * far), (0, 0, middle), 50 if middle == 50 else 42)
        kit.picture(folder / f"{thing}_{'grey' if plain else 'near'}_{name}.png", (1600, 1150))


def export(pictures, folder, things):
    """One file for each part of each state, its own zero at the file's zero; the places of the parts are printed and stand in the thing's own file."""
    for thing in things or THINGS:
        name, _, _, first, *_ = THINGS[thing]
        done = set()
        for state, (parts, life) in states_of(thing).items():
            if sum(one[0].triangles() for one in parts.values()) > MOST:
                raise SystemExit(f"{thing} {state} has more than {MOST} triangles: nothing of it is written")
            for part, (pile, at, tilt, *size) in parts.items():
                print("OM2 place", state, "life", life, f"{name}_{part}", np.round(at, 1).tolist(), "turned", np.round(tilt, 1).tolist(), *(("size", size[0]) if size else ()))
                if part in done:
                    continue
                done.add(part)
                kit.fresh_scene()
                one = built(f"{name}_{part}", pile, kit.plain(first + ("_cloth" if "cloth" in part else ""), (0.1, 0.1, 0.1)))
                one.select_set(True)
                bpy.ops.export_scene.fbx(filepath=str(folder / f"{one.name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False,
                                         mesh_smooth_type="FACE", colors_type="LINEAR", apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE")


def main():
    what, pictures, folder, *names = sys.argv[sys.argv.index("--") + 1 :]
    pictures, folder = pathlib.Path(pictures).resolve(), pathlib.Path(folder).resolve()
    folder.mkdir(parents=True, exist_ok=True)
    if what == "export":
        export(pictures, folder, names)
    else:
        how = [n for n in names if n in ("near", "game", "grey", "close")] or ("near", "game")
        for thing in [n for n in names if n in THINGS]:
            look(pictures, folder, thing, how, [n for n in names if n not in ("near", "game", "grey", "close", *THINGS)])


if __name__ == "__main__":
    main()
