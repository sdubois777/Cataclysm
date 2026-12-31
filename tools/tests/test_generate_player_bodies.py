"""What tools/generate_player_bodies.py, the library the scripts of the player's bodies and looks import, and tools/player_body_film.py
decide before Unreal is started, and that the places which name the same things (Blender, the import, the game) use the same names.

Unreal is not started. NOTHING IN THIS FILE SAYS THAT THE IMPORT WORKS, THAT A MATERIAL COMPILES OR HOW A BODY MOVES: the import scripts
check the first two in the editor, and the film measures the third.
"""

from __future__ import annotations

import pathlib
import re
import runpy
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "tools" / "models"))

import generate_player_bodies as made  # noqa: E402
import generate_player_looks as looks  # noqa: E402
import player_bodies as blender  # noqa: E402
import player_body_film as film  # noqa: E402
import player_body_sums as sums  # noqa: E402

GAME = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmPlayerBodies.cpp").read_text(encoding="utf-8")
HEADER = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmPlayerBodies.h").read_text(encoding="utf-8")
EDITOR = (REPO_ROOT / "game" / "Source" / "CataclysmEditor" / "CataclysmBodyAuthoring.h").read_text(encoding="utf-8")
SCRIPT = (REPO_ROOT / "tools" / "generate_player_bodies.py").read_text(encoding="utf-8")
#: The two scripts that make something with the library.
USERS = {name: (REPO_ROOT / "tools" / f"{name}.py").read_text(encoding="utf-8") for name in ("generate_player_looks", "generate_slider_bodies")}


MESSY = "/MetaHumanCharacter/Optional/Grooms/GroomAssets/Hair/Hair_S_Test"


def what_was_worn(build: str = "ManHeavy", hair=("Hair", "Beard")) -> tuple[dict, dict]:
    """What `bodies.json` says one build's live character wore, and the grooms whose cards it has: what `instances` is given."""
    wore = {"Body body_shader_shader": {"textures": {"Basecolor": "T_Skin_Body_BC.png"}, "values": {"Roughness": 0.5, "Tint": "[1.0, 0.9, 0.8, 1.0]"}},
            "Face head_shader_shader": {"textures": {"Basecolor": f"{build}_Face_Basecolor.png", "Normal": f"{build}_Face_Normal.png", "Micro": "T_Micro.png",
                                                     "HairAttributeMap": "T_BakedGroomDefault.png", "EyebrowsAttributeMap": "T_BakedGroomDefault.png"},
                                        "values": {"HairMelanin": 0.5, "EyebrowsMelanin": 1.0, "HairDyeColor": [1.0, 1.0, 1.0, 1.0]}},
            "Face eyeLeft_shader_shader": {"textures": {"Iris": "T_Iris.png"}, "values": {"Iris Size": 0.53}},
            "Face eyeRight_shader_shader": {"textures": {"Iris": "T_Iris.png"}, "values": {"Iris Size": 0.53}},
            "Face teeth_shader_shader": {"textures": {}, "values": {"Yellow": 0.1}},
            "Face eyelashes_shader_shader": {"textures": {"Texture": "T_Lashes_Far.png"}, "values": {"Opacity": 0.0}},
            "Face eyelashes_HiLOD_shader_shader": {"textures": {"Texture": "T_Lashes_Fine.png"}, "values": {"Opacity": 1.0}},
            "Face eyeshell_shader_shader": {"textures": {}, "values": {"Depth": 1.0}}}
    epic = ["T_Skin_Body_BC", "T_Micro", "T_BakedGroomDefault", "T_Iris", "T_Lashes_Fine", "T_Lashes_Far"]
    files = [{"file": f"{name}.png", "way": "its source", "colour": name.endswith("BC"), "engine": f"/MetaHumanCharacter/Textures/{name}.{name}"} for name in epic]
    files += [{"file": f"{build}_Face_Basecolor.png", "way": "drawn", "colour": True, "engine": "/Engine/Transient.Basecolor_1"},
              {"file": f"{build}_Face_Normal.png", "way": "drawn", "colour": False, "engine": "/Engine/Transient.Normal_1"}]
    grooms = {}
    for slot in hair:
        files += [{"file": f"{slot}_S_Test_CardsAtlas_{kind}.png", "way": "its source", "colour": False,
                   "engine": f"/MetaHumanCharacter/Optional/Grooms/GroomAssets/{slot}/{slot}_S_Test/{slot}_S_Test_CardsAtlas_{kind}.x"} for kind in ("Tangent", "Attribute")]
        grooms[f"{slot}_S_Test"] = {"materials": {f"MI_WI_{slot}_S_Test_{slot}": {"hairMelanin": 0.1, "Scraggle": 0.15},
                                                 f"MI_WI_{slot}_S_Test_{slot}_Cards": {"hairMelanin": 0.8, "hairRedness": 0.25, "HairRoughness": 0.37, "WhiteAmount": 0.0,
                                                                                      "LightAmount": 0.5, "hairDye": [1.0, 0.9, 0.8, 1.0], "OpacityNear": 2.0}}}
    numbers = {"textures": {build: wore}, "files": files, "hair": grooms,
               "builds": {build: {"worn": {"Hair": "Hair_S_Test", "Eyebrows": "Eyebrows_M_Test", "Beard": "Beard_L_Full", "Eyelashes": "Eyelashes_S_Test"}}}}
    return numbers, {slot: f"{slot}_S_Test" for slot in hair}


