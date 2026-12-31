"""What the scripts that bring the player's bodies and looks into the engine share: Epic's own materials and where they lie, our
copies of them, an instance of one, and a skeletal mesh on the player's skeleton.

A LIBRARY ONLY: it makes nothing by itself, and run as a script it says so and fails. `tools/generate_slider_bodies.py` (the sliders'
bodies and heads) and `tools/generate_player_looks.py` (what a look chooses: skin, eyes, hair, beards, brows) import it inside the
editor's interpreter (`tools/run_editor_python.py`). EVERYTHING THEY MAKE WITH IT LIES UNDER `/Game/PlayerBodies`, WHICH GIT IGNORES:
the bodies, faces, hair and pictures come out of MetaHuman, and nothing of MetaHuman goes into this public repository.

A BUILD, in here, is one of the six presets `tools/metahuman_bodies.py` writes into `bodies.json` (`ManLean` to `WomanHeavy`): the
face of each is one of the sliders' six faces (`generate_player_looks.BUILD_OF`), and `instances` reads what its live character wore.
No body of a build is made any more: the two bodies with sliders took their place.

THE MATERIALS ARE EPIC'S, NOT OURS (the owner, 2026-12-30: "I feel like metahuman already comes with tools for this"). Our own five,
written the same day, gave an orange skin and hair one could see the sky through, and are gone. A body wears instances of the materials
the live character wears in MetaHuman's own editor (PARENTS), each with every picture, number and colour that character had there
(`bodies.json`, written by `tools/metahuman_bodies.py`); switches are the parent's, because a live character cannot change one.
  Skin    `MI_Skin_Head_UI_LOD0` and `MI_Skin_Body_MHC` with the raw pictures, not pictures flattened by us. Brows, and the scalp under
          the hair, are Epic's `<groom>_baked` pictures in the head skin's own places (IN_THE_SKIN): no brow is painted or carded by us.
  Eyes    `MI_Eye_Left_MHC`, `MI_Eye_Right_MHC`: each eye has a place of its own on the mesh.
  Teeth   `MI_Teeth_MHC_UI`.  Lashes  `MI_Eyelashes_HigherLODs` (its sister for far levels has the same parent and, on the live character,
          the same ten numbers, so one place wears one instance at both levels that have lashes).
  Hair    `MI_Hair_Cards_Actor` of the plug-in MetaHumanCrowd: Epic's card hair for skeletal meshes. It reads the groom's two card
          pictures (CARD_PICTURES) and takes its colour from the groom's own material (CARDS); the head's skin gets the same colour
          for that hair, so that the scalp under the cards is not another colour than they.
WHERE THOSE MATERIALS LIE is one table with two readings (`at`): in the two plug-ins themselves, which the project leaves off (a trial:
the editor and the game are then started with `-EnablePlugins=`), or as our copies under `/Game/PlayerBodies/Epic`, which the game uses.
THE COPIES (`copies`) are the packages of the two plug-ins a script names and everything in the two plug-ins any of them needs,
each at the same path under `Epic/<plug-in>/`. The engine copies them and turns their references to each other; the run
STOPS when a copy still refers to one of the plug-ins, and names what the copies need from anywhere but the engine and the game.

WHAT `instance` AND `mesh` CHECK AND SAY
  that every picture is there and has a place in its parent (a number or a colour the parent does not know is named and left out);
  that each mesh is on the player's skeleton, wears what was wanted and finds `HandGrip_R` and `HandGrip_L` (they are sockets of the
  SKELETON, so every mesh on it has them); every bone's rest pose against the grey figure's (JOINT_CM, and FINGER_CM for a finger's
  joint), the points of each level and the screen sizes it set.

IT NEEDS THE EDITOR BUILT FROM THIS BRANCH: the screen sizes, the rest poses and the copies go through `UCataclysmBodyAuthoring`.

NOT CHECKED HERE: how it looks, what a person costs on the graphics card, and how it moves. Those are seen and measured in the game
(`CataclysmPlayerBodies.cpp`, `tools/player_body_film.py`).
"""
from __future__ import annotations

