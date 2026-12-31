"""What tools/generate_slider_bodies.py decides before Unreal is started, and that the places which name the sliders' bodies (the Blender
script, the import script, the game's `Dress`, the film) use the same names.

Unreal is not started. NOTHING IN THIS FILE SAYS THAT THE IMPORT WORKS, THAT A MORPH TARGET ARRIVES OR HOW A BODY MOVES: the import
script checks the first two in the editor, and the film (`tools/player_body_film.py --sliders`) measures the third.
"""

from __future__ import annotations

import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "tools" / "models"))

import generate_player_bodies as six  # noqa: E402
import generate_player_looks as looks  # noqa: E402
import generate_slider_bodies as made  # noqa: E402
import player_body_film as film  # noqa: E402
import player_slider_bodies as blender  # noqa: E402

CHARACTER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character"
FIGURE = (CHARACTER / "CataclysmPlayerFigure.cpp").read_text(encoding="utf-8")
LOOK = (CHARACTER / "CataclysmCharacterLook.cpp").read_text(encoding="utf-8")
GAME = (CHARACTER / "CataclysmPlayerBodies.cpp").read_text(encoding="utf-8")
EDITOR = (REPO_ROOT / "game" / "Source" / "CataclysmEditor" / "CataclysmBodyAuthoring.h").read_text(encoding="utf-8")
SCRIPT = (REPO_ROOT / "tools" / "generate_slider_bodies.py").read_text(encoding="utf-8")
OLD_SCRIPT = (REPO_ROOT / "tools" / "generate_player_bodies.py").read_text(encoding="utf-8")


def a_folder(tmp_path: pathlib.Path, faces=("ManA", "ManB", "ManC", "WomanA", "WomanB", "WomanC"), without=()) -> dict:
    """The files Blender leaves, empty, and the part of its record the plan reads."""
    for name in ("Man", "Woman", *faces):
        (tmp_path / made.FILES / name).mkdir(parents=True)
        for level in range(4):
            if f"{name}_L{level}" not in without:
                (tmp_path / made.FILES / name / f"{name}_L{level}.fbx").write_bytes(b"")
    return {"sexes": {sex: {"faces": {face: {} for face in faces if face.startswith(sex)},
                            "levels": [{"read back": {"farthest from the mannequin's, cm": 3.371 if sex == "Man" else 2.69}}]} for sex in ("Man", "Woman")}}


def test_two_bodies_and_six_heads_are_made_where_the_game_and_the_screen_look_for_them(tmp_path):
    wanted = made.plan(tmp_path, a_folder(tmp_path))
    assert wanted["missing"] == [] and wanted["unknown"] == []
    assert list(wanted["meshes"]) == ["/Game/PlayerBodies/Man/SKM_Man", *(f"/Game/PlayerBodies/Faces/Man{one}/SKM_Man{one}" for one in "ABC"),
                                      "/Game/PlayerBodies/Woman/SKM_Woman", *(f"/Game/PlayerBodies/Faces/Woman{one}/SKM_Woman{one}" for one in "ABC")]
    body = wanted["meshes"]["/Game/PlayerBodies/Woman/SKM_Woman"]
    assert [file.name for file in body["files"]] == [f"Woman_L{level}.fbx" for level in range(4)] and body["files"][0].parent == tmp_path / made.FILES / "Woman"
    # ONLY A BODY'S POINTS CARRY THE UNDERCLOTHES' COLOUR: a head's would be read as cloth all over.
    assert [here["colours"] for here in wanted["meshes"].values()] == [True, False, False, False, True, False, False, False]
    # THE GAME PUTS ON EXACTLY THESE: `Dress` names the two bodies and builds a head's path from the face's name (`HeadMeshOf`).
    for sex in made.SEXES:
        assert f'TEXT("/Game/PlayerBodies/{sex}/SKM_{sex}")' in FIGURE
    assert 'Faces = TEXT("/Game/PlayerBodies/Faces")' in FIGURE and 'FString(Faces) / Face / (TEXT("SKM_") + Face)' in FIGURE
    faces = re.findall(r'\{TEXT\("((?:Man|Woman)[A-Z])"\), TEXT\("\d+"\)\}', LOOK)
    assert faces[:3] + faces[16:19] == [name.rsplit("_", 1)[1] for name in wanted["meshes"] if "/Faces/" in name]
    # EVERY FACE OF THE LOOK'S LISTS IS ONE BLENDER MAKES A HEAD OF, sixteen men and thirteen women, and the import of all of them
    # asks for exactly their files.
    assert {sex: sorted(face for face in faces if face.startswith(sex)) for sex in made.SEXES} == {sex: sorted(blender.FACES[sex]) for sex in made.SEXES}
    assert [len(blender.FACES[sex]) for sex in made.SEXES] == [16, 13]
    every = made.plan(tmp_path / "every", a_folder(tmp_path / "every", faces=tuple(faces)))
    assert every["missing"] == [] and sorted(name.rsplit("_", 1)[1] for name in every["meshes"] if "/Faces/" in name) == sorted(faces)