def test_every_place_the_live_character_wore_something_in_gets_an_instance_and_another_none(tmp_path):
    numbers, cards = what_was_worn()
    instances = made.instances("ManHeavy", numbers, cards, tmp_path / "textures")
    assert {name: here["kind"] for name, here in instances.items()} == {
        "MI_ManHeavy_Body": "Body", "MI_ManHeavy_Head": "Head", "MI_ManHeavy_EyeLeft": "EyeLeft", "MI_ManHeavy_EyeRight": "EyeRight",
        "MI_ManHeavy_Teeth": "Teeth", "MI_ManHeavy_Lashes": "Lashes", "MI_ManHeavy_Hair": "Hair", "MI_ManHeavy_Beard": "Hair"}
    assert {here["kind"] for here in instances.values()} == set(made.PARENTS) and set(made.WORE) == set(made.PARENTS) - {"Hair"}
    # A PLACE THE LIVE CHARACTER WORE NOTHING IN GETS NONE, and without cards there is no hair: what the looks ask for.
    del numbers["textures"]["ManHeavy"]["Face eyeRight_shader_shader"]
    del numbers["textures"]["ManHeavy"]["Face eyelashes_HiLOD_shader_shader"]
    assert sorted(made.instances("ManHeavy", numbers, {}, tmp_path / "textures")) == ["MI_ManHeavy_Body", "MI_ManHeavy_EyeLeft", "MI_ManHeavy_Head", "MI_ManHeavy_Teeth"]


def test_it_is_a_library_that_has_what_the_two_scripts_ask_of_it_and_refuses_to_be_run():
    for name, script in USERS.items():
        asked = set(re.findall(r"\bbodies\.([A-Za-z_]+)\b", script)) - {"json"}         # `bodies.json` is a file
        assert asked and not [one for one in sorted(asked) if not hasattr(made, one)], name
    assert "import generate_player_bodies as bodies" in USERS["generate_player_looks"] and "bodies.instances, faces)" in USERS["generate_player_looks"]
    # RUN BY ITSELF IT MAKES NOTHING, and says so as a failure: a run that did nothing and ended well would read as bodies made.
    for file, others in ((REPO_ROOT / "tools" / "generate_player_bodies.py", ("tools/generate_slider_bodies.py", "tools/generate_player_looks.py")),
                         (REPO_ROOT / "tools" / "models" / "player_bodies.py", ("tools/models/player_slider_bodies.py", "tools/models/player_hair.py"))):
        with pytest.raises(SystemExit) as stopped:
            runpy.run_path(str(file), run_name="__main__")
        assert isinstance(stopped.value.code, str) and "is a library" in stopped.value.code and all(other in stopped.value.code for other in others), file.name