import json
import pathlib
import re
import shutil
import sys

try:
    import unreal
except ImportError:         # outside the editor only what reads no asset is of use
    unreal = None

ROOT = "/Game/PlayerBodies"
#: Our copies of Epic's materials and of everything they need. Never in git.
EPIC = f"{ROOT}/Epic"
PLAYER = "/Game/Characters/Mannequins/"
#: The engine plug-ins Epic's materials and pictures lie in. The project leaves both off.
PLUGINS = ("MetaHumanCharacter", "MetaHumanCrowd")
#: EPIC'S MATERIAL EACH KIND OF INSTANCE HAS AS ITS PARENT, by its path in the plug-in; `at` gives where a run reads it.
PARENTS = {"Body": "/MetaHumanCharacter/Materials/MI_Skin_Body_MHC", "Head": "/MetaHumanCharacter/Materials/MI_Skin_Head_UI_LOD0",
           "EyeLeft": "/MetaHumanCharacter/Materials/MI_Eye_Left_MHC", "EyeRight": "/MetaHumanCharacter/Materials/MI_Eye_Right_MHC",
           "Teeth": "/MetaHumanCharacter/Materials/MI_Teeth_MHC_UI", "Lashes": "/MetaHumanCharacter/Materials/MI_Eyelashes_HigherLODs",
           "Hair": "/MetaHumanCrowd/Materials/MI_Hair_Cards_Actor"}
#: Where `bodies.json` holds what the live character wore in each kind's place: the start of that place's name there.
WORE = {"Body": "Body body_shader", "Head": "Face head_shader", "EyeLeft": "Face eyeLeft_shader", "EyeRight": "Face eyeRight_shader",
        "Teeth": "Face teeth_shader", "Lashes": "Face eyelashes_HiLOD_shader"}
#: HAIR PAINTED INTO THE HEAD'S SKIN: what the character wears (`bodies.json`, "worn"), the skin's picture value for it, and the
#: folder its grooms lie in. Epic's picture of a groom is the one `..._baked` in the groom's own folder; it does not always have the
#: groom's name (`Eyebrows_M_FlatThick` holds `Eyebrows_M_ThickFlat_baked`), so it is found by where it lies.
GROOMS = "/MetaHumanCharacter/Optional/Grooms/GroomAssets"
IN_THE_SKIN = {"Hair": ("HairAttributeMap", "Hair"), "Eyebrows": ("EyebrowsAttributeMap", "Eyebrows"), "Beard": ("BeardAttributeMap", "Beards"),
               "Mustache": ("MustacheAttributeMap", "Mustaches")}
#: Grooms Epic made no such picture of, and the groom whose picture lies under them instead.
UNDER = {"Beard_L_Full": "Beard_M_Stubble", "Mustache_L_Full": "Mustache_M_Stubble"}
#: The card material's two pictures, by the ending of the groom's file, and the values it takes from the groom's own material, with the value
#: there each is taken from (`bodies.json`, "hair"). Its colour is the person's (HAIR_COLOUR). Its opacity values are left as Epic set them.
CARD_PICTURES = {"Tangent-CoordU": "_CardsAtlas_Tangent", "Coverage-Depth-Seed": "_CardsAtlas_Attribute"}
CARDS = {"Roughness": "HairRoughness", "LightAmount": "LightAmount", "DyeColor": "hairDye"}
#: What a mesh of a body, a head or hair is in the game, which a material must have been told (see `copies`).
USED_WITH = {"MATUSAGE_SKELETAL_MESH": "used_with_skeletal_mesh", "MATUSAGE_MORPH_TARGETS": "used_with_morph_targets"}
#: THE COLOUR OF EACH PERSON'S HAIR, in the values of Epic's hair: (what it is called, Melanin from white 0 to black 1, Redness from ash 0
#: to red 1, WhiteAmount: the share of white hairs). Six people, six colours that fit the face (the order of 2026-12-30). The cards, the
#: beard, the scalp under them and the brows all take it. The numbers are a judgement made on the sheet of the six heads, not derived.
#: IN A DUNGEON'S LIGHT THE FIRST SIX VALUES ALL READ DARK (the six's heads, 2026-12-30: dark blond at Melanin 0.28, which is the
#: default of Epic's material, was an olive brown, brown at 0.48 nearly black, and 0.35 of white hairs was not seen), so they are set
#: further apart than they would be by day.
HAIR_COLOUR = {"ManLean": ("grey mixed in", 0.55, 0.15, 0.65), "ManAthletic": ("dark brown", 0.62, 0.30, 0.0), "ManHeavy": ("auburn", 0.38, 1.0, 0.0),
               "WomanLean": ("dark blond", 0.13, 0.35, 0.0), "WomanAthletic": ("brown", 0.40, 0.45, 0.0), "WomanHeavy": ("black", 0.95, 0.05, 0.0)}
