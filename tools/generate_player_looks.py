"""Bring WHAT A CHARACTER'S LOOK CHOOSES into the engine: skin in eight tones, eyes in eight colours, hair, beards and brows as cards.

    set CATACLYSM_PLAYER_BODIES=C:/pc1_shots/bodies
    python tools/run_editor_python.py --allow-rendering --enable-plugins MetaHumanCharacter,MetaHumanCrowd tools/generate_player_looks.py

It runs inside the editor's interpreter, AFTER `tools/generate_slider_bodies.py` (the bodies and heads these are worn by), after
`tools/metahuman_bodies.py --looks skins` has drawn each face's skin in every tone (`looks/skins.json`) and after
`tools/models/player_hair.py` (Blender) has laid the hair on the sliders' heads (`game/hair.json`). EVERYTHING IT MAKES LIES UNDER
`/Game/PlayerBodies`, WHICH GIT IGNORES: nothing of MetaHuman goes into this public repository.

THE MATERIALS ARE EPIC'S (the owner, 2026-12-30: "I feel like metahuman already comes with tools for this"): instances of the
materials a live character wears in MetaHuman's own editor, as `generate_player_bodies.instances` describes them for the six
presets of `bodies.json` (its builds), whose faces are the six faces of the sliders (BUILD_OF).

THEY ARE READ FROM OUR COPIES UNDER `/Game/PlayerBodies/Epic`, NOT FROM THE PLUG-INS. The owner's game and a package have neither
plug-in, and there everybody was grey. The part `Epic` copies every material, material function, picture and curve of the two
plug-ins that a finished look uses (`copied`), with all they need there, the engine changing only the names in the files' heads
(`generate_player_bodies.copies`); every instance has a copy as its parent and copies as its pictures. THE RUN STOPS WITH A LIST
when a file it made, a copy or a body of the sliders still names a plug-in's path (`names_a_plugin`, which reads the files), and
says what other folders do. `python tools/generate_player_looks.py --check <game/Content/PlayerBodies>` reads the whole folder
and exits 1 on any. The plug-ins are still needed to MAKE this (the copies are taken from them), not to show it.

What a look changes is set the way Epic's tool sets it:
  A SKIN TONE is one place in Epic's field of tones. Epic's tool draws the FACE'S colour picture for it and gives the head's and
          the body's material six numbers (`rbias` .. `bgain`) and the body one of two pictures; `skins.json` holds all of it, so
          face, neck and body are one tone by Epic's own function and not by a colour of ours.
  AN EYE COLOUR is a place in Epic's picture of iris colours (`Iris Primary Color Hue` and `Value`, and a second one it blends to).
  A HAIR COLOUR is Epic's three numbers of a hair: Melanin, Redness, WhiteAmount (HAIR_COLOURS in `metahuman_bodies.py`, and the
          same table in `CataclysmPlayerFigure.cpp`, which sets them on the cards and on the paint in the head's skin).

ONE MATERIAL IS A COPY OF EPIC'S WITH TWO WIRES ADDED (`cards_material`), told to the coordinator on 2026-12-31 before it was made.
Epic's card material for skeletal meshes (`M_Hair_Instanced` of MetaHumanCrowd) uses the engine's hair shading and leaves two of its
inputs unconnected: Scatter, which stays 0, and Backlit, which stays 1. The engine multiplies all of a hair's body colour by Scatter
(`HairBsdf.ush`, `KajiyaKayDiffuseAttenuation`), so hair on cards had no colour of its own, only highlights: black in the shade in
every colour, and gold where light came through it. MetaHumanCharacter's own hair material leaves the same two unconnected, so
Epic has no material that does it. The copy is Epic's graph, whole, with those two as numbers of an instance.

WHAT IT MAKES (the names `CataclysmPlayerFigure.cpp` loads)
  `Epic/MetaHumanCharacter/...`, `Epic/MetaHumanCrowd/...`  the copies of Epic's, each at its path in its plug-in
  `Epic/M_PlayerHairCards`                          the copy with the two wires
  `Skin/<Face>/MI_<Face>_Head_<Tone>`               six faces, eight tones; `T_<Face>_<Tone>_Basecolor` beside them
  `Skin/<Sex>/MI_<Sex>_Body_<Tone>`                 two bodies, eight tones
  `Eyes/MI_EyeLeft_<Colour>`, `MI_EyeRight_<Colour>`, `Eyes/MI_Teeth`, `Eyes/MI_Lashes`
  `Hair/<Hair>/SKM_<Hair>_<Sex>`, `MI_<Hair>`, `T_<Hair>_Baked` (Epic's picture of that hair for the scalp, where it has one)
  `Beards/<Beard>/SKM_<Beard>`, `MI_<Beard>_<n>`, `T_<Beard>_Baked`, `T_<Beard>_Mustache_Baked`
  `Brows/SKM_Brows_<Face>`, `MI_Brows_<Face>`       each face has the brows Epic's preset of it has
  `Pictures/T_<Hair|Beard|Face>_<Name>`             the small pictures on the buttons of the character's screen
                                                    (`CataclysmCharacterLookPanel.cpp`), 128 pixels square. Made only when the
                                                    part `Pictures` is named: every `T_*.png` of the work folder's `pictures`,
                                                    which `tools/player_body_film.py --buttons` cuts from a film of the game.
                                                    THAT FOLDER MUST HOLD THE PICTURES OF ALL KINDS: the part deletes the
                                                    whole `Pictures` folder first and brings in only what it finds, so a
                                                    folder with the new faces alone takes the hair's and the beards' away.
                                                    The screen shows a face's picture once its panel asks for `T_Face_`
                                                    (the branch of the 29 faces); until then a face is a number there.

A mesh of hair has, beside the four morph targets of the sliders, one for each other face of its sex (`Face_<Face>`): the three
skulls of a sex are not one shape, and the hair is laid on each.

NOT CHECKED HERE: how it looks. `tools/player_body_film.py --people` films that in the game.
"""
from __future__ import annotations

