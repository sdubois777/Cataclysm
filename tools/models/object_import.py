"""Brings the things of `object_models.py` into the game's files, with their pictures and materials. Run inside the Unreal editor:

    set CATACLYSM_MODEL_FOLDER to a folder with the .fbx files and the pictures (<set>_colour.png, <set>_normal.png, <set>_orm.png)
    python tools/run_editor_python.py --allow-rendering tools/models/object_import.py

`--allow-rendering` is required: without a renderer Unreal 5.9 compiles no material here. Every thing whose files lie in the folder comes in,
into the names that `CataclysmPlacedThingRows.cpp` and `CataclysmSupplyWagonLook.cpp` ask for: `/Game/Models/<Cataclysm>Things/SM_<file>`.

IT NEVER WRITES OVER A MODEL. Over one that exists Unreal 5.9 can take its newer importer, which drops the settings below; `run_editor_python.py`
switches that off (`OLDER_FBX_IMPORTER`), and `model` refuses what the newer one made. When a model is there already, nothing is made and the message names it: MOVE ITS .uasset AWAY FIRST, and those of the pictures and materials too if they are to change.
Pictures and materials that exist are used as they are, so a further thing comes in alone. Nothing here comes from an art pack.

THE CORNERS' COLOUR, as `object_models.wears` shows it in Blender: red, how far cloth swings, and on Demonic stone how much old blood is on it;
green, a worn edge, and on fresh blood how wet it is; blue, how light the piece is beside its neighbours; alpha 1 where the third picture's blue is
metal and less where it is heat. The third picture: red, how open to the light; green, how rough; blue, metal or heat.

LIFE, 0 to 1, is how much of the heat glows. The game sets it for each thing as custom primitive data (`UCataclysmPlacedThingLook::LifeParameter`).
"""

from __future__ import annotations

import os
import pathlib
import sys

import unreal

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)]
import import_machines as shared  # noqa: E402

#: By the first word of a file: its pictures and material, and those of the parts whose name holds the word given first.
SETS = {
    "Demonic": ("demon", "head", "rift"),
    "War": ("wagon", "cloth", "wagon_cloth"),
    "Death": ("death_things", None, None),
    "Void": ("void_things", "eye", "void_eye"),
}
#: Things with pictures of their own, by how their files begin.
OWN = {"War_Relic": ("war_things", "cloth", "war_flags"), "War_WarBanner": ("war_things", "cloth", "war_flags"), "Void_Portal": ("void_arch", "eye", "void_eye")}
#: The material of each set of pictures.
MATERIALS = {"war_things": "M_War_Relics", "war_flags": "M_War_Flags", "demon": "M_Demonic_Things", "rift": "M_Demonic_Heads", "wagon": "M_War_Things",
             "wagon_cloth": "M_War_ThingsCloth", "death_things": "M_Death_Placed", "void_things": "M_Void_Things", "void_arch": "M_Void_Arch", "void_eye": "M_Void_Eye"}