#: THE PAINT IN THE SKIN IS THINNER THAN THE CARDS OVER IT, so it is told darker than they by this much Melanin, 1 at the most; the
#: brows, which are paint only, as well, and they carry no white hairs. Measured on the six builds' heads on 2026-12-30, in a film
#: of them that is gone with them: at the hair's own Melanin the scalp was 27 to 187% brighter than the cards, and the paint grows no
#: darker above 0.8.
PAINT_DARKER = 0.45
#: From which share of the screen's width on each level is drawn. At the game's 8 m a person fills about 0.16: the second level.
SCREEN_SIZES = (1.0, 0.6, 0.12, 0.05)
#: How far a joint of a body may lie from the grey figure's, and a finger's (`player_body_sums.FINGER_CM` is the same).
JOINT_CM, FINGER_CM = 0.05, 0.5
#: How far a morph target must move a point for the import to keep that point in it.
MORPH_CM = 0.002


def at(path: str, own: bool) -> str:
    """Where a run reads an asset of a plug-in: there, or (`own`) our copy of it, `/Game/PlayerBodies/Epic/<plug-in>/<the same path>`."""
    return f"{EPIC}{path}" if own and path.startswith(tuple(f"/{one}/" for one in PLUGINS)) else path


def needed(roots, needs) -> tuple[set, set]:
    """Every package of the two plug-ins that `roots` need, themselves among them, and what they need that lies neither there nor in the
    engine nor in the game. `needs(package)` answers the packages one package refers to."""
    ours, found, other, todo = tuple(f"/{one}/" for one in PLUGINS), set(), set(), list(roots)
    while todo:
        one = todo.pop()
        if one not in found:
            found.add(one)
            todo += [name for name in needs(one) if name.startswith(ours)]
            other.update(name for name in needs(one) if not name.startswith((*ours, "/Engine/", "/Script/", "/Game/")))
    return found, other


def source(file: str, files: dict, textures: pathlib.Path) -> tuple:
    """The picture a material is given: ("asset", its path in the plug-in) when it is Epic's own, else ("file", the file, whether it is
    colour). The third kind, ("groom", the groom's folder), is the picture of that groom for the skin (`instances`)."""
    here = files.get(file, {})
    engine = str(here.get("engine", "")).split(".")[0]
    if engine.startswith(tuple(f"/{one}/" for one in PLUGINS)):
        return ("asset", engine)
    return ("file", textures / file, bool(here.get("colour")))


def values_of(said: dict) -> tuple[dict, dict]:
    """The numbers and the colours among a material's values as `bodies.json` holds them: a colour is [r, g, b, a], or the text of that."""
    read = {name: json.loads(value) if isinstance(value, str) else value for name, value in said.items()}
    return ({name: float(value) for name, value in read.items() if not isinstance(value, list)},
            {name: tuple(float(part) for part in value) for name, value in read.items() if isinstance(value, list)})