def test_a_file_that_is_not_there_and_a_face_of_no_sex_are_named(tmp_path):
    wanted = made.plan(tmp_path, a_folder(tmp_path, faces=("ManA", "WomanA", "Elf"), without=("Woman_L2", "ManA_L0")))
    assert [pathlib.Path(one).name for one in wanted["missing"]] == ["ManA_L0.fbx", "Woman_L2.fbx"]
    assert wanted["unknown"] == [] and not any("Elf" in name for name in wanted["meshes"]), "a face is read under the sex whose record names it"
    record = a_folder(tmp_path / "other", faces=("ManA",))
    record["sexes"]["Man"]["faces"]["WomanZ"] = {}
    assert made.plan(tmp_path / "other", record)["unknown"] == ["WomanZ"]


def test_every_mesh_must_have_the_four_morph_targets_on_all_four_levels():
    """A level without them is drawn at its middle, and the body jumps where the game changes levels."""
    whole = {name: [30455, 30455, 12000, 3000] for name in made.MORPHS}
    assert made.without_morph_targets(whole) == []
    assert made.without_morph_targets({**whole, "Muscle_Low": []}) == ["it has no morph target Muscle_Low"]
    assert made.without_morph_targets({**whole, "Weight_High": [30455, 30455, 0, 3000]}) == ["Weight_High moves no point on level 2"]
    assert made.without_morph_targets({**whole, "Weight_Low": [5, 5]}) == ["Weight_Low has 2 levels and not 4"]
    assert len(made.without_morph_targets({})) == 4
    # THE SAME FOUR NAMES in Blender's files, in the import and in the game.
    assert set(made.MORPHS) == set(blender.ENDS) and len(made.MORPHS) == 4
    assert re.findall(r'const FName \w+Morph\(TEXT\("(\w+)"\)\);', LOOK) == list(made.MORPHS)
    assert made.LEVELS == len(six.SCREEN_SIZES)


def test_a_slider_bodys_joints_may_lie_off_the_mannequins_by_what_blender_read_back_and_no_more(tmp_path):
    record = a_folder(tmp_path)
    assert made.off_the_mannequin(record, "Man") == 3.371 and made.off_the_mannequin(record, "Woman") == 2.69
    assert 'loose_cm=off_the_mannequin(record, here["sex"])' in SCRIPT