def test_the_materials_are_epics_and_ours_are_gone():
    assert sorted(pathlib.PurePosixPath(path).name for path in made.PARENTS.values()) == sorted([
        "MI_Skin_Head_UI_LOD0", "MI_Skin_Body_MHC", "MI_Eye_Left_MHC", "MI_Eye_Right_MHC", "MI_Teeth_MHC_UI", "MI_Eyelashes_HigherLODs", "MI_Hair_Cards_Actor"])
    assert made.PARENTS["Hair"].startswith("/MetaHumanCrowd/") and all(path.startswith("/MetaHumanCharacter/") for kind, path in made.PARENTS.items() if kind != "Hair")
    assert {path.split("/")[1] for path in made.PARENTS.values()} == set(made.PLUGINS)
    for ours in ("M_PlayerSkin", "M_PlayerHair", "M_PlayerEyes", "M_PlayerTeeth", "M_PlayerLashes", "MI_Head_Baked"):
        assert ours not in SCRIPT, ours


def test_a_material_is_read_in_its_plug_in_or_as_our_copy_of_it():
    head = made.PARENTS["Head"]
    assert made.at(head, own=False) == "/MetaHumanCharacter/Materials/MI_Skin_Head_UI_LOD0"
    assert made.at(head, own=True) == "/Game/PlayerBodies/Epic/MetaHumanCharacter/Materials/MI_Skin_Head_UI_LOD0"
    assert made.at(made.PARENTS["Hair"], own=True) == "/Game/PlayerBodies/Epic/MetaHumanCrowd/Materials/MI_Hair_Cards_Actor"
    # What is ours already, or the engine's, is where it is.
    assert made.at("/Game/PlayerBodies/Skin/ManA/T_ManA_Face_Normal", own=True) == "/Game/PlayerBodies/Skin/ManA/T_ManA_Face_Normal"
    assert made.at("/Engine/EngineMaterials/DefaultNormal", own=True) == "/Engine/EngineMaterials/DefaultNormal"


def test_the_copies_are_everything_the_materials_need_in_the_two_plug_ins_and_nothing_of_the_engine():
    graph = {"/MetaHumanCharacter/Materials/MI_Skin": ["/MetaHumanCharacter/Materials/M_skin", "/Engine/EngineMaterials/DefaultNormal", "/Script/Engine"],
             "/MetaHumanCharacter/Materials/M_skin": ["/MetaHumanCharacter/Functions/MF_Pores", "/MetaHumanCharacter/Textures/T_Micro", "/MetaHumanCharacter/Materials/MI_Skin"],
             "/MetaHumanCrowd/Materials/MI_Hair": ["/MetaHumanCrowd/Materials/M_Hair", "/MetaHumanCharacter/Functions/MF_Pores", "/HairStrands/Materials/HairDefault"],
             "/MetaHumanCharacter/Materials/MI_Unused": ["/MetaHumanCharacter/Textures/T_Unused"]}
    found, other = made.needed({"/MetaHumanCharacter/Materials/MI_Skin", "/MetaHumanCrowd/Materials/MI_Hair"}, lambda package: graph.get(package, []))
    assert found == {"/MetaHumanCharacter/Materials/MI_Skin", "/MetaHumanCharacter/Materials/M_skin", "/MetaHumanCharacter/Functions/MF_Pores",
                     "/MetaHumanCharacter/Textures/T_Micro", "/MetaHumanCrowd/Materials/MI_Hair", "/MetaHumanCrowd/Materials/M_Hair"}
    assert other == {"/HairStrands/Materials/HairDefault"}          # another plug-in's: named, because the game may not have it
    # THE RUN STOPS when a copy still refers to a plug-in, and the engine does the copying (`UCataclysmBodyAuthoring::CopyPackages`).
    assert re.search(r"static bool CopyPackages\(const TMap<FString, FString>& FromTo\);", EDITOR)
    assert "unreal.CataclysmBodyAuthoring.copy_packages({one: at(one, True) for one in found})" in SCRIPT
    assert "copies still refer to a plug-in" in SCRIPT
    # THE ENGINE COPIES THE FILES AND CHANGES THE NAMES IN THEIR HEADS: loaded and duplicated, copied materials did not compile.
    assert 'name = "AssetTools.UseHeaderPatchingAdvancedCopy"' in SCRIPT
    assert SCRIPT.index("if not patched_copies(True):") < SCRIPT.index("unreal.CataclysmBodyAuthoring.copy_packages(") < SCRIPT.index("patched_copies(False)")
    # ONLY THE TWO FOLDERS OF COPIES GO: the card material of the looks lies beside them and is made of them.
    assert "here = {plugin: content / EPIC.removeprefix(\"/Game/\") / plugin for plugin in PLUGINS}" in SCRIPT and "library.delete_directory(EPIC)" not in SCRIPT
    # A MATERIAL THAT WAS NEVER TOLD IT IS DRAWN ON A SKELETON'S MESH WITH MORPH TARGETS IS TOLD: the game draws grey in its place.
    assert set(made.USED_WITH.values()) == {"used_with_skeletal_mesh", "used_with_morph_targets"}