#: What a set's light looks like where it is weakest and strongest, by how its name begins: Death's is pale, cold and a little green, the Void's nearly
#: white. `object_models.py` has the same. Every other's is embers.
COLD, PALE, EMBERS = ((0.075, 0.150, 0.100), (0.560, 0.760, 0.610)), ((0.78, 0.86, 1.0), (0.78, 0.86, 1.0)), ((0.55, 0.018, 0.002), (1.0, 0.26, 0.040))
LIGHTS = {"death": COLD, "void": PALE}
#: As `UCataclysmPlacedThingLook` names it and where it stands in the custom primitive data.
LIFE_PARAMETER, LIFE_INDEX = "Life", 0
#: How bright full heat is, how much of that comes and goes, and in how many seconds.
GLOW, SWELL, SWELL_SECONDS = 3.0, 0.14, 4.5
#: The eye is what one should see first of the portal.
GLOWS = {"void_eye": 9.0}
#: A set that wears another's pictures in a material of its own, and what is changed there by the part of the picture: from, to, counted from the picture's
#: top; how many times lighter in red, green and blue; how much of its own colour it gives off. THE PORTAL'S FRONT is always in the shade, because the sun
#: stands behind it: it measured 13 of 255 in the game beside a floor of 75. So its stone and its teeth are lighter. ITS SKIN IS THE VOIDLING'S, black and
#: wet, with nothing of red: as light as the stone it looked like plaster. The black of the tear stays, and the crack of Grasping Tentacles wears the same
#: pictures as they are.
SAME_PICTURES = {"void_arch": "void_things"}
LIGHTER = {"void_arch": ((0.08, 0.20, (1.8, 1.8, 1.8), 0.25), (0.28, 0.62, (0.48, 0.54, 0.68), 0.0), (0.62, 1.0, (1.8, 1.8, 1.8), 0.22))}
#: What is wet: from, to; how rough where it is wettest and where it is driest; how strong the light on the upper side of its folds is, and its colour.
#: The front stands in the shade, where the engine finds hardly any light for them to mirror.
WET = {"void_arch": (0.28, 0.62, 0.24, 0.38, 0.13, (0.46, 0.50, 0.60))}
#: The light out of the portal's tear: its colour and how strong. A corner's alpha says how near the tear's edge is, 1 far from it, and `Life` how much is lit.
SEAM = {"void_arch": ((0.40, 0.20, 0.85), 2.4)}
#: How much of a set's colour is taken out. War's cloth is blue-grey, and in the game it was blue.
FADED = {"war_flags": 0.5}
#: Fresh blood lies FLAT, and the game's camera looks at it where it mirrors the sun: as smooth as water it was light brown there, and
#: white where it was wettest. So it is rougher than its picture by the first, wet blood smoother by the second; the third is how much of
#: the light it takes in and the fourth how much of that the wettest gives back. `object_models.py` has the same four.
BLOOD_ROUGHER, WET_SMOOTHER, BLOOD_TAKES, WET_GIVES_BACK = 0.13, 0.02, 0.46, 0.03
#: How far a torn rag's free end swings, in cm.
CLOTH_SWINGS_CM = 5.0
#: How many of its triangles a model keeps at each level. The engine sets the distances so that no change is seen.
LEVELS = (1.0, 0.5, 0.2)
#: A thing of very many triangles loses more of them at its second level.
LEVELS_OF = {"SoulAnchor": (1.0, 0.4, 0.2)}
#: Clouds that repeat, with their middle and how far they reach to both sides, and how many cm of a thing they cover.
CLOUDS, CLOUDS_MIDDLE, CLOUDS_REACH, CLOUDS_CM = "/Game/Effects/Textures/T_FX_Noise", 0.64, 0.34, 34.0

assets = unreal.EditorAssetLibrary


def say(text):
    unreal.log(f"PLACED THINGS: {text}")


def place_of(stem):
    return f"/Game/Models/{stem.split('_')[0]}Things"


def set_of(stem):
    """Which pictures a file wears."""
    cataclysm, _, part = stem.split("_", 2)
    plain, word, other = next((own for begins, own in OWN.items() if stem.startswith(begins)), None) or SETS[cataclysm]
    return other if word and word in part else plain


def pictures(folder, first, place):
    """The three pictures of a set. Those that are in the game already are used as they are."""
    made, first = {}, SAME_PICTURES.get(first, first)
    for name in ("colour", "normal", "orm"):
        title = f"T_{MATERIALS[first].removeprefix('M_')}_{name}"
        if assets.does_asset_exist(f"{place}/{title}"):
            made[name] = assets.load_asset(f"{place}/{title}")
            continue
        one = shared.bring(folder / f"{first}_{name}.png", place, title)
        one.set_editor_property("srgb", name == "colour")
        kind = {"normal": unreal.TextureCompressionSettings.TC_NORMALMAP, "orm": unreal.TextureCompressionSettings.TC_MASKS}
        one.set_editor_property("compression_settings", kind.get(name, unreal.TextureCompressionSettings.TC_DEFAULT))
        assets.save_loaded_asset(one)
        made[name] = one
    return made