def test_the_import_brings_morph_targets_and_colours_and_asks_the_editor_module_for_their_points():
    assert re.search(r"static TArray<int32> MorphTargetPoints\(", EDITOR) and "unreal.CataclysmBodyAuthoring.morph_target_points(" in SCRIPT
    assert "morphs=True, colours=here[\"colours\"]" in SCRIPT
    assert 'data.set_editor_property("import_morph_targets", morphs)' in OLD_SCRIPT
    assert "unreal.VertexColorImportOption.REPLACE if colours else unreal.VertexColorImportOption.IGNORE" in OLD_SCRIPT
    # THE MATERIAL READS WHAT BLENDER PAINTED: red above a half is cloth, in both.
    assert "MaterialExpressionVertexColor" in SCRIPT and '(painted, "R"), 0.5' in SCRIPT and "red above a half is cloth" in blender.__doc__ + SCRIPT
    assert 0.0 < six.MORPH_CM < 0.015, "finer than the engine's own threshold, or the neck's seam opens by what is left out"


def test_neither_script_takes_away_what_the_other_made():
    assert made.MADE == looks.SLIDERS and not set(made.MADE) & set(looks.MADE)
    assert "or [f\"{ROOT}/{one}\" for one in MADE]" in SCRIPT
    # SOME FACES ALONE (`FACES_ONLY`): their heads' folders and nothing else are taken away.
    assert 'stale = [f"{ROOT}/Faces/{face}" for face in faces] or' in SCRIPT and "if not faces:\n        report[\"hands\"]" in SCRIPT.replace("\r\n", "\n")


def test_the_film_of_the_sliders_is_started_large_with_every_picture_loaded(tmp_path, monkeypatch):
    line = film.command(pathlib.Path("C:/tree"), tmp_path, film.SIX_SIZE, sliders=True)
    assert " -CataclysmPlayerBodiesSliders -NoTextureStreaming" in line and "-ResX=1920 -ResY=1080" in line and "Six" not in line
    assert "Sliders" not in film.command(pathlib.Path("C:/tree"), tmp_path, "1280x720")
    assert 'FParse::Param(FCommandLine::Get(), TEXT("CataclysmPlayerBodiesSliders"))' in GAME
    started = []
    monkeypatch.setattr(film.subprocess, "Popen", lambda line: started.append(line) or type("Game", (), {"poll": lambda self: 0})())
    monkeypatch.delenv("CATACLYSM_SHOTS_SIZE", raising=False)
    film.play(pathlib.Path("C:/tree"), tmp_path, sliders=True)
    assert "-ResX=1920 -ResY=1080" in started[0] and "-CataclysmPlayerBodiesSliders" in started[0]


def test_the_film_and_its_sheets_name_the_same_places_and_moments(tmp_path):
    places = re.findall(r'\{TEXT\("((?:Man|Woman)_\w+)"\), (?:true|false), ', GAME)
    assert tuple(places) == film.SLIDER_PLACES and len(places) == 7
    # THE ORDER'S SEVEN: both sexes at the middle, heavy and thin, and the man at the muscle's high end.
    assert set(places) == {f"{sex}_{end}" for sex in ("Man", "Woman") for end in ("Middle", "Weight_High", "Weight_Low")} | {"Man_Muscle_High"}
    for moment in film.SLIDER_MOMENTS:
        assert f'TEXT("{moment}")' in GAME, moment
    assert 'TEXT("%s_%s_game")' in GAME and 'TEXT("%s_%s_near")' in GAME

    from PIL import Image

    for place in film.SLIDER_PLACES:
        for view in ("game", "near"):
            Image.new("RGB", (192, 108), (40, 40, 40)).save(tmp_path / f"{place}_idle_{view}.png")
    (tmp_path / "Man_Middle_run_near.png").write_bytes(b"")     # a moment with pictures missing gets no sheet
    sheets = film.slider_sheets(tmp_path)
    assert [one.name for one in sheets] == ["sliders_idle_game.jpg", "sliders_idle_near.jpg"]
    with Image.open(sheets[0]) as game, Image.open(sheets[1]) as near:
        assert game.size == (7 * 50, 46) and near.size == (7 * 48, 54), "the game's picture is cut to its middle, the near one made half as large"