def test_epics_own_picture_is_an_asset_and_a_picture_drawn_for_the_face_is_its_file(tmp_path):
    numbers, cards = what_was_worn()
    head = made.instances("ManHeavy", numbers, cards, tmp_path / "textures")["MI_ManHeavy_Head"]
    assert head["pictures"]["Micro"] == ("asset", "/MetaHumanCharacter/Textures/T_Micro")
    assert head["pictures"]["Basecolor"] == ("file", tmp_path / "textures" / "ManHeavy_Face_Basecolor.png", True)
    assert head["pictures"]["Normal"] == ("file", tmp_path / "textures" / "ManHeavy_Face_Normal.png", False)


def test_the_instance_has_every_number_and_colour_the_live_character_had(tmp_path):
    numbers, cards = what_was_worn()
    instances = made.instances("ManHeavy", numbers, cards, tmp_path / "textures")
    body = instances["MI_ManHeavy_Body"]
    assert body["numbers"] == {"Roughness": 0.5} and body["colours"] == {"Tint": (1.0, 0.9, 0.8, 1.0)}        # a colour may be written as its text
    assert instances["MI_ManHeavy_EyeLeft"]["numbers"] == instances["MI_ManHeavy_EyeRight"]["numbers"] == {"Iris Size": 0.53}
    # THE LASHES ARE THE NEAR LEVELS': the far ones' place begins with the same letters and is another.
    assert instances["MI_ManHeavy_Lashes"]["pictures"] == {"Texture": ("asset", "/MetaHumanCharacter/Textures/T_Lashes_Fine")}
    assert instances["MI_ManHeavy_Lashes"]["numbers"] == {"Opacity": 1.0}


def test_brows_and_the_hair_on_the_skin_are_epics_pictures_in_the_heads_own_places(tmp_path):
    numbers, cards = what_was_worn()
    pictures = made.instances("ManHeavy", numbers, cards, tmp_path / "textures")["MI_ManHeavy_Head"]["pictures"]
    grooms = "/MetaHumanCharacter/Optional/Grooms/GroomAssets"
    assert pictures["HairAttributeMap"] == ("groom", f"{grooms}/Hair/Hair_S_Test")
    assert pictures["EyebrowsAttributeMap"] == ("groom", f"{grooms}/Eyebrows/Eyebrows_M_Test")
    # A FULL BEARD HAS NO SUCH PICTURE: stubble lies under it.
    assert pictures["BeardAttributeMap"] == ("groom", f"{grooms}/Beards/Beard_M_Stubble")
    # THE PICTURE IS FOUND BY WHERE IT LIES: Epic's file in the folder Eyebrows_M_FlatThick is called Eyebrows_M_ThickFlat_baked.
    assert '.endswith("_baked")' in SCRIPT and "}_baked" not in SCRIPT and "scan_paths_synchronous([folder], force_rescan=True)" in SCRIPT
    assert "MustacheAttributeMap" not in pictures and made.UNDER["Mustache_L_Full"] == "Mustache_M_Stubble"