import json
import os
import pathlib
import re
import sys

try:
    import unreal
except ImportError:         # outside the editor only the plan below is of use
    unreal = None

ROOT = "/Game/PlayerBodies"
FOLDER = "CATACLYSM_PLAYER_BODIES"
#: The environment variable that names the folders of MADE a run makes anew, with commas; all of them when it is not set.
PARTS = "CATACLYSM_PLAYER_LOOKS_PARTS"
#: The environment variable that names the FACES a run makes the head's skin and the brows of, with commas: only theirs are taken
#: away and made, no body's skin and no eyes, and every other face's are left as they lie. For the faces that came after the six.
FACES_ONLY = "CATACLYSM_PLAYER_LOOKS_FACES"
#: With this set (to anything) a run makes nothing: it loads all that is made and says what is not whole (`whole`). It is for an
#: editor started WITHOUT the two plug-ins, which is what the owner's game and a package have.
ONLY_LOAD = "CATACLYSM_PLAYER_LOOKS_ONLY_LOAD"
#: The folders this script makes and takes away first. `Epic` is the copies of Epic's materials, made only when it is named and
#: in a run of its own: that run makes the card material again, and the others find both again by their paths.
MADE = ("Epic", "Skin", "Eyes", "Hair", "Beards", "Brows", "Pictures")
#: The folder of the work folder that holds the buttons' pictures, and the kinds a button's picture has.
PICTURES, PICTURE_KINDS = "pictures", ("Hair", "Beard", "Face")
#: What `generate_slider_bodies.py` makes: no file there may name a plug-in either, in any run.
SLIDERS = ("Man", "Woman", "Faces", "Grey", "Hands")
PLUGINS = ("MetaHumanCharacter", "MetaHumanCrowd")
#: THE LARGEST SIZE IN THE GAME OF A COPIED PICTURE, by a part of its path, the first that fits (the coordinator, 2026-12-31: a
#: person is 200 pixels high in play and about 1,000 in the creator): the skin of face and body and the hair's cards 2048,
#: everything else 1024; 0 would leave a picture as Epic made it. Only the setting: the file keeps Epic's picture, because the disk
#: does not matter and the graphics card and the package do. The pictures drawn for a face are 1024 wide as Epic's tool writes them.
LARGEST = (("/Optional/Grooms/", 2048), ("/Optional/BodyTextures/", 2048), ("/Lookdev_UHM/Skin/", 2048), ("/", 1024))
#: A PLUG-IN'S PATH AS A FILE OF THE ENGINE HOLDS IT: a name or a text that BEGINS with the plug-in's folder, so the byte before it is
#: the last of its length. A copy's own path, which has the plug-in's name in its middle, is not one.
NAMED = re.compile(rb"(?<=\x00)/(?:" + "|".join(PLUGINS).encode() + rb")/[A-Za-z0-9_/.\-]+")
SEXES = ("Man", "Woman")
#: The six faces, and the build each is (a preset of `bodies.json`, `generate_player_bodies.instances`): its pictures and numbers are that build's.
BUILD_OF = {"ManA": "ManLean", "ManB": "ManAthletic", "ManC": "ManHeavy", "WomanA": "WomanLean", "WomanB": "WomanAthletic", "WomanC": "WomanHeavy"}
#: The face whose body pictures a sex's body wears (the body of the sliders is drawn from that preset's).
BODY_OF = {"Man": "ManB", "Woman": "WomanB"}
TONE_VALUES = ("rbias", "gbias", "bbias", "rgain", "ggain", "bgain")
#: EPIC'S CARD MATERIAL, and where our copy of it with two wires added lies. Its two new numbers: how much of a hair's own colour is
#: seen in light that falls on it (Scatter, 0 in Epic's), and how much light comes through a card from behind (Backlit, 1 in Epic's).
#: A judgement, made on the trial's pictures (`metahuman_bodies.py --looks hair`) and then in the game's two lights.
CROWD_HAIR = "/MetaHumanCrowd/Materials/M_Hair_Instanced"
#: Epic's instance of it for cards on a skeletal mesh: an instance of our copy takes every number, colour and switch it has.
CROWD_CARDS = "/MetaHumanCrowd/Materials/MI_Hair_Cards_Actor"
OWN_HAIR = f"{ROOT}/Epic/M_PlayerHairCards"
#: Scatter is each hair colour's own (HAIR_COLOURS of `metahuman_bodies.py`); the copy's own is that of a brown.
SCATTER, BACKLIT = 0.1, 0.25
#: What a mesh of cards is in the game, which the copy of Epic's material must be compiled for (`cards_material`).
#: The folders whose meshes wear the copy: it is made again with the part `Epic`, and they after it.
CARD_PARTS = ("Hair", "Beards", "Brows")
USED_WITH = {"MATUSAGE_SKELETAL_MESH": "used_with_skeletal_mesh", "MATUSAGE_MORPH_TARGETS": "used_with_morph_targets"}
#: The inputs of the engine's hair shading the two numbers go to, as a node that makes material attributes names them: Scatter is
#: in Metallic's place, Backlit in the first custom data's, which that node calls ClearCoat.
WIRES = {"Scatter": ("Metallic", SCATTER), "Backlit": ("ClearCoat", BACKLIT)}
#: THE EIGHT EYE COLOURS: (Iris Primary Color Hue, Iris Primary Color Value, Secondary Hue, Secondary Value, Iris Global Saturation),
#: places in Epic's picture of iris colours. A judgement, made on that picture and then on the sheet of the eight, not derived.
EYE_COLOURS = {"DarkBrown": (0.86, 0.12, 0.92, 0.06, 1.2), "Brown": (0.78, 0.5, 0.86, 0.35, 1.25), "Hazel": (0.58, 0.55, 0.76, 0.5, 1.3),
               "Amber": (0.68, 0.78, 0.76, 0.6, 1.5), "Green": (0.46, 0.55, 0.52, 0.4, 1.3), "Grey": (0.15, 0.7, 0.25, 0.55, 0.08),
               "Blue": (0.18, 0.42, 0.1, 0.3, 1.8), "PaleBlue": (0.22, 0.92, 0.15, 0.7, 0.9)}