def instances(build: str, numbers: dict, hair: dict, textures: pathlib.Path) -> dict:
    """The material instances of one build: {name: {"kind": its parent in PARENTS, "pictures": {value: source}, "numbers", "colours"}}.

    `hair` is {Hair|Beard|Mustache: the groom whose cards the build has}; `generate_player_looks.py` names none, its hair being meshes
    of its own. A kind the live character had no place for gets no instance.
    """
    files = {one["file"]: one for one in numbers.get("files", [])}
    wore = numbers.get("textures", {}).get(build, {})
    made = {}
    for kind, place in WORE.items():
        here = next((said for key, said in wore.items() if key.startswith(place)), None)
        if here is not None:
            plain, colours = values_of(here.get("values", {}))
            made[f"MI_{build}_{kind}"] = {"kind": kind, "numbers": plain, "colours": colours,
                                          "pictures": {name: source(file, files, textures) for name, file in here.get("textures", {}).items()}}
    head = made.get(f"MI_{build}_Head")
    for slot, groom in numbers.get("builds", {}).get(build, {}).get("worn", {}).items():
        if head is not None and slot in IN_THE_SKIN:
            value, folder = IN_THE_SKIN[slot]
            groom = UNDER.get(groom, groom)
            # NOT EVERY GROOM HAS ONE (`Hair_S_SlickBack` has none): the run stops at one that has none, because every person gets one.
            head["pictures"][value] = ("groom", f"{GROOMS}/{folder}/{groom}")
            # THE SKIN'S PAINT TAKES THE PERSON'S COLOUR WHETHER THERE ARE CARDS OVER IT OR NOT: a buzz cut is this paint and nothing else.
            melanin, redness, white = HAIR_COLOUR[build][1:]
            brows = slot == "Eyebrows"
            head["numbers"].update({f"{slot}Melanin": min(1.0, melanin + PAINT_DARKER), f"{slot}Redness": redness,
                                    f"{slot}WhiteAmount": 0.0 if brows else white})
    for slot, groom in hair.items():
        own = numbers.get("hair", {}).get(groom, {}).get("materials", {})
        cards = next((said for name, said in own.items() if name.endswith("_Cards")), next(iter(own.values()), {}))
        plain, colours = values_of({value: cards[of] for value, of in CARDS.items() if of in cards})
        plain["Melanin"], plain["Redness"], plain["WhiteAmount"] = HAIR_COLOUR[build][1:]
        made[f"MI_{build}_{slot}"] = {"kind": "Hair", "numbers": plain, "colours": colours,
                                      "pictures": {value: source(f"{groom}{ending}.png", files, textures) for value, ending in CARD_PICTURES.items()}}
    return made


# ------------------------------------------------------------------------------------------------ in the editor


def say(*words) -> None:
    unreal.log("PLAYER BODIES: " + " ".join(str(word) for word in words))


def bring(file, name: str, folder: str, options=None, factory=None):
    task = unreal.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = str(file).replace("\\", "/"), folder, name
    task.automated = task.replace_existing = task.save = True
    if options:
        task.options = options
    if factory:
        task.factory = factory
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    made = unreal.load_asset(f"{folder}/{name}")
    if not made:
        raise RuntimeError(f"{file} was not imported")
    return made


def picture(found: tuple, folder: str, like, own: bool):
    """The picture a material is given, or None when Epic's is not there. A file is brought in beside the build with the colour space,
    the compression and the virtual texturing of the picture the parent has in that place (`like`), so that the material's sampler fits it."""
    if found[0] == "groom":
        baked = baked_in(at(found[1], own))
        return unreal.load_asset(baked[0]) if len(baked) == 1 else None
    if found[0] == "asset":
        return unreal.load_asset(at(found[1], own))
    stem = pathlib.Path(found[1]).stem
    made = bring(found[1], stem if stem.startswith("T_") else f"T_{stem}", folder)
    if like is None:
        made.set_editor_property("srgb", found[2])
    else:
        for setting in ("srgb", "compression_settings", "virtual_texture_streaming"):
            made.set_editor_property(setting, like.get_editor_property(setting))
    unreal.EditorAssetLibrary.save_loaded_asset(made, only_if_is_dirty=False)
    return made