class Material(shared.Material):
    def less(self, one, pin=""):
        rest = self.node("OneMinus")
        self.link(one, pin, rest, "")
        return rest

    def held(self, one):
        """Never below 0 nor above 1."""
        kept = self.node("Saturate")
        self.link(one, "", kept, "")
        return kept

    def share(self, one, low, high):
        """0 where it is `low`, 1 where it is `high`, evenly between."""
        return self.held(self.two("Divide", self.two("Subtract", one, self.number(low)), self.number(high - low)))

    def times(self, one, value, pin=""):
        return self.two("Multiply", one, self.number(value), pin)

    def clouds(self):
        """Uneven patches that lie on the thing itself, from 0 to 1 and mostly about a half."""
        there = self.node("TransformPosition", transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                          transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
        self.link(self.node("WorldPosition"), "", there, "")
        # SEEN ASLANT, so that no upright or level side is drawn out into stripes.
        flat, up = self.node("ComponentMask", r=True, g=True, b=False, a=False), self.node("ComponentMask", r=False, g=False, b=True, a=False)
        self.link(there, "", flat, "")
        self.link(there, "", up, "")
        aslant = self.two("Multiply", up, self.node("Constant2Vector", r=0.43, g=0.61))
        picture = self.node("TextureSample", texture=assets.load_asset(CLOUDS), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        self.link(self.two("Divide", self.two("Add", flat, aslant), self.number(CLOUDS_CM)), "", picture, "UVs")
        return self.share(self.times(picture, 1.0, "R"), CLOUDS_MIDDLE - CLOUDS_REACH, CLOUDS_MIDDLE + CLOUDS_REACH)


def material(first, place, made):
    """As `object_models.wears` shows it. `blood`: this set has old and fresh blood on it."""
    war, cloth, blood = first.startswith("wagon") or first == "war_flags", first.endswith(("_cloth", "_flags")), first == "demon"
    m = Material(place, MATERIALS[first])
    corner, rest, patches = m.node("VertexColor"), m.picture(made["orm"], "MASKS"), m.clouds()
    colour = m.picture(made["colour"], "COLOR")
    # THE THIRD PICTURE'S BLUE is metal where the corner's alpha is 1 and heat where it is less.
    metal, heat = m.two("Multiply", rest, corner, "B", "A"), m.two("Multiply", rest, m.less(corner, "A"), "B")
    piece = m.between(m.colour(*((0.62, 0.62, 0.64) if war else (0.22, 0.22, 0.23))), m.colour(*((1.22, 1.18, 1.12) if war else (1.35, 1.30, 1.26))), corner, "B")
    skin = m.two("Multiply", colour, piece, "RGB")
    rough, worn, wet, fresh = m.times(rest, 1.0, "G"), m.times(corner, 1.0, "G"), None, None
    if blood:
        # FRESH BLOOD is far redder than green in the picture. Wet, it is smoother and not worn.
        fresh = m.share(m.two("Subtract", colour, m.times(colour, 4.0, "G"), "R"), 0.002, 0.010)
        wet = m.two("Multiply", worn, fresh)
        rough = m.two("Subtract", m.two("Add", rough, m.times(fresh, BLOOD_ROUGHER)), m.times(wet, WET_SMOOTHER))
        worn = m.two("Multiply", worn, m.less(fresh))
    # WORN EDGES RUBBED BRIGHT, in patches.
    worn = m.two("Multiply", worn, m.share(patches, 0.42, 0.62))
    bright = m.between(m.colour(*((0.165, 0.128, 0.092) if war else (0.085, 0.078, 0.074))), m.colour(0.27, 0.265, 0.26), metal)
    skin = m.between(skin, bright, m.times(worn, 0.62))
    rough = m.two("Subtract", rough, m.times(m.two("Multiply", worn, metal), 0.16))
    # AFTER THE WORN EDGES, so that these stay lighter than what is beside them.
    if first in LIGHTER:
        down = m.node("ComponentMask", r=False, g=True, b=False, a=False)
        m.link(m.node("TextureCoordinate"), "", down, "")
        times, own = m.colour(1.0, 1.0, 1.0), m.number(0.0)

        def within(top, bottom):
            return m.two("Multiply", m.share(down, top - 0.001, top + 0.001), m.less(m.share(down, bottom - 0.001, bottom + 0.001)) if bottom < 1 else m.number(1.0))

        for top, bottom, more, gives in LIGHTER[first]:
            inside = within(top, bottom)
            times, own = m.two("Add", times, m.two("Multiply", m.colour(*(one - 1.0 for one in more)), inside)), m.two("Add", own, m.times(inside, gives))
        skin = m.two("Multiply", skin, times)
    if first in WET:
        top, bottom, wettest, driest, *_ = WET[first]
        dry = m.share(m.times(rest, 1.0, "G"), 0.50, 0.74)
        rough = m.between(rough, m.between(m.number(wettest), m.number(driest), dry), within(top, bottom))
    if first in FADED:
        paler = m.node("Desaturation")
        m.link(skin, "", paler, "")
        m.link(m.number(FADED[first]), "", paler, "Fraction")
        skin = paler
    if blood:
        # OLD BLOOD has dried into the stone: its edge is uneven, and it is as dull as the stone.
        dried = m.times(m.share(m.two("Add", m.times(corner, 1.0, "R"), m.times(m.two("Subtract", patches, m.number(0.5)), 0.6)), 0.30, 0.62), 0.90)
        skin = m.between(skin, m.colour(0.0135, 0.0040, 0.0032), dried)
        rough = m.between(rough, m.number(0.90), dried)
        # BLOOD TAKES THE LIGHT IN, and wet blood reflects a little of it.
        takes = m.two("Subtract", m.two("Max", dried, fresh), m.times(wet, WET_GIVES_BACK))
        m.end(m.two("Subtract", m.number(0.5), m.times(takes, BLOOD_TAKES)), "", "SPECULAR")
    m.end(skin, "", "BASE_COLOR")
    m.end(metal, "", "METALLIC")
    m.end(rough, "", "ROUGHNESS")
    m.end(rest, "R", "AMBIENT_OCCLUSION")
    m.end(m.picture(made["normal"], "NORMAL"), "RGB", "NORMAL")
    # WHAT GLOWS, as far as the thing lives, and slowly more and less.
    life = m.node("ScalarParameter", parameter_name=LIFE_PARAMETER, default_value=1.0, use_custom_primitive_data=True, primitive_data_index=LIFE_INDEX)
    heat = m.two("Multiply", heat, life)
    breath = m.node("Sine", period=SWELL_SECONDS)
    m.link(m.node("Time"), "", breath, "")
    strength = m.node("Power", const_exponent=1.3)
    m.link(heat, "", strength, "Base")
    glow = m.two("Multiply", m.node("ScalarParameter", parameter_name="Glow", default_value=GLOWS.get(first, GLOW)),
                 m.two("Add", m.number(1.0), m.two("Multiply", breath, m.node("ScalarParameter", parameter_name="Swell", default_value=SWELL))))
    weak, strong = LIGHTS.get(first.split("_")[0], EMBERS)
    burning = m.between(m.colour(*weak), m.colour(*strong), heat)
    shines = m.two("Multiply", burning, m.two("Multiply", strength, glow))
    if first in LIGHTER:
        # LESS IN ITS HOLLOWS, as the light of the sky is.
        shines = m.two("Add", shines, m.two("Multiply", skin, m.two("Multiply", rest, own, "R")))
    if first in WET:
        # HOW FAR UP what is mirrored lies: at the front only the upper side of a fold mirrors the sky. The dry streaks shine less.
        top, bottom, wettest, driest, strong, light = WET[first]
        up = m.node("ComponentMask", r=False, g=False, b=True, a=False)
        m.link(m.node("ReflectionVectorWS"), "", up, "")
        shine = m.node("Power", const_exponent=7.0)
        m.link(m.held(m.two("Add", m.times(up, 0.5), m.number(0.6))), "", shine, "Base")
        shine = m.two("Multiply", m.two("Multiply", shine, m.less(m.times(dry, 0.8))), m.two("Multiply", rest, within(top, bottom), "R"))
        shines = m.two("Add", shines, m.two("Multiply", m.colour(*light), m.times(shine, strong)))
    if first in SEAM:
        light, strong = SEAM[first]
        # IT FALLS ON THE SKIN, so its folds and veins stay dark in it; and it fades fast.
        near = m.less(corner, "A")
        near = m.two("Multiply", m.two("Multiply", near, near), m.two("Multiply", life, rest, "", "R"))
        shines = m.two("Add", shines, m.two("Multiply", m.two("Multiply", colour, m.colour(*light), "RGB"), m.times(near, strong)))
    m.end(shines, "", "EMISSIVE_COLOR")
    if cloth:
        m.made.set_editor_property("two_sided", True)
        clock = m.node("Time")

        def wave(speed, later):
            turn = m.node("Sine", period=1.0)
            m.link(m.two("Add", m.times(clock, speed), m.times(corner, later, "R")), "", turn, "")
            return turn

        flat = m.two("AppendVector", wave(0.35, -0.6), m.times(wave(0.8, -1.1), 0.35))
        whole = m.two("AppendVector", flat, m.number(0.0))
        m.end(m.two("Multiply", m.times(whole, CLOTH_SWINGS_CM), corner, "", "R"), "", "WORLD_POSITION_OFFSET")
    return m.finish()


def model(file, wears):
    """One static mesh: no collision, and two simpler levels for the distance. What is wrong with it comes back, or nothing."""
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_materials = ui.import_textures = ui.import_animations = False
    ui.import_mesh, ui.automated_import_should_detect_type = True, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    data = ui.static_mesh_import_data
    for name, value in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False),
                        ("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS),
                        ("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)):
        data.set_editor_property(name, value)
    made = shared.bring(file, place_of(file.stem), f"SM_{file.stem}", ui, unreal.FbxFactory())
    came = type(made.get_editor_property("asset_import_data")).__name__
    if "Fbx" not in came:
        raise RuntimeError(f"{file.stem} was brought in by another importer ({came}), which drops this script's settings")
    # MEASURED BEFORE THE CLOTH'S BOX IS MADE LARGER.
    wrong = shared.differs(file, made.get_bounding_box())
    made.set_material(0, wears)
    # AN EDITOR SUBSYSTEM has no instance in a script run of Unreal 5.9: the class's own object answers instead.
    meshes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
    settings = meshes.get_lod_build_settings(made, 0)
    # A STRIP OF THE PICTURES IS RUN ALONG SEVERAL TIMES, and half precision would lose dots there.
    for name, value in (("use_full_precision_u_vs", True), ("generate_lightmap_u_vs", False), ("recompute_normals", False)):
        settings.set_editor_property(name, value)
    meshes.set_lod_build_settings(made, 0, settings)
    levels = unreal.StaticMeshReductionOptions(auto_compute_lod_screen_size=True, reduction_settings=[
        unreal.StaticMeshReductionSettings(percent_triangles=share, screen_size=1.0) for share in LEVELS_OF.get(file.stem.split("_")[1], LEVELS)])
    if meshes.set_lods(made, levels) != len(LEVELS):
        raise RuntimeError(f"{file.stem} did not get its {len(LEVELS)} levels")
    if meshes.get_simple_collision_count(made):
        raise RuntimeError(f"{file.stem} collides, and only the game may say what does")
    if file.stem.split("_", 1)[1].startswith("SupplyWagon_cloth"):
        for side in ("positive_bounds_extension", "negative_bounds_extension"):
            made.set_editor_property(side, unreal.Vector(CLOTH_SWINGS_CM, CLOTH_SWINGS_CM, CLOTH_SWINGS_CM))
    assets.save_loaded_asset(made)
    say(f"{file.stem}: {[made.get_num_triangles(level) for level in range(len(LEVELS))]} triangles, "
        f"seen from {[round(size, 3) for size in meshes.get_lod_screen_sizes(made)]} of the screen on")
    return wrong


def main():
    folder = pathlib.Path(os.environ["CATACLYSM_MODEL_FOLDER"])
    files = sorted(folder.glob("*.fbx"))
    if not files:
        raise RuntimeError(f"no .fbx file lies in {folder}")
    sets = {set_of(file.stem): place_of(file.stem) for file in files}
    needed = [folder / f"{first}_{name}.png" for first, place in {SAME_PICTURES.get(first, first): place for first, place in sets.items()}.items() for name in ("colour", "normal", "orm")
              if not assets.does_asset_exist(f"{place}/T_{MATERIALS[first].removeprefix('M_')}_{name}")]
    if missing := [str(one) for one in needed if not one.is_file()]:
        raise RuntimeError(f"nothing was made, because these pictures are missing: {missing}")
    if not assets.does_asset_exist(CLOUDS):
        raise RuntimeError(f"nothing was made, because {CLOUDS} is missing: tools/generate_effect_materials.py makes it")
    if there := [path for file in files if assets.does_asset_exist(path := f"{place_of(file.stem)}/SM_{file.stem}")]:
        raise RuntimeError(f"nothing was made, because {len(there)} of {len(files)} models are there already. Move their .uasset files away first: {there}")
    wears = {}
    for first, place in sets.items():
        path = f"{place}/{MATERIALS[first]}"
        wears[first] = assets.load_asset(path) if assets.does_asset_exist(path) else material(first, place, pictures(folder, first, place))
    # AFTER ALL OF THEM, so that one run names every model that came in wrong.
    if wrong := [one for one in [model(file, wears[set_of(file.stem)]) for file in files] if one]:
        raise RuntimeError(f"{len(wrong)} models are not as large as in their files: {'; '.join(wrong)}")
    say(f"done: {len(files)} models as large as Blender made them, {len(wears)} materials")


if __name__ == "__main__":
    main()