EYE_VALUES = ("Iris Primary Color Hue", "Iris Primary Color Value", "Iris Secondary Color Hue", "Iris Secondary Color Value", "Iris Global Saturation")
#: What the head's skin has in a place Epic's tool has painted no hair into, and the places a look's hair, beard and moustache are
#: painted into at run time (`CataclysmPlayerFigure.cpp`); the brows' place is the face's own and is set here.
NO_PAINT = "/MetaHumanCharacter/Lookdev_UHM/Skin/Textures/T_BakedGroomDefault"
PAINTED_AT_RUN_TIME = ("HairAttributeMap", "BeardAttributeMap", "MustacheAttributeMap")
GROOMS = "/MetaHumanCharacter/Optional/Grooms/GroomAssets"
BODY_PICTURES = "/MetaHumanCharacter/Optional/BodyTextures"
#: The two pictures of a groom's cards, by the ending of the asset's name, and the place each has in the card material.
CARD_PICTURES = {"Tangent-CoordU": "_CardsAtlas_Tangent", "Coverage-Depth-Seed": "_CardsAtlas_Attribute"}
#: Where each kind of groom lies under GROOMS, by how its name begins.
KINDS = {"Hair_": "Hair", "Beard_": "Beards", "Goatee_": "Beards", "Mustache_": "Mustaches", "Eyebrows_": "Eyebrows"}
#: What a head's skin draws of the chest under its neck from the build's own body, and the number that sets the whole skin's sheen:
#: both are the body's that the head stands on (`plan`). The chest's colour is the tone's and is given with it (`skin`).
CHESTS_OWN, CHESTS_NUMBERS = ("Cavity_Chest", "Normal_CHEST"), ("Roughness Global Multiply",)
#: What a picture of paint that is brought in from a file takes from Epic's own, so that the skin's sampler reads it as it reads that.
PAINT_SETTINGS = ("srgb", "compression_settings", "virtual_texture_streaming", "lod_group", "filter")
#: The beard that is paint in the skin alone (`player_hair.PAINTED_BEARDS`, the same table).
PAINTED_BEARDS = {"Stubble": ("Beard_M_Stubble", "Mustache_M_Stubble")}
#: Grooms Epic made no picture for the skin of, and the groom whose picture lies under them instead (`generate_player_bodies.UNDER`).
UNDER = {"Beard_L_Full": "Beard_M_Stubble", "Mustache_L_Full": "Mustache_M_Stubble"}
#: THE SIX PEOPLE OF THE FIRST SHEET, by their faces: (height in cm, weight, muscle, hair, hair colour, beard, skin tone, eye colour).
#: Every face once, each at another place of the sliders and with another hair, hair colour, skin and eyes; the third man has the
#: shortest hair that is cards (`S_BrushCut`) and the beard. `People` in `CataclysmPlayerBodies.cpp` is the same table.
PEOPLE = {"ManA": (186, -0.4, 0.2, "S_PulledBack", "DarkBlond", None, "Tone2", "Blue"), "ManB": (180, 0.0, 0.8, "S_CurlyFade", "Black", None, "Tone8", "DarkBrown"),
          "ManC": (174, 0.8, 0.3, "S_BrushCut", "Brown", "LongFull", "Tone4", "Hazel"), "WomanA": (170, -0.5, 0.0, "M_BobStraight", "Red", None, "Tone1", "Green"),
          "WomanB": (177, 0.0, 0.6, "S_Updo", "Blond", None, "Tone3", "Grey"), "WomanC": (164, 0.7, -0.3, "M_TwistedBraids", "SoftBlack", None, "Tone5", "Brown")}
#: How much darker than the cards the paint under them is told to be, and the brows than the hair, and how light brows are at the
#: most: `PaintDarker`, `BrowsDarker` and `BrowsAtLeast` of `CataclysmPlayerFigure.cpp`.
PAINT_DARKER, BROWS_DARKER, BROWS_AT_LEAST, BROWS_AT_MOST = 0.1, 0.12, 0.55, 0.96
#: TRIED AND LEFT OUT (2026-12-31): the skin's own value `Basecolor Hair Mask Hair Multiply` at 0.6 in place of the tool's 0.87 made a
#: buzz cut, which is paint alone, no darker that one could see. It still reads as a shaved head with a shadow of stubble.
#: The material places of a mesh of cards as `tools/models/player_hair.py` names them.
CARD_PLACES = ("PlayerCards0", "PlayerCards1")


def names_a_plugin(folder: pathlib.Path) -> dict:
    """{file under `folder`, with forward slashes: the paths of the two plug-ins it names}, for every file that names one. A file
    that names one cannot be loaded whole where the plug-ins are off: its material, parent or picture is not there."""
    found = {}
    for file in sorted(pathlib.Path(folder).rglob("*.uasset")):
        names = sorted({name.decode("ascii") for name in NAMED.findall(file.read_bytes())})
        if names:
            found[file.relative_to(folder).as_posix()] = names
    return found


def largest(package: str) -> int:
    """The largest size in the game of the copied picture `package`; 0 leaves it as Epic made it (LARGEST)."""
    return next(most for part, most in LARGEST if part in package)