def test_a_place_wears_its_material_whatever_number_blender_put_behind_its_name():
    wears = {"PlayerBodySkin": "body", "PlayerEyeLeft": "eye"}
    assert made.worn_at(wears, "PlayerBodySkin") == "body"
    assert made.worn_at(wears, "PlayerBodySkin_021") == "body", "the woman's body came so, and the import stopped at it"
    assert made.worn_at(wears, "Woman_PlayerEyeLeft.003") == "eye"
    assert made.worn_at(wears, "PlayerBodySkin_Other") is None
    # THE SKIN'S TWELVE PLACES all wear the body's material, with Blender's number behind them or without
    assert [made.worn_at(wears, f"PlayerBodySkin_{place}") for place in made.SKIN_PLACES] == ["body"] * 12
    assert made.worn_at(wears, "PlayerBodySkin_Thighs.004") == "body" and made.worn_at(wears, "PlayerBodySkin_Feet_012") == "body"
    heads = {**wears, "PlayerHeadSkin": "head"}
    assert made.worn_at(heads, "PlayerHeadSkin_Neck") == "head" and made.worn_at(heads, "PlayerHeadSkin_Neck.003") == "head", "the head's neck wears the head's skin"
    assert made.worn_at(heads, "PlayerHeadSkin.001") == "head" and made.worn_at(wears, "PlayerHeadSkin_Neck") is None
    assert made.worn_at(wears, "PlayerTeeth") is None


def test_a_bodys_places_get_the_twelve_names_and_a_wrong_order_stops_the_import():
    twelve = [f"PlayerBodySkin_{place}" for place in made.SKIN_PLACES]
    assert made.right_names(twelve) == twelve
    # WHAT THE ENGINE KEPT FROM THE BODY BEFORE THE CUT, 2026-12-31: the first place of the man's and of the woman's.
    assert made.right_names(["PlayerBodySkin", *twelve[1:]]) == twelve and made.right_names(["PlayerBodySkin_021", *twelve[1:]]) == twelve
    assert made.right_names([f"{name}.004" for name in twelve]) == twelve, "Blender's number goes"
    for wrong in (twelve[:11], [twelve[1], twelve[0], *twelve[2:]], [*twelve[:11], "PlayerBodySkin_Other"], ["PlayerBodySkin"]):
        with pytest.raises(ValueError, match="in that order"):
            made.right_names(wrong)
    head = ["PlayerHeadSkin_025", "PlayerEyeLeft_025", "PlayerEyeRight_025", "PlayerTeeth_025", "PlayerLashes_025"]
    assert made.right_names([*head, "PlayerHeadSkin_Neck.003"]) == [*head, "PlayerHeadSkin_Neck"]
    # THE NECK MAY STAND ANYWHERE, and the places keep the engine's order: ManP's finest level has no lashes, so the engine lists
    # them after his neck, and the import that asked for the neck last stopped at him and made none of the ten women (2026-12-31).
    manp = ["PlayerHeadSkin", "PlayerEyeLeft", "PlayerEyeRight", "PlayerTeeth", "PlayerHeadSkin_Neck", "PlayerLashes"]
    assert made.right_names(manp) == manp and made.right_names(["PlayerHeadSkin", "PlayerHeadSkin_Neck.002", "PlayerTeeth"])[1] == "PlayerHeadSkin_Neck"
    for wrong in (head, [*manp, "PlayerHeadSkin_Neck.001"]):
        with pytest.raises(ValueError, match="not exactly one of them is PlayerHeadSkin_Neck"):
            made.right_names(wrong)
    # ONE MESH THAT FAILS IS TAKEN AWAY AND NAMED, and the others are made.
    loop = (REPO_ROOT / "tools" / "generate_slider_bodies.py").read_text(encoding="utf-8")
    assert 'wrong.append(f"{name} WAS NOT MADE: {error}")' in loop and loop.index("WAS NOT MADE") < loop.index("library.delete_asset(asset)") < loop.index('if wrong:\n        fx.stop')
    assert made.right_names(["PlayerCards0", "PlayerCards1"]) == ["PlayerCards0", "PlayerCards1"] and made.right_names([]) == []
    script = (REPO_ROOT / "tools" / "generate_slider_bodies.py").read_text(encoding="utf-8")
    library = (REPO_ROOT / "tools" / "generate_player_bodies.py").read_text(encoding="utf-8")
    assert "names=right_names)" in script and 'place.set_editor_property("material_slot_name", right)' in library
    # THE NAMES ARE SET BEFORE A PLACE IS GIVEN ITS MATERIAL AND BEFORE THE MESH SAYS WHAT ITS PLACES ARE.
    assert library.index('place.set_editor_property("material_slot_name", right)') < library.index('material = wears(str(place.get_editor_property("material_slot_name")))')