def baked_in(folder: str) -> list:
    """The pictures of a groom for the skin that lie in its folder, by their whole paths."""
    # THE FOLDER IS READ FROM THE DISK FIRST: in a run without a window the editor's list of a plug-in's assets is not complete, and
    # it answered nothing for a folder none of whose assets was loaded yet (the brows, 2026-12-30).
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([folder], force_rescan=True)
    return [str(one) for one in unreal.EditorAssetLibrary.list_assets(folder, recursive=False, include_folder=False) if str(one).split(".")[0].endswith("_baked")]


def patched_copies(on: bool) -> bool:
    """Tells the engine's copy to copy each file and change only the names in its head (`AssetTools.UseHeaderPatchingAdvancedCopy`),
    and answers whether it is told so now."""
    name = "AssetTools.UseHeaderPatchingAdvancedCopy"
    unreal.SystemLibrary.execute_console_command(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(), f"{name} {int(on)}")
    return bool(unreal.SystemLibrary.get_console_variable_bool_value(name))


def copies(fx, roots) -> dict:
    """OUR COPIES of the packages `roots` of the two plug-ins and of all they need there, made anew under EPIC, a folder for each
    plug-in. Answers how many, and what they need from elsewhere. The run stops when a copy still refers to a plug-in."""
    library, registry = unreal.EditorAssetLibrary, unreal.AssetRegistryHelpers.get_asset_registry()
    registry.scan_paths_synchronous([f"/{one}" for one in PLUGINS], force_rescan=True)
    options = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True, include_searchable_names=False,
                                                    include_soft_management_references=False, include_hard_management_references=False)

    def needs(package: str) -> list:
        return [str(one) for one in registry.get_dependencies(package, options) or []]

    found, other = needed(set(roots), needs)
    gone = sorted(one for one in found if not library.does_asset_exist(one))
    if gone:
        fx.stop(f"PLAYER BODIES: these assets of Epic's are not there, so no copies were made: {gone[:12]}. The editor must be started with -EnablePlugins={','.join(PLUGINS)}.")
    # ONLY THE COPIES GO, a folder for each plug-in: what else lies under EPIC is made of them by other scripts and finds them again
    # by their paths (the card material of `generate_player_looks.py`).
    # THEIR FILES ARE TAKEN AWAY AS FILES: the editor loads an asset to delete it, and what it has loaded it does not read again
    # from a file that is written under it afterwards. So the copies are made in a run that has loaded none of them.
    content = pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))
    here = {plugin: content / EPIC.removeprefix("/Game/") / plugin for plugin in PLUGINS}
    for one in here.values():
        shutil.rmtree(one, ignore_errors=True)
    left = [str(one) for one in here.values() if one.exists()]
    if left:
        fx.stop(f"PLAYER BODIES: the copies of an earlier run could not be taken away: {left[:8]}")
    # THE ENGINE'S COPY BY LOADING AND DUPLICATING IS NOT RELIABLE FOR THESE MATERIALS, and why is not known (2026-12-30). Twice it
    # gave whole copies (250 packages, the hair of before). Three times it gave materials that do not compile, because calls of
    # copied functions had lost their inputs ("Missing function input 'Normal'", 'YCbCr', 'UDIM', 'Weights'): once in this order, once
    # handed over with each package after what it needs (far more broken), once with each before what it needs (fewer broken, and 24
    # copies still referred to a plug-in). A look or film names a material the game could not compile and does not count
    # (`player_body_film.said`). SO THE ENGINE COPIES THE FILES AND CHANGES ONLY THE NAMES IN THEIR HEADS (its other way of the same
    # copy): nothing of a graph is loaded or made again, so a copy is its original but for where it and what it needs lie.
    if not patched_copies(True):
        fx.stop("PLAYER BODIES: the engine could not be told to copy by changing the files' heads, so no copies were made")
    if not unreal.CataclysmBodyAuthoring.copy_packages({one: at(one, True) for one in found}):
        fx.stop(f"PLAYER BODIES: the engine did not copy the {len(found)} packages to {EPIC}")
    # WHAT IS THERE AND WHAT IT NAMES IS READ FROM THE FILES: the editor's list of assets was not complete at once after this copy
    # (82 of 322 "not there" that lay on the disk), and it answered what the copies of an earlier run had needed.
    registry.scan_paths_synchronous([EPIC], force_rescan=True)
    not_there = sorted(at(one, True) for one in found if not (content / (at(one, True).removeprefix("/Game/") + ".uasset")).is_file())
    names = re.compile(rb"(?<=\x00)/(?:" + "|".join(PLUGINS).encode() + rb")/[A-Za-z0-9_/.\-]+")
    still = {at(one, True): sorted({name.decode("ascii") for name in names.findall((content / (at(one, True).removeprefix("/Game/") + ".uasset")).read_bytes())})
             for one in found if at(one, True) not in not_there}
    still = {copy: names for copy, names in still.items() if names}
    if not_there or still:
        fx.stop(f"PLAYER BODIES: {len(not_there)} copies are not there: {not_there[:8]}; {len(still)} copies still refer to a plug-in: {dict(list(still.items())[:8])}")
    patched_copies(False)
    # WHAT A BODY IS DRAWN ON: a mesh on a skeleton that morph targets move. A material that was never told so is drawn as the
    # engine's grey default in the game, which says it only in its log. Epic's own are told; one that is not is told, compiled and saved.
    told, bases = [], set()
    for root in roots:
        made = unreal.load_asset(at(root, True))
        if isinstance(made, unreal.MaterialInterface) and made.get_base_material():
            bases.add(made.get_base_material())
    for made in sorted(bases, key=lambda one: one.get_path_name()):
        missing = [usage for usage, flag in USED_WITH.items() if not made.get_editor_property(flag)]
        for usage in missing:
            unreal.MaterialEditingLibrary.set_material_usage(made, getattr(unreal.MaterialUsage, usage))
        if missing:
            unreal.MaterialEditingLibrary.recompile_material(made)
            library.save_loaded_asset(made, only_if_is_dirty=False)
            told.append(f"{made.get_name()}: {missing}")
    script = sorted({name for one in found for name in needs(one) if name.startswith("/Script/")})
    return {"copies": len(found), "materials": sorted(one.get_name() for one in bases), "told what they are drawn on": told, "code they need": script,
            "what the copies need from elsewhere than the engine and the game": sorted(other)}


