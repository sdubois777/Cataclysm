"""Bring a look of gear into the engine: the pieces the player's own body wears in the seven slots.

    set CATACLYSM_PLAYER_GEAR=C:/gw1_shots/out/iron/Iron.json
    python tools/run_editor_python.py --allow-rendering tools/generate_player_gear.py

It runs inside the editor's interpreter, after `tools/models/player_gear_export.py` has written that folder, and AFTER
`tools/generate_player_clothes.py` where both run: the linen makes the parent of the soft parts. IT KNOWS NO LOOK: every name
it uses is in `<Look>.json`, so a second look is brought in by the same script. Everything it makes is our own work and goes
into git. It takes away `/Game/Models/PlayerGear/<Look>` first: the engine's import keeps settings of an asset it is asked to
import over, a mesh's morph targets among them.

WHAT IT MAKES
  `/Game/Models/PlayerGear/M_Gear_Solid`     plate, rims, rivets and gilt of every look: Color, Normal, Masks (red shade, green
                                             roughness, blue metal). Drawn from both sides, not cut out. Made once, taken as it is afterwards;
                                             one made before it had the parameters of `gear_wear.py` gets its nodes anew and what hangs on it stays.
  `/Game/Models/PlayerGear/M_Gear_Soft`      cloth, leather and mail: `generate_player_clothes.soft`, the linen's parent. One made
                                             before it had the parameter `Metal` gets its nodes anew there, and what hangs on it stays.
  `/Game/Models/PlayerGear/<Look>/SKM_<Look>_<Slot>_<Sex>`             Head, Shoulders, Chest, Hands, Belt, Pants, Boots; Man, Woman
  `/Game/Models/PlayerGear/<Look>/MI_<Look>_<Slot>_<Sex>_<Solid|Soft>` the look of one place of one mesh: its parent with that set of pictures
  `/Game/Models/PlayerGear/<Look>/T_<Look>_<Slot>_<Sex>_<Solid|Soft>_<Kind>`  ONE SET OF PICTURES FOR EACH PLACE OF EACH MESH
  `..._<Solid|Soft>_Wear`                    where the page names one: how early each place of the piece wears (`gear_wear.py`)
  `/Game/Models/PlayerGear/<Look>/MI_<Look>_<Slot>_Cover`, `T_<Look>_<Slot>_Cover_<Kind>`
                                             what the slot draws the body's skin in where its row says COVERED
                                             (`CataclysmPlayerFigure::FWornMesh`): one colour, on the soft parent
EACH MESH follows the body's pose and takes the sliders' four morph targets with the body's own values. It is bound in the rest
pose of the body of its sex (`SKM_Man`, `SKM_Woman`) and not in the mannequin's.
BOTH PARENTS have the usage flags for skeletal meshes and for morph targets; without the second a piece is grey squares as soon
as a slider is moved.

WHAT IS AN ERROR, each said with the name: a file the page names that is not in the folder; a mesh without a place, with more
than two, or with a place that is neither `Gear_Solid` nor `Gear_Soft`; a place without a look or without one of its three
pictures; a mesh of which the page does not say that every point is held by one to four bones (the export reads each file
back and says so); a mesh that comes into the engine without one of its four morph targets, with other places than the page
says, or on another skeleton; a parent without one of its flags.
WHAT IT READS BACK AND SAYS IN THE LOG, for each mesh: its points, its morph targets by name, what each place wears.
NOT CHECKED HERE: how it looks and how it moves in the game.
"""

from __future__ import annotations

import json
import os
import pathlib
import sys

try:
    import unreal
except ImportError:         # outside the editor only the names below are of use
    unreal = None

# THE EDITOR RUNS THIS FILE BY ITS PATH and does not put its folder on the search path: it uses scripts that lie beside it.
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import gear_wear  # noqa: E402