def test_the_import_and_the_blender_script_name_the_same_places_and_the_same_folder():
    import player_skin_places as skin

    assert made.SKIN_PLACES == skin.PLACES and made.BODY + "_" == skin.PREFIX and made.FILES == blender.FILES == "game_places"
    assert made.HEAD_NECK == skin.HEAD_NECK and skin.HEAD_NECK.startswith(blender.pb.SLOTS[1] + "_")
    assert "skin_places.NAMES" in (REPO_ROOT / "tools" / "models" / "player_slider_bodies.py").read_text(encoding="utf-8")


def test_a_grip_is_wrong_where_a_pad_lies_off_the_shaft_or_skin_lies_in_it():
    good = ("r: index 34/71/22 pad 0.03 middle 30/70/25 pad 0.60 ring 31/66/20 pad -0.02 pinky 40/60/18 pad 0.01 thumb 20/15/30 pad 0.05 deepest 0.40, 300 points"
            " | l: index 34/71/22 pad 0.03 middle 30/70/25 pad 0.04 ring 31/66/20 pad 0.02 pinky 40/60/18 pad 0.01 thumb 20/15/30 pad 0.05 deepest 0.12, 300 points")
    assert made.grip_wrong(good) == []
    assert made.grip_wrong(good.replace("middle 30/70/25 pad 0.60", "middle 90/110/80 pad 0.61")) == ["the middle finger's pad of the hand r lies 0.61 cm off the shaft"]
    assert made.grip_wrong(good.replace("deepest 0.12", "deepest 0.41")) == ["skin of the hand l lies 0.41 cm in the shaft"]
    assert made.grip_wrong(good.split(" | ")[0])[0].startswith("ten fingers were expected"), "a hand that is not there is said"


def test_the_hands_of_a_body_are_made_by_the_names_the_game_and_the_film_know():
    figure = (CHARACTER / "CataclysmPlayerHandsAnimInstance.h").read_text(encoding="utf-8")
    editor = "".join((CHARACTER.parent.parent / "CataclysmEditor" / name).read_text(encoding="utf-8") for name in ("CataclysmBodyAuthoring.h", "CataclysmAnimationAuthoring.h"))
    assert "make_the_grip(body, f\"{ROOT}/Hands/A_Grip_{sex}\", SHAFT_CM)" in SCRIPT and "static UAnimSequence* MakeTheGrip(" in editor
    assert "make_the_hands_graph(blueprint, body, clip)" in SCRIPT and "static FString MakeTheHandsGraph(" in editor
    assert "unreal.CataclysmPlayerHandsAnimInstance" in SCRIPT and "class CATACLYSM_API UCataclysmPlayerHandsAnimInstance : public UAnimInstance" in figure
    assert '"post_process_anim_blueprint"' in SCRIPT, "the body is given its Blueprint, or its hands never close"
    # THE FILM MEASURES THE FINGERS AGAINST THE SHAFT THE GRIP WAS MADE FOR, and the order's limits are the script's.
    assert f"constexpr double ShaftRadiusCm = {made.SHAFT_CM};" in GAME
    assert (made.SHAFT_CM, made.PAD_CM, made.DEEP_CM) == (1.8, 0.6, 0.4)