def limited(folder: pathlib.Path) -> dict:
    """Sets the largest size in the game on every copied picture under `folder` (the copies' folder on the disk) that may be drawn
    larger, and answers {its name: the largest it is drawn}. The file keeps Epic's picture whole; what the game and a package hold
    of it is no larger than that. A picture that is smaller anyway is told the same and is not changed by it: in a run without a
    window the editor answers 0 for a picture's size until it has built it, so the size is not asked."""
    said = {}
    for file in sorted(folder.rglob("*.uasset")):
        package = f"{ROOT}/Epic/{file.relative_to(folder).with_suffix('').as_posix()}"
        most = largest(package)
        made = unreal.load_asset(package) if most else None
        if isinstance(made, unreal.Texture2D) and not 0 < made.get_editor_property("max_texture_size") <= most:
            made.set_editor_property("max_texture_size", most)
            unreal.EditorAssetLibrary.save_loaded_asset(made, only_if_is_dirty=False)
            said[made.get_name()] = most
    return said


def copied(wanted: dict) -> tuple[set, set]:
    """(the packages of the two plug-ins the finished looks use, the folders of the grooms whose picture for the skin they use):
    `wanted` is `plan`'s answer. `PARENTS` of `generate_player_bodies.py` and what they need come on top, in the editor."""
    packages, grooms = {CROWD_HAIR, CROWD_CARDS, NO_PAINT}, set()
    for kind in ("skins", "eyes", "plain"):
        for here in wanted[kind].values():
            packages.update(found[1] for found in here["pictures"].values() if found[0] == "asset")
            grooms.update(found[1] for found in here["pictures"].values() if found[0] == "groom")
    for here in wanted["meshes"].values():
        packages.update(f"{groom_folder(groom)}/{groom}{ending}" for groom in here["grooms"] for ending in CARD_PICTURES.values())
    return packages, grooms


def skin(base: dict, tones: dict, tone: str, pictures: pathlib.Path, body: bool) -> dict:
    """What an instance of a head's or a body's skin is given in one tone: `base` is that instance as `generate_player_bodies.instances`
    describes it for the face's build, `tones` what `metahuman_bodies.py --looks skins` wrote of the face. THE TONE IS EPIC'S: the six
    numbers its tool gave both materials, the body's colour picture, the chest's under the head's neck, and for a head the face's
    colour picture as the tool drew it in that tone."""
    here, first = tones[tone], next(one for one in tones.values() if one["first"])
    part = "body" if body else "head"
    made = {"kind": base["kind"], "numbers": dict(base["numbers"]), "colours": dict(base["colours"]), "pictures": dict(base["pictures"])}
    made["numbers"].update({value: float(here[part][value]) for value in TONE_VALUES})
    # A PICTURE THE TOOL CHANGED WITH THE TONE: the first tone holds every picture's name, each other one those that differ from it.
    # The body's own colour picture, and under a head's neck the chest's: Epic has two of each, one for the lighter half of its field.
    value = "Basecolor" if body else "Color_CHEST"
    made["pictures"][value] = ("asset", f"{BODY_PICTURES}/{here[f'{part} pictures'].get(value, first[f'{part} pictures'][value])}")
    if not body:
        made["pictures"]["Basecolor"] = ("file", pictures / here["file"], True)
        for value in PAINTED_AT_RUN_TIME:
            if value in made["pictures"]:
                made["pictures"][value] = ("asset", NO_PAINT)
    return made


def eye(base: dict, colour: str) -> dict:
    """An eye's instance in one colour: the build's eye with the iris at another place of Epic's picture of iris colours."""
    made = {"kind": base["kind"], "numbers": dict(base["numbers"]), "colours": dict(base["colours"]), "pictures": dict(base["pictures"])}
    made["numbers"].update(dict(zip(EYE_VALUES, EYE_COLOURS[colour], strict=True)))
    made["numbers"]["Iris Color Blend Switch"] = 1.0
    made["colours"]["Iris Color Multiply"] = (1.0, 1.0, 1.0, 1.0)
    return made


def button_pictures(folder: pathlib.Path) -> dict:
    """{asset: file} of the buttons' pictures in the work folder: every `T_<Hair|Beard|Face>_<Name>.png` of its `pictures`."""
    return {f"{ROOT}/Pictures/{file.stem}": file for file in sorted((folder / PICTURES).glob("T_*.png")) if file.stem.split("_")[1] in PICTURE_KINDS}


def groom_folder(groom: str) -> str:
    """Where a groom of Epic's lies in the plug-in."""
    return f"{GROOMS}/{next(folder for begins, folder in KINDS.items() if groom.startswith(begins))}/{groom}"