def test_the_cards_the_scalp_the_beard_and_the_brows_take_the_persons_own_hair_colour(tmp_path):
    numbers, cards = what_was_worn()
    instances = made.instances("ManHeavy", numbers, cards, tmp_path / "textures")
    hair = instances["MI_ManHeavy_Hair"]
    assert hair["pictures"] == {"Tangent-CoordU": ("asset", f"{MESSY}/Hair_S_Test_CardsAtlas_Tangent"),
                                "Coverage-Depth-Seed": ("asset", f"{MESSY}/Hair_S_Test_CardsAtlas_Attribute")}
    name, melanin, redness, white = made.HAIR_COLOUR["ManHeavy"]
    assert name == "auburn" and hair["numbers"] == {"Melanin": melanin, "Redness": redness, "WhiteAmount": white, "Roughness": 0.37, "LightAmount": 0.5}
    assert instances["MI_ManHeavy_Beard"]["numbers"]["Melanin"] == melanin        # the beard is the colour of the hair
    assert hair["colours"] == {"DyeColor": (1.0, 0.9, 0.8, 1.0)}
    assert not {"OpacityNear", "OpacityFar", "OpacityPowNear", "OpacityPowFar"} & (set(made.CARDS) | set(made.CARDS.values())), "Epic's opacity is left alone"
    head = instances["MI_ManHeavy_Head"]
    # THE PAINT IS TOLD DARKER THAN THE CARDS, the brows with it, and they carry no white hairs.
    paint = min(1.0, melanin + made.PAINT_DARKER)
    assert melanin < paint and head["numbers"]["HairMelanin"] == head["numbers"]["BeardMelanin"] == paint and head["numbers"]["HairRedness"] == redness
    assert head["numbers"]["EyebrowsMelanin"] == paint and head["numbers"]["EyebrowsRedness"] == redness
    assert head["numbers"]["EyebrowsWhiteAmount"] == 0.0 and "HairRoughness" not in head["numbers"]
    # THE SCALP IS COLOURED WITHOUT CARDS OVER IT: a buzz cut is paint only.
    shorn = made.instances("ManHeavy", numbers, {"Beard": cards["Beard"]}, tmp_path / "textures")
    assert "MI_ManHeavy_Hair" not in shorn and shorn["MI_ManHeavy_Head"]["numbers"]["HairMelanin"] == paint
    assert shorn["MI_ManHeavy_Head"]["pictures"]["HairAttributeMap"][0] == "groom"


def test_six_people_have_six_colours_of_hair_set_apart_and_a_blonds_paint_is_darker_than_the_hair():
    # EVERY BUILD THE LOOKS ASK FOR HAS ONE: each of the six faces is a build (`generate_player_looks.BUILD_OF`).
    assert set(made.HAIR_COLOUR) == set(looks.BUILD_OF.values()) and len({colour[0] for colour in made.HAIR_COLOUR.values()}) == 6
    assert len({colour[1:] for colour in made.HAIR_COLOUR.values()}) == 6
    assert all(0.0 <= value <= 1.0 for colour in made.HAIR_COLOUR.values() for value in colour[1:])
    # NO TWO READ ALIKE: every pair differs by 0.15 of Melanin, by 0.4 of Redness or by half the hairs being white.
    colours = [colour[1:] for colour in made.HAIR_COLOUR.values()]
    assert all(abs(a[0] - b[0]) >= 0.15 or abs(a[1] - b[1]) >= 0.4 or abs(a[2] - b[2]) >= 0.5 for at, a in enumerate(colours) for b in colours[at + 1:])
    assert min(colour[0] for colour in colours) + made.PAINT_DARKER < 1.0 <= max(colour[0] for colour in colours) + made.PAINT_DARKER
    # A GROOM WITHOUT A PICTURE FOR THE SKIN STOPS THE RUN: every person gets one (the order of 2026-12-30).
    assert "has no picture that Epic's skin paints under it" in SCRIPT and "grooms without a picture for the skin" not in SCRIPT


def test_the_game_looks_where_the_scripts_put_them():
    assert f'Folder = TEXT("{made.ROOT}")' in GAME and looks.ROOT == made.ROOT