PAGE = "CATACLYSM_PLAYER_GEAR"
GEAR = "/Game/Models/PlayerGear"
SOLID, SOFT = "Gear_Solid", "Gear_Soft"
PARENTS = {SOLID: "M_Gear_Solid", SOFT: "M_Gear_Soft"}
#: The four morph targets every mesh of a figure has.
MORPHS = ("Weight_Low", "Weight_High", "Muscle_Low", "Muscle_High")
#: A picture's kind, the end of its name: how it is sampled. Only a COLOR is a colour, the others are numbers.
PICTURES = {"Color": "COLOR", "Normal": "NORMAL", "Masks": "MASKS"}
#: The same with what only some looks have beside them.
SAMPLED = {**PICTURES, gear_wear.WEAR: "MASKS"}
MOST_BONES = 4
MORPH_CM = 0.004            # a morph target keeps every point it moves by more than this


def root_of(told: dict) -> str:
    return f"{GEAR}/{told['look']}"


def kind_of(picture: str) -> str:
    return picture.rsplit("_", 1)[-1]


def looks_of(told: dict) -> dict:
    """{a look's name: (its parent's place, its three pictures)}: every place of every mesh, and the covers on the soft parent."""
    out = {place["look"]: (place["place"], place["pictures"]) for mesh in told["meshes"].values() for place in mesh["places"]}
    out.update({cover["look"]: (SOFT, cover["pictures"]) for cover in told.get("covers", {}).values()})
    return out


def deeper_of(told: dict) -> dict:
    """{a cover's look: how many cm deeper the skin under it lies}: the covers whose page names it under `deeper`."""
    return {cover["look"]: cover["deeper"] for cover in told.get("covers", {}).values() if cover.get("deeper")}


def pictures_of(told: dict) -> list:
    """Every picture of a look: those the page lists, and the ones of wear, which a page may name under `wear` alone."""
    return list(dict.fromkeys([*told["pictures"], *gear_wear.wear_of(told).values()]))


def files_of(told: dict) -> dict:
    """{asset's name: the file it is made from}"""
    return {**{name: f"{name}.png" for name in pictures_of(told)}, **{name: mesh["file"] for name, mesh in told["meshes"].items()}}


def missing(told: dict, folder: pathlib.Path) -> list:
    return sorted(file for file in files_of(told).values() if not (folder / file).is_file())


def wrong_in(told: dict) -> list:
    """What is not as it must be with the page the export wrote, as sentences."""
    wrong = []
    if not told.get("look") or not told.get("meshes"):
        return ["it names no look or no mesh"]
    for name, mesh in told["meshes"].items():
        places = [place.get("place") for place in mesh.get("places", [])]
        if not places or len(places) > 2 or len(set(places)) != len(places) or not set(places) <= set(PARENTS):
            wrong.append(f"{name} has the places {places}: one or two of {list(PARENTS)} are allowed")
        for place in mesh.get("places", []):
            if not place.get("look"):
                wrong.append(f"{name}: its place {place.get('place')} has no material")
            for kind in PICTURES:
                picture = place.get("pictures", {}).get(kind)
                if picture not in told.get("pictures", {}) or kind_of(picture) != kind:
                    wrong.append(f"{name}: its place {place.get('place')} has no picture {kind}")
        if tuple(mesh.get("morphs", ())) != MORPHS:
            wrong.append(f"{name} was not written with the four morph targets {MORPHS}: {mesh.get('morphs')} (the export's meshes run after its pictures and say it)")
        least, most = mesh.get("bones a point", (0, 0))
        if least < 1 or most > MOST_BONES:
            wrong.append(f"{name} was not read back with one to {MOST_BONES} bones on every point: {mesh.get('bones a point')}")
    wrong += [f"{look}: its picture of wear is called {picture}" for look, picture in gear_wear.wear_of(told).items() if kind_of(picture) != gear_wear.WEAR]
    for slot, cover in told.get("covers", {}).items():
        for kind in PICTURES:
            if cover.get("pictures", {}).get(kind) not in told.get("pictures", {}):
                wrong.append(f"the cover of {slot} has no picture {kind}")
    return wrong


def wrong_with(morphs, places, wanted, skeleton_is_right: bool) -> list:
    """What is not as it must be with an imported mesh, as sentences."""
    wrong = [f"it has no morph target {name}" for name in MORPHS if name not in morphs]
    if sorted(places) != sorted(wanted):
        wrong.append(f"its places are {list(places)} and not {list(wanted)}")
    if not skeleton_is_right:
        wrong.append("it is on another skeleton")
    return wrong