def plan(folder: pathlib.Path, numbers: dict, skins: dict, hair: dict, instances, faces: tuple | None = None) -> dict:
    """What is made of what, as names only: {"skins": {asset: what it is given}, "eyes": {...}, "plain": {...}, "meshes": {asset:
    {"files", "grooms": the groom of each material place}}, "missing": [files that are not there]}. `instances` is
    `generate_player_bodies.instances`. With `faces`, the head's skin and the brows of those faces alone, and no body's skin or eyes.

    A FACE THAT IS NONE OF THE SIX BUILDS (`numbers["faces"]`, what `metahuman_bodies.py --looks skins` wrote of it in `faces.json`)
    has its own pictures (normal, cavity, the six Epic's face rig fades in) and its own numbers, in the form a build has them; every
    picture of Epic's is the one the head of its sex's body wears, because our copies hold those, and the paint of its brows is that
    of the brows laid on it (`player_hair.BROWS`)."""
    textures, game, pictures = folder / "textures", folder / "game", folder / "looks" / "skins"
    made = {"skins": {}, "eyes": {}, "plain": {}, "meshes": {}}
    of = {face: instances(build, numbers, {}, textures) for face, build in BUILD_OF.items()}
    more, lacking = numbers.get("faces", {}), {}
    for face in more.get("textures", {}):
        own = instances(face, {"textures": more["textures"], "files": more.get("files", [])}, {}, folder / "looks" / "textures")
        first = of[BODY_OF["Woman" if face.startswith("Woman") else "Man"]]
        epics = first[next(name for name in first if name.endswith("_Head"))]["pictures"]
        head = own[f"MI_{face}_Head"]
        # NO FILE OF THE BODY'S HEAD IS TAKEN: that is another face's normal, cavity and folds. A picture the face's own run did not
        # write is left to the material's own, and `made["not its own"]` names it.
        its_own = {value: found for value, found in head["pictures"].items() if found[0] == "file"}
        lacking[face] = sorted(value for value, found in epics.items() if found[0] == "file" and value not in its_own)
        head["pictures"] = {**{value: found for value, found in epics.items() if found[0] != "file"}, **its_own}
        if hair.get("brows", {}).get(face, {}).get("grooms"):
            head["pictures"]["EyebrowsAttributeMap"] = ("groom", f"{GROOMS}/Eyebrows/{hair['brows'][face]['grooms'][0]}")
        of[face] = own
    for face in (face for face in of if faces is None or face in faces):
        build = BUILD_OF.get(face, face)
        # THE CHEST UNDER A HEAD'S NECK IS THE BODY'S OWN: the head's mesh ends on the upper chest, and there it draws the chest's
        # folds and pores from pictures of its own build's body. The body every face of a sex stands on is one build's, so a head of
        # another build drew another chest down to its edge: a line across the chest of two of the first three men, with another
        # sheen above it. So every head takes those pictures, and the skin's roughness, from the build whose body it stands on.
        bodys = of[BODY_OF["Woman" if face.startswith("Woman") else "Man"]]
        bodys_head = bodys[next(name for name in bodys if name.endswith("_Head"))]
        for tone in skins[face]["tones"]:
            head = skin(of[face][f"MI_{build}_Head"], skins[face]["tones"], tone, pictures, False)
            head["pictures"].update({value: bodys_head["pictures"][value] for value in CHESTS_OWN if value in bodys_head["pictures"]})
            head["numbers"].update({value: bodys_head["numbers"][value] for value in CHESTS_NUMBERS if value in bodys_head["numbers"]})
            made["skins"][f"{ROOT}/Skin/{face}/MI_{face}_Head_{tone}"] = head
    for sex, face in BODY_OF.items() if faces is None else ():
        for tone in skins[face]["tones"]:
            made["skins"][f"{ROOT}/Skin/{sex}/MI_{sex}_Body_{tone}"] = skin(of[face][f"MI_{BUILD_OF[face]}_Body"], skins[face]["tones"], tone, pictures, True)
    first = of[BODY_OF["Man"]]
    for colour in EYE_COLOURS if faces is None else ():
        for side in ("EyeLeft", "EyeRight"):
            made["eyes"][f"{ROOT}/Eyes/MI_{side}_{colour}"] = eye(first[f"MI_{BUILD_OF[BODY_OF['Man']]}_{side}"], colour)
    for kind in ("Teeth", "Lashes") if faces is None else ():
        made["plain"][f"{ROOT}/Eyes/MI_{kind}"] = first[f"MI_{BUILD_OF[BODY_OF['Man']]}_{kind}"]
    for name, sexes in hair.get("hair", {}).items():
        for sex, here in sexes.items():
            made["meshes"][f"{ROOT}/Hair/{name}/SKM_{name}_{sex}"] = {"files": [game / "Hair" / name / file for file in here["files"]], "grooms": here["grooms"], "wears": f"MI_{name}"}
    for name, here in hair.get("beards", {}).items():
        made["meshes"][f"{ROOT}/Beards/{name}/SKM_{name}"] = {"files": [game / "Beards" / name / file for file in here["files"]], "grooms": here["grooms"], "wears": f"MI_{name}"}
    for face, here in hair.get("brows", {}).items():
        if faces is not None and face not in faces:
            continue
        made["meshes"][f"{ROOT}/Brows/SKM_Brows_{face}"] = {"files": [game / "Brows" / file for file in here["files"]], "grooms": here["grooms"], "wears": f"MI_Brows_{face}"}
    files = [file for here in made["meshes"].values() for file in here["files"]]
    files += [found[1] for kind in ("skins", "eyes", "plain") for wanted in made[kind].values() for found in wanted["pictures"].values() if found[0] == "file"]
    made["missing"] = sorted({str(file) for file in files if not pathlib.Path(file).is_file()})
    made["not its own"] = {face: values for face, values in lacking.items() if values and (faces is None or face in faces)}
    return made


# ------------------------------------------------------------------------------------------------ in the editor