def test_one_level_for_each_screen_size_and_each_is_drawn_nearer_than_the_next():
    assert len(made.SCREEN_SIZES) == len(blender.LEVELS)
    assert list(made.SCREEN_SIZES) == sorted(made.SCREEN_SIZES, reverse=True)
    assert made.SCREEN_SIZES[0] == 1.0 and made.SCREEN_SIZES[-1] > 0.0


def test_a_fingers_joint_may_lie_as_far_off_in_the_import_as_blender_sets_it_and_the_game_knows_a_finger_by_the_same_names():
    assert made.FINGER_CM == sums.FINGER_CM
    assert all(any(bone.startswith(start) for start in re.findall(r'TEXT\("(\w+_)"\)', GAME[GAME.index("IsAFingerBone"):GAME.index("RestPoseAgainst")]))
               for bone in sums.FINGERS)
    assert "farthest > JOINT_CM + loose_cm or fingers > FINGER_CM + JOINT_CM + loose_cm" in SCRIPT


def test_the_import_script_calls_what_the_editor_module_offers():
    """Unreal names a C++ function `SetScreenSizes` as `set_screen_sizes` in Python."""
    for function, called in (("SetScreenSizes", "set_screen_sizes"), ("RestPoseAgainst", "rest_pose_against")):
        assert re.search(rf"static \w+ {function}\(", EDITOR), function
        assert f"unreal.CataclysmBodyAuthoring.{called}(" in SCRIPT, called
    assert "class UCataclysmBodyAuthoring : public UBlueprintFunctionLibrary" in EDITOR
    assert '"lod_info"' not in SCRIPT, "a mesh's levels are out of that property's reach since Unreal 5.7"


def test_every_clip_the_film_plays_is_in_the_game():
    clips = re.findall(r'OURS\("(\w+)"\)', GAME)
    assert len(clips) == 3 and len(set(clips)) == 3
    for clip in clips:
        assert (REPO_ROOT / "game" / "Content" / "Characters" / "Mannequins" / "Anims" / "Skills" / f"PM_Own_{clip}.uasset").is_file(), clip


def test_the_film_is_not_in_the_shipped_game():
    assert GAME.index("#if !UE_BUILD_SHIPPING") < GAME.index("namespace CataclysmPlayerBodies")
    assert HEADER.index("#if !UE_BUILD_SHIPPING") < HEADER.index("namespace CataclysmPlayerBodies")
    assert "'" not in re.sub(r"//.*|/\*.*?\*/", "", HEADER, flags=re.S), "a digit separator in a header stops Unreal Header Tool"


def test_the_film_starts_the_game_in_the_sandbox_with_a_folder_of_its_own(tmp_path):
    line = film.command(pathlib.Path("C:/tree"), tmp_path, "1280x720")
    assert " /Game/Maps/L_Sandbox -game -RenderOffscreen " in line and " -nosound " in line and "-ResX=1280 -ResY=720" in line
    assert f'"-CataclysmPlayerBodies={tmp_path.as_posix()}"' in line and f'"-UserDir={(tmp_path / "user").as_posix()}/"' in line
    assert 'TEXT("-CataclysmPlayerBodies=")' in GAME and 'TEXT("-UserDir=")' in GAME
    assert "-EnablePlugins" not in line and "-NoTextureStreaming" not in line
    # THE PLUG-INS ARE ENABLED ONLY WHEN ASKED, at the line's end.
    with_two = film.command(pathlib.Path("C:/tree"), tmp_path, "1280x720", made.PLUGINS, hairs=True)
    assert with_two.endswith(" -CataclysmPlayerBodiesHairs -NoTextureStreaming -EnablePlugins=MetaHumanCharacter,MetaHumanCrowd")