# ------------------------------------------------------------------------------------------------ in the editor


def bring(fx, file: pathlib.Path, root: str, name: str, options=None):
    task = unreal.AssetImportTask()
    for key, value in {"filename": file.as_posix(), "destination_path": root, "destination_name": name, "automated": True, "save": False, "replace_existing": True}.items():
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
        task.set_editor_property("factory", unreal.FbxFactory())
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return fx.there(root, name) or fx.stop(f"PLAYER GEAR: {file.name} was not imported")


def pictures(fx, told: dict, folder: pathlib.Path) -> dict:
    kinds = unreal.TextureCompressionSettings
    made = {}
    for name in pictures_of(told):
        how = SAMPLED[kind_of(name)]
        one = bring(fx, folder / f"{name}.png", root_of(told), name)
        fx.set_and_check(one, "srgb", how == "COLOR")
        fx.set_and_check(one, "compression_settings", {"COLOR": kinds.TC_DEFAULT, "NORMAL": kinds.TC_NORMALMAP, "MASKS": kinds.TC_MASKS}[how])
        fx.set_and_check(one, "address_x", unreal.TextureAddress.TA_CLAMP)
        fx.set_and_check(one, "address_y", unreal.TextureAddress.TA_CLAMP)
        fx.save(one)
        made[name] = one
    for name, (normal, power) in told.get("composed", {}).items():
        # THE RINGS OF MAIL FROM AFAR: what a smaller level of the Normal picture has lost of them the engine adds to the same level's roughness (green)
        one = made[name]
        fx.set_and_check(one, "composite_texture", made[normal])
        fx.set_and_check(one, "composite_texture_mode", unreal.CompositeTextureMode.CTM_NORMAL_ROUGHNESS_TO_GREEN)
        one.set_editor_property("composite_power", power)
        if abs(one.get_editor_property("composite_power") - power) > 0.0005:          # the engine keeps 32 bits: 0.2 comes back as 0.200000003
            fx.stop(f"PLAYER GEAR: {name} did not take its composite_power {power}: it has {one.get_editor_property('composite_power')}")
        fx.save(one)
    return made


def solid_lacks(fx, look, first: dict | None = None) -> list:
    """What the parent of the hard parts must have and has not. `first` {kind: picture}: what its places must read where a look says nothing."""
    lacks = [flag for flag in ("used_with_skeletal_mesh", "used_with_morph_targets", "two_sided") if not look.get_editor_property(flag)]
    have = [str(name) for name in fx.LIBRARY.get_texture_parameter_names(look)]
    lacks += [f"the picture {kind}" for kind in PICTURES if kind not in have] + gear_wear.lacks(fx, look, False)
    for kind, wanted in {**(first or {}), **({gear_wear.WEAR: first["Masks"]} if first else {})}.items():
        if kind in have and fx.LIBRARY.get_material_default_texture_parameter_value(look, kind) != wanted:
            lacks.append(f"{wanted.get_name()} as its {kind} where a look names none")
    return lacks