def cards_material(of: str, path: str = OWN_HAIR, anew: bool = True) -> tuple:
    """(the copy of Epic's card material `of` with Scatter and Backlit as numbers, what was done as sentences). The copy is made
    anew, unless `anew` is off and it is there and fit: a run that makes one folder of cards again must leave the others their material.

    The graph ends in one wire of material attributes. That wire is taken apart and put together again, every attribute as it
    was but the two, which come from the two numbers. Nothing else of Epic's graph is touched."""
    library, assets = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
    if assets.does_asset_exist(path):
        kept = None if anew else unreal.load_asset(path)
        if kept and all(kept.get_editor_property(flag) for flag in USED_WITH.values()) and set(WIRES) <= {str(name) for name in library.get_scalar_parameter_names(kept)}:
            return kept, {"kept as it was": path}
        if not anew:
            raise RuntimeError(f"{path} is there and is not the copy this script makes: make the part Epic again, and {CARD_PARTS} after it")
        assets.delete_asset(path)
    copy = assets.duplicate_asset(of, path)
    if not copy:
        raise RuntimeError(f"{of} could not be copied to {path}: the part Epic of this script makes it")
    whole = unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES
    last, out = library.get_material_property_input_node(copy, whole), str(library.get_material_property_input_node_output_name(copy, whole))
    if not last:
        raise RuntimeError(f"{of} does not end in one wire of material attributes any more")
    apart = library.create_material_expression(copy, unreal.MaterialExpressionBreakMaterialAttributes, 1200, 0)
    again = library.create_material_expression(copy, unreal.MaterialExpressionMakeMaterialAttributes, 1700, 0)
    names = [str(name) for name in library.get_material_expression_input_names(again)]
    places = {place for place, _ in WIRES.values()}
    if not places <= set(names) or not library.connect_material_expressions(last, out, apart, ""):
        raise RuntimeError(f"the attributes could not be taken apart: the node that makes them has {names}")
    passed = [name for name in names if name not in places and library.connect_material_expressions(apart, name, again, name)]
    for title, (place, number) in WIRES.items():
        value = library.create_material_expression(copy, unreal.MaterialExpressionScalarParameter, 1400, 400 + 120 * len(place))
        value.set_editor_property("parameter_name", title)
        value.set_editor_property("default_value", number)
        if not library.connect_material_expressions(value, "", again, place):
            raise RuntimeError(f"{title} could not be given to {place}")
    if not library.connect_material_property(again, "", whole):
        raise RuntimeError("the attributes could not be given back to the material")
    # WHAT THE CARDS ARE DRAWN ON: a mesh on a skeleton, moved by morph targets (the sliders' ends and each other face). Epic's
    # material is for meshes that stand still. Without these two the game draws the engine's grey default in its place and says so
    # only in its log ("missing usage flag MorphTargets"); the editor sets them by itself, so a look there showed nothing wrong.
    for usage, flag in USED_WITH.items():
        library.set_material_usage(copy, getattr(unreal.MaterialUsage, usage))
        if not copy.get_editor_property(flag):
            raise RuntimeError(f"the copy could not be told that it is drawn with {usage}: {flag} is still off")
    library.recompile_material(copy)
    left = sorted(set(names) - places - set(passed))
    # THE SHADING MUST STILL BE HAIR'S, and what the cards are cut by, lit by and turned by must have come through.
    for needed in ("BaseColor", "Roughness", "Specular", "OpacityMask", "Tangent", "PixelDepthOffset", "ShadingModel"):
        if needed not in passed:
            raise RuntimeError(f"{needed} did not come through the copy: passed {passed}")
    return copy, {"copy of": of, "numbers added": {title: place for title, (place, _) in WIRES.items()}, "attributes passed": len(passed), "not passed": left}


def cards_instance(name: str, folder: str, parent, like, pictures: dict, numbers: dict | None = None):
    """An instance of our copy for one hair's cards: every number, colour and switch of Epic's own instance for cards
    (`like`, our copy of CROWD_CARDS), the hair's two card pictures, and `numbers` over them."""
    library = unreal.MaterialEditingLibrary
    if not like:
        raise RuntimeError(f"the copy of {CROWD_CARDS} is not there: the part Epic of this script makes it")
    made = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    if made is None:
        raise RuntimeError(f"could not create {folder}/{name}")
    library.set_material_instance_parent(made, parent)
    for value in library.get_scalar_parameter_names(like):
        library.set_material_instance_scalar_parameter_value(made, value, library.get_material_instance_scalar_parameter_value(like, value))
    for value in library.get_vector_parameter_names(like):
        library.set_material_instance_vector_parameter_value(made, value, library.get_material_instance_vector_parameter_value(like, value))
    for value in library.get_static_switch_parameter_names(like):
        library.set_material_instance_static_switch_parameter_value(made, value, library.get_material_instance_static_switch_parameter_value(like, value))
    for value, picture in pictures.items():
        if picture is None or not library.set_material_instance_texture_parameter_value(made, value, picture):
            raise RuntimeError(f"{name}: the picture {value} was not set")
    for value, number in (numbers or {}).items():
        if not library.set_material_instance_scalar_parameter_value(made, value, number):
            raise RuntimeError(f"{name}: the number {value} was not set")
    library.update_material_instance(made)
    return made


def paint_of(bodies, groom: str, folder: str, name: str, pictures: pathlib.Path) -> str | None:
    """Epic's picture of a groom for the skin under it, as `folder/name` where the game finds it by the look's own name; None when
    Epic made none of that groom (a hair of cards alone lies on bare skin). It is brought in from the file
    `metahuman_bodies.py --looks grooms` wrote of it, a quarter as wide as Epic's, with the settings of Epic's own: a copy of
    Epic's asset was 33 MB for each of 22 hairstyles."""
    under = UNDER.get(groom, groom)
    found = bodies.baked_in(groom_folder(under))
    if len(found) != 1:
        return None
    like, file = unreal.load_asset(found[0].split(".")[0]), pictures / f"{under}.png"
    if not like or not file.is_file():
        raise RuntimeError(f"{file} is not there, the paint under {under}: tools/metahuman_bodies.py --looks grooms writes it")
    made = bodies.bring(file, name, folder)
    for setting in PAINT_SETTINGS:
        made.set_editor_property(setting, like.get_editor_property(setting))
    unreal.EditorAssetLibrary.save_loaded_asset(made, only_if_is_dirty=False)
    return made.get_path_name()