def instance(name: str, folder: str, parent, wanted: dict, own: bool, brought: dict) -> tuple:
    """One instance of a material of Epic's with a build's pictures, numbers and colours, and what was set: (the instance, the record).

    A picture must be there and have a place in the parent, or the run stops: a groom without a picture for the skin stops it
    too. A number or colour the parent does not know is named and left out. `brought` holds the pictures of the run by where they lie.
    """
    library = unreal.MaterialEditingLibrary
    made = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    if made is None:
        raise RuntimeError(f"could not create {folder}/{name}")
    library.set_material_instance_parent(made, parent)
    known = {"pictures": {str(one) for one in library.get_texture_parameter_names(parent)}, "numbers": {str(one) for one in library.get_scalar_parameter_names(parent)},
             "colours": {str(one) for one in library.get_vector_parameter_names(parent)}}
    said = {"parent": parent.get_path_name(),
            "not the parent's": sorted(value for kind in ("numbers", "colours") for value in wanted[kind] if value not in known[kind])}
    for value, found in wanted["pictures"].items():
        if value not in known["pictures"]:
            raise RuntimeError(f"{name}: {parent.get_name()} has no picture value {value}; it has {sorted(known['pictures'])[:40]}")
        key = (str(found[1]), folder if found[0] == "file" else "")
        if key not in brought:
            brought[key] = picture(found, folder, library.get_material_instance_texture_parameter_value(parent, value), own)
        if brought[key] is None and found[0] == "groom":
            raise RuntimeError(f"{name}: {found[1].rsplit('/', 1)[-1]} has no picture that Epic's skin paints under it ({value}). Every person gets "
                               "one: name another hair or brow in tools/metahuman_bodies.py")
        elif brought[key] is None:
            raise RuntimeError(f"{name}: the picture {at(found[1], own)} for {value} is not there")
        elif not library.set_material_instance_texture_parameter_value(made, value, brought[key]):
            raise RuntimeError(f"{name}: the picture value {value} was not set")
    for value, number in wanted["numbers"].items():
        if value in known["numbers"] and not library.set_material_instance_scalar_parameter_value(made, value, number):
            raise RuntimeError(f"{name}: the number {value} was not set")
    for value, colour in wanted["colours"].items():
        if value in known["colours"] and not library.set_material_instance_vector_parameter_value(made, value, unreal.LinearColor(*(*colour, 1.0)[:4])):
            raise RuntimeError(f"{name}: the colour {value} was not set")
    library.update_material_instance(made)
    unreal.EditorAssetLibrary.save_loaded_asset(made, only_if_is_dirty=False)
    said.update({kind: len([value for value in wanted[kind] if value in known[kind]]) for kind in ("pictures", "numbers", "colours")})
    return made, said