def solid(fx, first: dict, stays: bool = True):
    """The parent of every look's hard parts. One that is there is taken as it is: other looks hang on it. One that
    lacks a parameter keeps its place and gets its nodes anew. `first` {kind: picture} are what its three places read where a look says nothing. THEY MUST
    BE PICTURES THAT STAY (`stays`: the linen's): a look's own go when that look is brought in again, and the parent then has none and does not compile."""
    asked = first if stays else None
    name = PARENTS[SOLID]
    look = fx.there(GEAR, name)
    if look is None or solid_lacks(fx, look, asked):
        if look is None:
            look = fx.create(name, GEAR, unreal.Material, unreal.MaterialFactoryNew())
        else:
            fx.LIBRARY.delete_all_material_expressions(look)
        for flag in ("used_with_skeletal_mesh", "used_with_morph_targets", "two_sided"):
            fx.set_and_check(look, flag, True)
        g = fx.Graph(look)
        seen = {kind: g.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=kind, texture=first[kind],
                             sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{how}")) for kind, how in PICTURES.items()}
        where = unreal.MaterialProperty
        colour, rough, metal = gear_wear.laid_on(g, first["Masks"], False, seen["Color"], (seen["Masks"], "G"), (seen["Masks"], "B"))
        for value, place in ((colour, where.MP_BASE_COLOR), (seen["Normal"], where.MP_NORMAL), ((seen["Masks"], "R"), where.MP_AMBIENT_OCCLUSION),
                             (rough, where.MP_ROUGHNESS), (metal, where.MP_METALLIC)):
            g.out(value, place)
        fx.LIBRARY.recompile_material(look)
        fx.save(look)
    lacks = solid_lacks(fx, look, asked)
    if lacks:
        fx.stop(f"PLAYER GEAR: {name} is there and lacks {lacks}")
    return look


def dressed(fx, told: dict, made: dict, parents: dict) -> dict:
    """{a look's name: the look}: its parent with its three pictures, and its wear where it has a picture of it."""
    import generate_player_clothes as clothes

    out, wear, deeper = {}, gear_wear.wear_of(told), deeper_of(told)
    for name, (place, wanted) in looks_of(told).items():
        one = fx.create(name, root_of(told), unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        fx.LIBRARY.set_material_instance_parent(one, parents[place])
        for kind in PICTURES:
            fx.LIBRARY.set_material_instance_texture_parameter_value(one, kind, made[wanted[kind]])
            if fx.LIBRARY.get_material_instance_texture_parameter_value(one, kind) != made[wanted[kind]]:
                fx.stop(f"PLAYER GEAR: {name} did not take its picture {kind}")
        if name in deeper:
            clothes.lie_deeper(fx, one, deeper[name])
        if name in wear:
            gear_wear.put_on(fx, one, made[wear[name]], told.get("bare", {}).get(name), told.get("neglect", {}).get(name))
        fx.LIBRARY.update_material_instance(one)
        fx.save(one)
        out[name] = one
    return out


def mesh(fx, told: dict, folder: pathlib.Path, name: str, looks: dict, skeleton) -> str:
    ui = unreal.FbxImportUI()
    for key, value in {"import_as_skeletal": True, "import_mesh": True, "import_animations": False, "import_materials": False, "import_textures": False,
                       "create_physics_asset": False, "automated_import_should_detect_type": False, "mesh_type_to_import": unreal.FBXImportType.FBXIT_SKELETAL_MESH,
                       "skeleton": skeleton}.items():
        ui.set_editor_property(key, value)
    data = ui.get_editor_property("skeletal_mesh_import_data")
    # THE MESH KEEPS ITS OWN REST POSE, that of the body it is worn on, AND THE SKELETON KEEPS ITS OWN.
    for key, value in {"update_skeleton_reference_pose": False, "use_t0_as_ref_pose": False, "import_morph_targets": True, "morph_threshold_position": MORPH_CM,
                       "normal_import_method": unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS}.items():
        data.set_editor_property(key, value)
    made = bring(fx, folder / told["meshes"][name]["file"], root_of(told), name, ui)
    wanted = {place["place"]: looks[place["look"]] for place in told["meshes"][name]["places"]}
    # A PLACE TAKEN OUT OF THE LIST IS A COPY: it is changed and put back.
    places = list(made.get_editor_property("materials"))
    # Blender puts a number behind a name it has used already, and the file carries it.
    names = [str(place.get_editor_property("material_slot_name")).split(".")[0] for place in places]
    morphs = [str(one) for one in made.get_all_morph_target_names()]
    wrong = wrong_with(morphs, names, list(wanted), made.get_editor_property("skeleton") == skeleton)
    if wrong:
        fx.stop(f"PLAYER GEAR: {name}: {'; '.join(wrong)}")
    for place, place_name in zip(places, names, strict=True):
        place.set_editor_property("material_interface", wanted[place_name])
        place.set_editor_property("material_slot_name", place_name)
    made.set_editor_property("materials", places)
    worn = {str(place.get_editor_property("material_slot_name")): place.get_editor_property("material_interface") for place in made.get_editor_property("materials")}
    if worn != wanted:
        fx.stop(f"PLAYER GEAR: {name} wears { {place: one.get_name() if one else None for place, one in worn.items()} } and not { {place: one.get_name() for place, one in wanted.items()} }")
    fx.save(made)
    tool = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem) or unreal.get_default_object(unreal.SkeletalMeshEditorSubsystem)
    box = made.get_bounds()
    return (f"{name}: {tool.get_num_verts(made, 0)} points, morph targets {sorted(morphs)}, wears "
            + ", ".join(f"{one.get_name()} in {place}" for place, one in worn.items())
            + f", from {box.origin.z - box.box_extent.z:.1f} to {box.origin.z + box.box_extent.z:.1f} cm high")


def parents_of(fx, told: dict, linen: dict, made: dict | None = None) -> dict:
    """{a place: its parent's material} for the places a look has. Both parents read the linen's pictures where a look says nothing, for the linen stays;
    `made` are the look's own, for a project in which no linen was brought in."""
    import generate_player_clothes as clothes

    firsts = {place: next(wanted for at, wanted in looks_of(told).values() if at == place) for place in PARENTS if any(at == place for at, _ in looks_of(told).values())}
    parents = {}
    for place, wanted in firsts.items():
        first = {kind: linen[kind] or made[wanted[kind]] for kind in PICTURES}
        parents[place] = solid(fx, first, all(linen.values())) if place == SOLID else clothes.soft(fx, {(clothes.SEXES[0], kind): one for kind, one in first.items()})
    return parents


def build() -> None:
    import generate_effect_materials as fx
    import generate_player_clothes as clothes

    page = pathlib.Path(os.environ.get(PAGE, ""))
    if not os.environ.get(PAGE) or not page.is_file():
        fx.stop(f"PLAYER GEAR: {PAGE} must name the page the export wrote, <folder>/<Look>.json; it names {os.environ.get(PAGE)!r}")
    told = json.loads(page.read_text(encoding="utf-8"))
    wrong = wrong_in(told) or [f"{file} is not in the folder" for file in missing(told, page.parent)]
    if wrong:
        fx.stop(f"PLAYER GEAR: {page.name}: {'; '.join(wrong)}")
    skeleton = unreal.load_asset(clothes.SKELETON)
    if not skeleton:
        fx.stop(f"PLAYER GEAR: {clothes.SKELETON} is missing")
    library, root = unreal.EditorAssetLibrary, root_of(told)
    linen = {kind: fx.there(clothes.ROOT, f"T_Linen_{clothes.SEXES[0]}_{kind}") for kind in PICTURES}
    # THE PARENTS BEFORE THE LOOK'S OLD FILES GO: one that still reads a picture of them gets its new nodes while that picture is there.
    parents = parents_of(fx, told, linen) if all(linen.values()) else {}
    if parents:
        unreal.log(f"PLAYER GEAR: {', '.join(parent.get_name() for parent in parents.values())} are saved and read the linen's pictures")
    if library.does_directory_exist(root):
        library.delete_directory(root)
        left = [str(one) for one in library.list_assets(root, recursive=True, include_folder=False)]
        if left:
            fx.stop(f"PLAYER GEAR: these could not be taken away: {left}")
    made = pictures(fx, told, page.parent)
    parents = parents or parents_of(fx, told, linen, made)
    for place, parent in parents.items():
        lacks = [flag for flag in ("used_with_skeletal_mesh", "used_with_morph_targets") if not parent.get_editor_property(flag)]
        if lacks:
            fx.stop(f"PLAYER GEAR: {parent.get_name()} lacks {lacks}")
        unreal.log(f"PLAYER GEAR: {parent.get_name()} is the parent of every {place}: used with skeletal meshes and with morph targets")
    looks = dressed(fx, told, made, parents)
    for name in told["meshes"]:
        unreal.log(f"PLAYER GEAR: {mesh(fx, told, page.parent, name, looks, skeleton)}")
    unreal.log(f"PLAYER GEAR: DONE: {told['look']}: {len(told['meshes'])} meshes, {len(made)} pictures, {len(looks)} looks in {root}, {len(gear_wear.wear_of(told))} with a picture of wear")


if __name__ == "__main__":
    build()