def whole() -> int:
    """Loads everything under ROOT and stops with a list of what is not whole: an asset that does not load, an instance without a
    parent or without a material at its root, a picture value that is empty, a mesh with an empty material place. In an editor
    started without the two plug-ins this is what the game has."""
    import generate_effect_materials as fx
    import generate_player_bodies as bodies

    library, materials, registry = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary, unreal.AssetRegistryHelpers.get_asset_registry()
    mounted = [plugin for plugin in PLUGINS if registry.get_assets_by_path(f"/{plugin}", recursive=True)]
    wrong, count = [], {}
    for asset in sorted(str(one).split(".")[0] for one in library.list_assets(ROOT, recursive=True, include_folder=False)):
        made = unreal.load_asset(asset)
        kind = type(made).__name__
        count[kind] = count.get(kind, 0) + 1
        if made is None:
            wrong.append(f"{asset} does not load")
        elif isinstance(made, unreal.MaterialInstanceConstant):
            if not made.get_editor_property("parent") or not made.get_base_material():
                wrong.append(f"{asset} has no parent or no material at its root")
            else:
                wrong += [f"{asset}: the picture {value} is empty" for value in materials.get_texture_parameter_names(made)
                          if materials.get_material_instance_texture_parameter_value(made, value) is None]
        elif isinstance(made, unreal.SkeletalMesh):
            wrong += [f"{asset}: the place {place.get_editor_property('material_slot_name')} has no material" for place in made.get_editor_property("materials")
                      if place.get_editor_property("material_interface") is None]
    bodies.say("looks:", "loaded", json.dumps(count), "with the plug-ins" if mounted else "WITHOUT the plug-ins", "; not whole:", len(wrong))
    if wrong:
        fx.stop(f"PLAYER BODIES: {len(wrong)} of the looks are not whole {'with' if mounted else 'without'} the plug-ins: {wrong[:20]}")
    return 0