def bones_of(made) -> list:
    """The names of a skeletal mesh's own bones, asked through a component that is never shown."""
    part = unreal.SkeletalMeshComponent()
    part.set_skinned_asset_and_update(made)
    return [str(part.get_bone_name(number)) for number in range(part.get_num_bones())]


def mesh(name: str, folder: str, files: list, skeleton, physics, wears, grey=None, loose_cm: float = 0.0, morphs: bool = False, colours: bool = False,
         names=None) -> dict:
    """One skeletal mesh of several levels on the player's skeleton; `wears(place name)` answers the material of a place.
    `names(the places' names as the engine has them)` answers the names they are to have, or raises when they cannot be those.

    With `grey`, every bone's rest pose is laid against the grey figure's: a finger joint may lie FINGER_CM off, every other JOINT_CM and what
    `loose_cm` adds (how far Blender read a slider body's joints back off the mannequin's, which its record says).
    `morphs` brings the files' morph targets and `colours` their points' colours: the sliders' bodies (`generate_slider_bodies.py`).
    """
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_mesh = True
    ui.import_animations = ui.import_materials = ui.import_textures = ui.create_physics_asset = False
    ui.automated_import_should_detect_type = False
    ui.mesh_type_to_import, ui.skeleton = unreal.FBXImportType.FBXIT_SKELETAL_MESH, skeleton
    data = ui.skeletal_mesh_import_data
    # THE MESH KEEPS ITS OWN REST POSE AND THE SKELETON KEEPS ITS OWN: finger joints may lie up to 0.5 cm off the mannequin's.
    data.set_editor_property("use_t0_as_ref_pose", False)
    data.set_editor_property("update_skeleton_reference_pose", False)
    # THE DIRECTIONS BLENDER WROTE, so that the neck has no seam in the light.
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    # A LEVEL ADDED BELOW IS IMPORTED WITH THESE SETTINGS TOO (`FbxMeshUtils::ImportSkeletalMeshLOD`), so its morph targets come with it.
    # A point a morph target moves by less than MORPH_CM is left where it is: finer than the engine's own 0.015, for the neck's seam.
    data.set_editor_property("import_morph_targets", morphs)
    data.set_editor_property("morph_threshold_position", MORPH_CM)
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE if colours else unreal.VertexColorImportOption.IGNORE)
    made = bring(files[0], name, folder, ui, unreal.FbxFactory())
    if made.skeleton != skeleton:
        raise RuntimeError(f"{name} is on another skeleton: {made.skeleton.get_path_name() if made.skeleton else None}")
    tool = unreal.SkeletalMeshEditorSubsystem
    for level, file in enumerate(files[1:], start=1):
        if tool.import_lod(made, level, str(file).replace("\\", "/")) != level:
            raise RuntimeError(f"{name}: level {level} was not imported from {file}")
    for level in range(len(files)):
        settings = tool.get_lod_build_settings(made, level)
        settings.set_editor_property("recompute_normals", False)
        tool.set_lod_build_settings(made, level, settings)
    # THE LEVELS' SETTINGS are out of Python's reach since Unreal 5.7 (`CataclysmBodyAuthoring.h`).
    sizes = list(SCREEN_SIZES[:len(files)])
    if not unreal.CataclysmBodyAuthoring.set_screen_sizes(made, sizes):
        raise RuntimeError(f"{name}: the screen sizes were not set; it has {tool.get_lod_count(made)} levels and {len(files)} files")
    # A PLACE TAKEN OUT OF THE LIST IS A COPY: it is changed and PUT BACK, or the mesh keeps no material and the engine draws its grey
    # squares (the first film, 2026-12-30). What the mesh then says it wears is read again.
    places, bare, wanted = list(made.get_editor_property("materials")), [], []
    # A PLACE'S NAME IS NOT ALWAYS THE FILE'S. A mesh brought in under the name of one the editor still holds is brought in over it,
    # and the engine keeps the old places' names by their number: the sliders' bodies kept `PlayerBodySkin` for their first place
    # when the file named it `PlayerBodySkin_Neck` (2026-12-31), and what hides a place by its name would not have found it.
    if names:
        now = [str(place.get_editor_property("material_slot_name")) for place in places]
        for place, right in zip(places, names(now), strict=True):
            place.set_editor_property("material_slot_name", right)
    for number, place in enumerate(places):
        material = wears(str(place.get_editor_property("material_slot_name")))
        if material is None:
            bare.append(str(place.get_editor_property("material_slot_name")))
        else:
            place.set_editor_property("material_interface", material)
            places[number] = place
        wanted.append(material)
    if bare:
        raise RuntimeError(f"{name}: no material for the places {bare}")
    made.set_editor_property("materials", places)
    worn_now = [place.get_editor_property("material_interface") for place in made.get_editor_property("materials")]
    if worn_now != wanted:
        raise RuntimeError(f"{name}: wears {[one.get_name() if one else None for one in worn_now]} and not {[one.get_name() for one in wanted]}")
    if physics:
        made.set_editor_property("physics_asset", physics)
    grips = {socket: made.find_socket(socket) is not None for socket in ("HandGrip_R", "HandGrip_L")}
    if not all(grips.values()):
        raise RuntimeError(f"{name}: the weapon's sockets are not found on it: {grips}")
    unreal.EditorAssetLibrary.save_loaded_asset(made, only_if_is_dirty=False)
    said = {"asset": made.get_path_name(), "levels": tool.get_lod_count(made), "points": [unreal.get_editor_subsystem(tool).get_num_verts(made, level) for level in range(tool.get_lod_count(made))],
            "screen sizes": sizes, "places": [str(place.get_editor_property("material_slot_name")) for place in places], "wears": [one.get_name() for one in worn_now], "grips": grips}
    if grey:
        said["rest pose"], farthest, fingers, missing = unreal.CataclysmBodyAuthoring.rest_pose_against(made, grey)
        if missing:
            said["bones the grey figure lacks"] = sorted(set(bones_of(made)) - set(bones_of(grey)))
        # NAMED AND CARRIED ON, so that one run says it of every mesh; the script that asked stops at its end when any has this entry.
        if missing or farthest > JOINT_CM + loose_cm or fingers > FINGER_CM + JOINT_CM + loose_cm:
            said["wrong"] = f"{name}: its joints are not the grey figure's: {said['rest pose']}; bones it lacks: {said.get('bones the grey figure lacks', [])}"
    return said


if __name__ == "__main__":
    # NOTHING IS MADE BY RUNNING THIS, and a run that did nothing and ended well would read as bodies made: it fails, and says why.
    refusal = ("PLAYER BODIES: tools/generate_player_bodies.py is a library and makes nothing by itself. "
               "Run tools/generate_slider_bodies.py for the sliders' bodies or tools/generate_player_looks.py for what a look chooses.")
    if unreal is not None:
        unreal.log_error(refusal)
    sys.exit(refusal)