def test_a_run_is_filmed_with_bodies_just_made_and_stopped_by_its_own_heights():
    # IN THE FIRST FILM NOBODY RAN. A body nobody steers is given its way of moving, each run begins with bodies just made, and says how far it came.
    assert "Movement->bRunPhysicsWithNoController = true;" in GAME and "Movement->SetDefaultMovementMode();" in GAME
    assert GAME.count("StandThePlace(*GRun, Place, /*bFirst=*/false);") >= 3
    assert "LiftOf(Like) >= 0.97 * GSliders.Lift : WideOf(Like) >= 0.97 * GSliders.Wide" in GAME
    assert "IT DID NOT RUN" in GAME and "ran %.0f cm" in GAME
    assert 'bStep ? TEXT("run") : TEXT("run_arms")' in GAME


def test_the_angle_between_two_rotations_is_read_whichever_sign_they_carry():
    quarter = (0.0, 0.0, 0.7071067811865476, 0.7071067811865476)
    assert made.turned_by((0.0, 0.0, 0.0, 1.0), (0.0, 0.0, 0.0, 1.0)) == 0.0
    assert abs(made.turned_by((0.0, 0.0, 0.0, 1.0), quarter) - 90.0) < 1e-6
    assert abs(made.turned_by((0.0, 0.0, 0.0, -1.0), quarter) - 90.0) < 1e-6, "a rotation and its negative are the same turn"


def test_the_stance_is_inside_what_was_ordered_and_reaches_the_body_the_graph_and_the_film():
    hands = (CHARACTER / "CataclysmPlayerHandsAnimInstance.h").read_text(encoding="utf-8")
    number = {name: float(value) for name, value in re.findall(r"static constexpr float (\w+) = (-?[0-9.]+)f;", hands)}
    # THE ORDER OF 2026-12-30, STAGE 3, as the coordinator corrected it from the first pictures on 2026-12-31: shoulders 1.2 cm down
    # and 0.6 back, upper arms 5 degrees nearer (2.0 cm and 9 degrees pressed her arms to her body and dropped her shoulders too steeply).
    assert (number["WomansShouldersDownCm"], number["WomansShouldersBackCm"], number["WomansArmsNearerDegrees"]) == (1.2, 0.6, 5.0)
    turns = {name: [float(x.strip().rstrip("f")) for x in values.split(",")] for name, values in re.findall(r"static constexpr float (\w+)\[3\] = \{([^}]+)\};", hands)}
    assert set(turns) == {"MansArmsOut", "WomansArmsOut", "MansArmsForward", "WomansArmsForward"}
    assert all(turn >= 0.0 for three in turns.values() for turn in three), "no turn is towards the body"
    assert number["WomansArmsNearerDegrees"] - turns["WomansArmsOut"][1] >= 0.0, "a heavy woman's arms are not turned farther out than the clip has them"
    assert 7.0 <= 2 * number["WomansFeetNearerCm"] <= 10.0, "both feet together: one hand's width"
    assert "Hands->StandsAs(Look.IsWoman(), Look.Weight, Look.Muscle);" in FIGURE, "Dress tells the body how it stands"
    graph = (CHARACTER.parent.parent / "CataclysmEditor" / "CataclysmAnimationAuthoring.cpp").read_text(encoding="utf-8")
    assert "UCataclysmPlayerHandsAnimInstance::StanceBones()" in graph and "Node->Node.RotationSpace = BCS_ComponentSpace;" in graph
    assert "StanceFrame(*GRun, Place, Frame);" in GAME and "Hands->ArmsTurned(ArmsTried[Tried], 0.0f);" in GAME and "Hands->ArmsTurned(0.0f, Turn);" in GAME