def build() -> int:
    import generate_effect_materials as fx
    import generate_player_bodies as bodies

    if os.environ.get(ONLY_LOAD):
        return whole()

    def say(*words) -> None:
        bodies.say("looks:", *words)

    folder = pathlib.Path(os.environ.get(FOLDER, ""))
    needed = {name: folder / where for name, where in (("numbers", "bodies.json"), ("skins", "looks/skins.json"), ("hair", "game/hair.json"))}
    if not all(file.is_file() for file in needed.values()):
        fx.stop(f"PLAYER BODIES: {FOLDER} must name the folder that holds {sorted(str(file) for file in needed.values())}")
    read = {name: json.loads(file.read_text(encoding="utf-8")) for name, file in needed.items()}
    if (folder / "looks" / "faces.json").is_file():       # the faces that are none of the six builds (`plan`)
        read["numbers"]["faces"] = json.loads((folder / "looks" / "faces.json").read_text(encoding="utf-8"))
    faces = tuple(one for one in os.environ.get(FACES_ONLY, "").split(",") if one) or None
    wanted = plan(folder, read["numbers"], read["skins"], read["hair"], bodies.instances, faces)
    if faces and (unknown := [face for face in faces if not any(asset.startswith(f"{ROOT}/Skin/{face}/") for asset in wanted["skins"])]):
        fx.stop(f"PLAYER BODIES: {FACES_ONLY} names {unknown}, of which {folder} holds no skin: neither a build nor a face of faces.json")
    if wanted["not its own"]:
        say("PICTURES A FACE'S OWN RUN DID NOT WRITE, left to the material's own:", json.dumps(wanted["not its own"]))
    if wanted["missing"] or read["hair"].get("outside the limits") is None:
        fx.stop(f"PLAYER BODIES: these files are missing: {wanted['missing']}; or the hair's run did not end")
    library = unreal.EditorAssetLibrary
    # A RUN MAY MAKE SOME OF THE FOLDERS ONLY (PARTS, their names with commas): each is made anew whole, the others are left.
    parts = tuple(one for one in os.environ.get(PARTS, "").split(",") if one) or MADE[1:-1]
    if not set(parts) <= set(MADE) or ("Epic" in parts and len(parts) > 1):
        fx.stop(f"PLAYER BODIES: {PARTS} names {parts}; the folders are {MADE}, and Epic is made in a run of its own, before the others: "
                "the editor does not read a file again that it has loaded, and the others load the copies")
    # WHAT REFERS TO THE COPIES GOES BEFORE THEM, and the card material with the copies it is made of.
    # OF SOME FACES ALONE (FACES_ONLY) only their own skins and brows go: every other face's lie where they are.
    gone = [f"{ROOT}/{name}" for name in parts if name != "Epic" and not (faces and name in ("Skin", "Brows"))]
    gone += [f"{ROOT}/Skin/{face}" for face in faces or () if "Skin" in parts]
    for one in gone:
        if library.does_directory_exist(one):
            library.delete_directory(one)
    for one in (f"{ROOT}/Brows/{name}_Brows_{face}" for face in faces or () for name in ("SKM", "MI") if "Brows" in parts):
        if library.does_asset_exist(one):
            library.delete_asset(one)
    report = {"parts": list(parts), "instances": {}, "meshes": {}, "paint": {}}
    if "Pictures" in parts:
        found = button_pictures(folder)
        if not found:
            fx.stop(f"PLAYER BODIES: {folder / PICTURES} holds no picture of a button; tools/player_body_film.py --buttons cuts them")
        for asset, file in found.items():
            path, _, name = asset.rpartition("/")
            made = bodies.bring(file, name, path)
            # A PICTURE OF THE INTERFACE: drawn as it is, at its own size, never smaller and never loaded late.
            made.set_editor_property("srgb", True)
            made.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
            made.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
            made.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
            made.set_editor_property("never_stream", True)
            library.save_loaded_asset(made, only_if_is_dirty=False)
        report["pictures"] = sorted(found)
        say(len(found), "pictures of buttons:", json.dumps({kind: len([one for one in found if f"/T_{kind}_" in one]) for kind in PICTURE_KINDS}))
    if "Epic" in parts:
        (pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / (OWN_HAIR.removeprefix("/Game/") + ".uasset")).unlink(missing_ok=True)
        packages, grooms = copied(wanted)
        packages |= {one.split(".")[0] for groom in grooms for one in bodies.baked_in(groom)} | set(bodies.PARENTS.values())
        report["copies"] = bodies.copies(fx, packages)
        say("the copies:", json.dumps(report["copies"]))
        report["drawn smaller"] = limited(pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / f"{ROOT.removeprefix('/Game/')}/Epic")
        say(len(report["drawn smaller"]), "copied pictures are told the largest size the game draws them:",
            json.dumps({most: len([one for one in report["drawn smaller"].values() if one == most]) for most in sorted(set(report["drawn smaller"].values()))}))
    parents = {kind: unreal.load_asset(bodies.at(path, True)) for kind, path in bodies.PARENTS.items()}
    skeleton = unreal.load_asset(bodies.PLAYER + "Meshes/SK_Mannequin")
    if not skeleton or not all(parents.values()):
        fx.stop(f"PLAYER BODIES: the player's skeleton or one of our copies of Epic's materials is not there: "
                f"{sorted(kind for kind, one in parents.items() if not one)}. The part Epic of this script makes the copies.")
    brought = {}
    for kind, part in (("skins", "Skin"), ("eyes", "Eyes"), ("plain", "Eyes")):
        for asset, here in wanted[kind].items() if part in parts else ():
            path, _, name = asset.rpartition("/")
            report["instances"][asset] = bodies.instance(name, path, parents[here["kind"]], here, True, brought)[1]
    say(len(report["instances"]), "instances of Epic's materials")
    cards = None
    if "Epic" in parts:
        cards, report["cards"] = cards_material(bodies.at(CROWD_HAIR, True))
        library.save_loaded_asset(cards, only_if_is_dirty=False)
        say("the card material:", json.dumps(report["cards"]))
    like = unreal.load_asset(bodies.at(CROWD_CARDS, True))
    for asset, here in wanted["meshes"].items():
        path, _, name = asset.rpartition("/")
        if path.removeprefix(ROOT + "/").split("/")[0] not in parts:
            continue
        if cards is None:
            cards, report["cards"] = cards_material(bodies.at(CROWD_HAIR, True), anew=False)
            say("the card material:", json.dumps(report["cards"]))
        wears = {}
        for number, groom in enumerate(here["grooms"]):
            found = {value: unreal.load_asset(bodies.at(f"{groom_folder(groom)}/{groom}{ending}", True)) for value, ending in CARD_PICTURES.items()}
            if not all(found.values()):
                fx.stop(f"PLAYER BODIES: our copies of {groom}'s card pictures are not under {bodies.at(groom_folder(groom), True)}: {found}. "
                        "The part Epic of this script makes them.")
            title = f"{here['wears']}_{number}" if len(here["grooms"]) > 1 else here["wears"]
            if not library.does_asset_exist(f"{path}/{title}"):
                library.save_loaded_asset(cards_instance(title, path, cards, like, found), only_if_is_dirty=False)
            wears[CARD_PLACES[number]] = unreal.load_asset(f"{path}/{title}")
        report["meshes"][asset] = bodies.mesh(name, path, here["files"], skeleton, None, lambda place, wears=wears: next((one for ending, one in wears.items() if ending in place), None), morphs=True)
        say(name, json.dumps(report["meshes"][asset]))
    # THE PAINT UNDER A HAIR, by the look's own names: every hairstyle of Epic's that has such a picture, with cards over it or not.
    if "Hair" in parts:
        unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([f"{GROOMS}/Hair"], force_rescan=True)
        for groom in sorted({str(one).split(".")[0].rsplit("/", 2)[-2] for one in library.list_assets(f"{GROOMS}/Hair", recursive=True, include_folder=False) if str(one).split(".")[0].endswith("_baked")}):
            name = groom.removeprefix("Hair_")
            report["paint"][name] = paint_of(bodies, groom, f"{ROOT}/Hair/{name}", f"T_{name}_Baked", folder / "looks" / "paint")
    for name, grooms in [*((name, here["grooms"]) for name, here in read["hair"].get("beards", {}).items()), *PAINTED_BEARDS.items()] if "Beards" in parts else ():
        for groom in grooms:
            title = f"T_{name}_Mustache_Baked" if groom.startswith("Mustache_") else f"T_{name}_Baked"
            report["paint"][title] = paint_of(bodies, groom, f"{ROOT}/Beards/{name}", title, folder / "looks" / "paint")
    say("paint under hair:", json.dumps(report["paint"]))
    # NOTHING OF IT MAY NAME A PLUG-IN: the files are read as they lie on the disk now. What this run made, the copies and the
    # sliders' bodies stop the run; another folder (one this run did not make) is said.
    content = pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / ROOT.removeprefix("/Game/")
    named = names_a_plugin(content)
    mine = {file: names for file, names in named.items() if file.split("/")[0] in (*parts, "Epic", *SLIDERS)}
    report["name a plug-in"] = {"of this run": mine, "others, by folder": sorted({file.split("/")[0] for file in named if file not in mine})}
    (folder / "game" / f"engine_looks_{'_'.join(parts)}.json").write_text(json.dumps(report, indent=1), encoding="utf-8")
    say("files that name a plug-in:", len(mine), "of this run; other folders:", json.dumps(report["name a plug-in"]["others, by folder"]))
    if mine:
        fx.stop(f"PLAYER BODIES: {len(mine)} files of this run still name a plug-in's path, so they are grey where the plug-ins are off: "
                + json.dumps(dict(list(mine.items())[:12])))
    say("done:", len(report["instances"]), "instances,", len(report["meshes"]), "meshes of cards,", len([one for one in report["paint"].values() if one]), "pictures of paint")
    return 0


if __name__ == "__main__" and unreal is None:
    if len(sys.argv) != 3 or sys.argv[1] != "--check":
        sys.exit("python tools/generate_player_looks.py --check <game/Content/PlayerBodies>: which files there name a plug-in's path")
    left = names_a_plugin(pathlib.Path(sys.argv[2]))
    for file, names in left.items():
        print(f"{file}: {len(names)} paths, first {names[0]}")
    print(f"{len(left)} files under {sys.argv[2]} name a path of {' or '.join(PLUGINS)}." + (" They are grey where the plug-ins are off." if left else ""))
    sys.exit(1 if left else 0)

if __name__ == "__main__" and unreal is not None:
    sys.path.insert(0, str(pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).parent / "tools"))
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"PLAYER BODIES: making the looks raised: {error}")
        sys.exit(1)