def test_a_run_that_is_not_told_what_to_film_says_how_to_call_it_and_starts_nothing(tmp_path, monkeypatch, capsys):
    asked = []
    monkeypatch.setattr(film, "nobody_plays_for_a_minute", lambda: True)
    monkeypatch.setattr(film, "play", lambda root, folder, plugins, sliders, **more: asked.append((plugins, sliders, more)) or "")
    monkeypatch.setattr(film, "slider_sheets", lambda folder: [])
    # NOT WITHOUT ONE OF THE FIVE, and not with a word of the films that are gone.
    for words in ([], ["--plugins", "MetaHumanCharacter,MetaHumanCrowd"], ["--look", "ManAthletic"], ["--six"]):
        assert film.main(["C:/tree", str(tmp_path / "pictures"), *words]) == 2, words
    said = capsys.readouterr().out
    assert asked == [] and not (tmp_path / "pictures").exists()
    assert all(f"<a new or empty folder> {mode}" in said for mode in ("--sliders", "--people", "--lists", "--hairs", "--buttons"))
    # WITH ONE OF THEM THE GAME IS STARTED, with the plug-ins that were asked for. It said nothing here, so the run does not count.
    assert film.main(["C:/tree", str(tmp_path / "pictures"), "--sliders", "--plugins", "MetaHumanCharacter,MetaHumanCrowd"]) == 1
    assert asked == [(("MetaHumanCharacter", "MetaHumanCrowd"), True, {})]
    # THE GAME SAYS THE SAME when it is started without one: an error, and no step is begun.
    refusal = GAME[GAME.index("if (Run.Steps.IsEmpty())"):GAME.index("if (Run.Steps[0].Begin)")]
    assert 'Quit(false, TEXT("it was not told what to film' in refusal and "return false;" in refusal
    assert all(f"-CataclysmPlayerBodies{mode}" in refusal for mode in ("Sliders", "People", "Lists", "Hairs", "Buttons"))
    assert all(f'TEXT("CataclysmPlayerBodies{mode}")' in GAME for mode in ("Sliders", "People", "Lists", "Hairs", "Buttons"))


def test_the_buttons_pictures_are_cut_where_the_game_says_the_head_is(tmp_path, capsys):
    from PIL import Image

    line = film.command(pathlib.Path("C:/tree"), tmp_path, "1920x1080", buttons=True, kinds="Face,Neck")
    assert line.endswith(" -CataclysmPlayerBodiesButtons -NoTextureStreaming -CataclysmPlayerBodiesButtonKinds=Face,Neck")
    assert "ButtonKinds" not in film.command(pathlib.Path("C:/tree"), tmp_path, "1920x1080", buttons=True)
    # THE WORDS THE SCRIPT READS ARE THE ONES THE GAME WRITES, and the kinds it cuts are the ones the game films.
    assert 'TEXT("PLAYER BODIES: button %s has its head at %.1f %.1f and %.3f pixels a cm")' in GAME
    assert 'TEXT("-CataclysmPlayerBodiesButtonKinds=")' in GAME
    assert all(f'TEXT("buttons_{kind}_%s")' in GAME for kind in film.BUTTON_CUTS) and 'TEXT("buttons_Neck_%s_%s")' in GAME
    assert "CataclysmCharacterLook::Faces(Sex == 1)" in GAME and "CataclysmCharacterLook::Hairstyles()" in GAME and "CataclysmCharacterLook::Beards()" in GAME
    lines = ["PLAYER BODIES: button buttons_Hair_M_BobStraight has its head at 960.0 540.0 and 18.000 pixels a cm",
             "PLAYER BODIES: button buttons_Face_ManA has its head at 900.0 500.0 and 18.000 pixels a cm",
             "PLAYER BODIES: button buttons_Neck_Man_Tone1 has its head at 960.0 540.0 and 18.000 pixels a cm",
             "PLAYER BODIES: button buttons_Beard_Goatee has its head at 960.0 540.0 and 18.000 pixels a cm", "PLAYER BODIES: done. the buttons' pictures"]
    assert film.heads(lines)[("Hair", "M_BobStraight")] == (960.0, 540.0, 18.0) and ("Neck", "Man_Tone1") in film.heads(lines) and len(film.heads(lines)) == 4
    # A SQUARE 50 CM WIDE WHOSE MIDDLE LIES 2 CM ABOVE THE HEAD'S BONE: 900 pixels, 36 pixels higher than the bone.
    assert film.square((960.0, 540.0, 18.0), 50.0, 2.0) == (510, 54, 1410, 954)
    # A picture that is black but for a red mark 10 cm above the head's bone and a grey one on the chest.
    for name, head in (("Hair_M_BobStraight", (960, 540)), ("Face_ManA", (900, 500)), ("Neck_Man_Tone1", (960, 540))):
        picture = Image.new("RGB", (1920, 1080))
        picture.paste((255, 0, 0), (head[0] - 18, head[1] - 198, head[0] + 18, head[1] - 162))
        picture.paste((120, 110, 100), (head[0] - 60, head[1] + 440, head[0] + 60, head[1] + 530))
        picture.save(tmp_path / f"buttons_{name}.png")
    sheets, wrong = film.button_pictures(tmp_path, lines)
    assert wrong == ["buttons_Beard_Goatee.png was named by the game and is not there"]
    assert sorted(one.name for one in (tmp_path / "pictures").iterdir()) == ["T_Face_ManA.png", "T_Hair_M_BobStraight.png"]
    assert sorted(one.name for one in sheets) == ["buttons_Face.jpg", "buttons_Face_64.jpg", "buttons_Hair.jpg", "buttons_Hair_64.jpg", "buttons_Neck.jpg"]
    with Image.open(tmp_path / "pictures" / "T_Hair_M_BobStraight.png") as made_picture:
        assert made_picture.size == (128, 128)
        # THE MARK IS IN THE MIDDLE ACROSS AND 8 OF 50 CM ABOVE THE MIDDLE; black became the screen's dark ground.
        red = made_picture.getpixel((64, 64 - round(8 * 128 / 50)))
        assert red[0] > 240 and red[1] < 60 and made_picture.getpixel((5, 5)) == film.BUTTON_GROUND
    with Image.open(tmp_path / "pictures" / "T_Face_ManA.png") as made_picture:
        assert made_picture.getpixel((64, 64 - round(7 * 128 / 36)))[0] > 240
    assert "neck Man_Tone1: cheek [0, 0, 0]" in capsys.readouterr().out


def test_a_film_counts_only_when_the_game_was_done_and_logged_nothing_wrong():
    log = ("[2026.12.30-19.00.00:000][  0]LogCataclysm: Display: PLAYER BODIES: Man_Middle    |   0.4   0.9\n"
           "[2026.12.30-19.00.01:000][  0]LogCataclysm: Display: PLAYER BODIES: done. the sliders: 7 places, 9 lines in C:/x/sliders_measured.txt\n"
           "LogInit: something else\n")
    lines = film.said(log)
    assert lines == ["PLAYER BODIES: Man_Middle    |   0.4   0.9", "PLAYER BODIES: done. the sliders: 7 places, 9 lines in C:/x/sliders_measured.txt"]
    assert film.verdict(lines) == []
    assert film.verdict(lines[:1]) == ["the game never said it was done"]
    # A MATERIAL OF THE BODIES THE GAME COULD NOT COMPILE IS DRAWN AS GREY SQUARES and named only in the log: it counts against the run.
    broken = (log + "[2026.12.31-03.56.48:167][ 89]LogMaterial: Warning: [AssetLog] C:\\fx2\\game\\Content\\PlayerBodies\\Epic\\Skin\\M_skin_unified_UI.uasset: "
              "Failed to compile Material for platform PCD3D_SM6, Default Material will be used in game.\n"
              "LogMaterial: Warning: [AssetLog] C:\\x\\Content\\Other\\M_Other.uasset: Failed to compile Material for platform PCD3D_SM6\n")
    assert film.verdict(film.said(broken)) == ["PLAYER BODIES: FAILED to compile, and drawn as grey squares: PlayerBodies\\Epic\\Skin\\M_skin_unified_UI.uasset"]
    for wrong in ("PLAYER BODIES: Woman_Middle has no mesh under /Game/PlayerBodies; tools/generate_slider_bodies.py makes them",
                  "PLAYER BODIES: the clip /Game/X.X is not there", "PLAYER BODIES FAILED: the level went away"):
        assert film.verdict([wrong, *lines]) == [wrong]
    # The words the film script looks for are the ones the game writes.
    for words in ("PLAYER BODIES: done.", "PLAYER BODIES FAILED: ", "is not there", "has no mesh under"):
        assert words in GAME, words
