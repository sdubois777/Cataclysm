"""The body of Death's boss is made by scripts and reached for by the fights' code: both name the same files, clips, sockets and numbers.

No game and no Blender is started: the scripts, the game's code and the engine's test are read as text. What the engine's own test
(`Cataclysm.AbominationBody.ItsFilesHoldWhatTheFightsReachFor`) proves on the machine is the files themselves.
"""
from __future__ import annotations

import ast
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import abomination_body_film as film  # noqa: E402


def text(*parts: str) -> str:
    return ROOT.joinpath(*parts).read_text(encoding="utf-8").replace("\r\n", "\n")


CHARACTER = ("game", "Source", "Cataclysm", "Character")
TABLE = text(*CHARACTER, "CataclysmAbominationMoves.h")
PATHS = text(*CHARACTER, "CataclysmAbominationMoves.cpp")
BODY = text(*CHARACTER, "CataclysmAbominationBody.cpp")
GAME = text(*CHARACTER, "CataclysmAbominationBodyFilm.cpp")
LIGHT = text(*CHARACTER, "CataclysmAbominationLight.cpp")
ENGINE_TEST = text("game", "Source", "Cataclysm", "Tests", "CataclysmAbominationBodyTests.cpp")
MOVES = text("tools", "models", "abomination", "light_moves.py")
EXPORT = text("tools", "models", "abomination", "light_export.py")
BUILD = text("tools", "models", "abomination", "light_build.py")
IMPORT = text("tools", "models", "abomination_import.py")

def made() -> dict[str, tuple[float, bool, float, float]]:
    """What `light_moves.CLIPS` makes: name -> seconds, loops, blow (0 without one), cm a loop."""
    block = MOVES[MOVES.index("CLIPS = {"):MOVES.index("\n}\n", MOVES.index("CLIPS = {"))]
    found = re.findall(r'"(\w+)": \(([\d.]+), (True|False), (None|[\d.]+), ([\d.]+)\)', block)
    return {name: (float(seconds), loops == "True", 0.0 if blow == "None" else float(blow), 100.0 * float(metres))
            for name, seconds, loops, blow, metres in found}


def agreed() -> dict[str, tuple[float, bool, float, float]]:
    """The same of the table both fights work to."""
    out = {}
    for name, rest in re.findall(r'static constexpr FMove \w+\{TEXT\("(\w+)"\)([^}]*)\}', TABLE):
        given = [part.strip() for part in rest.split(",")[1:]][:4]
        seconds, blow, loops, goes = given + ["0.0f", "0.0f", "false", "0.0f"][len(given):]
        out[name] = (float(seconds.rstrip("f")), loops == "true", float(blow.rstrip("f")), float(goes.rstrip("f")))
    return out


def test_every_movement_of_the_table_is_made_under_its_name_and_no_other():
    assert len(agreed()) == 26
    assert set(made()) == set(agreed())
    assert film.movements(ROOT) == list(agreed())


def test_each_clip_is_as_long_loops_and_goes_as_far_as_the_table_says():
    leaves = float(re.search(r"ThrownLeavesAtSeconds = ([\d.]+)f", TABLE).group(1))
    for name, (seconds, loops, blow, goes) in agreed().items():
        clip = made()[name]
        assert (clip[0], clip[1], clip[3]) == (seconds, loops, goes), name
        # THE THROW'S OWN MOMENT is when the corpse leaves the hand; the table's blow is where it lands.
        assert clip[2] == (leaves if name == "Up_Throw" else blow), name
    # UPRIGHT IT WALKS 4 M A LOOP, on both sides: at 5 m its legs were nearly split (2027-01-01).
    assert made()["Up_Walk"][3] == agreed()["Up_Walk"][3] == 400.0


def test_the_export_writes_the_length_the_import_checks():
    assert 'table[name] = {"seconds": seconds, "rate": lm.FPS, "loops": bool(loops), "hit": blow}' in EXPORT
    assert "shared.movement(name, clip['rate'], clip['seconds'], skeleton, NAME)" in IMPORT
    assert re.search(r"^FPS = 30$", MOVES, re.M)
    # A LOOP ENDS WITH ITS FIRST PICTURE, or it would be one picture shorter than the table says.
    assert "turn, place = np.concatenate([turn, turn[:1]]), np.concatenate([place, place[:1]])" in EXPORT


def test_the_import_makes_the_files_the_fights_load():
    assert 'NAME = "Abomination"' in IMPORT and 'f"/Game/Creatures/{NAME}"' in IMPORT
    for path in ("/Game/Creatures/Abomination/SK_Abomination.SK_Abomination", "/Game/Creatures/Abomination/SM_Abomination_Thrown.SM_Abomination_Thrown",
                 "/Game/Creatures/Abomination/SM_Abomination_Bell.SM_Abomination_Bell", "/Game/Creatures/Abomination/Clips"):
        assert f'TEXT("{path}")' in PATHS, path
    assert 'f"SK_{NAME}"' in IMPORT and 'f"SM_{NAME}_{title}"' in IMPORT
    assert 'thing("Thrown", ' in IMPORT and 'thing("Bell", ' in IMPORT
    for written in ('f"{NAME}{LEVELS[level]}.fbx"', 'f"{NAME}_{name}.fbx"', 'f"{NAME}_{title}.fbx"', 'f"{NAME}_clips.json"', 'f"{NAME}_sockets.json"'):
        assert written in EXPORT, written
    for read in ('f"{shared.FOLDER}/{NAME}.fbx"', 'f"{shared.FOLDER}/{NAME}{file}.fbx"', 'f"{shared.FOLDER}/{NAME}_{title}.fbx"',
                 'f"{NAME}_clips.json"', 'f"{NAME}_sockets.json"'):
        assert read in IMPORT, read
    assert 'LEVELS = ("", "_Second", "_Third")' in EXPORT and 'enumerate(("_Second", "_Third"), start=1)' in IMPORT


def test_the_sockets_the_fights_use_are_made_and_tested():
    tested = dict(re.findall(r'\{TEXT\("(\w+)"\), TEXT\("(\w+)"\)\}', ENGINE_TEST[:ENGINE_TEST.index("const TCHAR* const Bones[]")]))
    assert len(tested) == 14 and [name for name in tested if name.startswith("bell_")] == [f"bell_{n}" for n in range(10)]
    for name in ("chest_light", "eye_l", "eye_r", "torn_out"):
        assert f'name="{name}"' in BUILD and name in tested, name
    assert 'name=f"bell_{k}"' in BUILD
    assert "SOCKETS = 14" in IMPORT
    for used in ('TEXT("chest_light")', 'TEXT("torn_out")', 'TEXT("bell_%d")'):
        assert used in BODY, used
    assert re.search(r"MostBells = 10;", TABLE)
    # ITS TWO LIGHTS hang on sockets that are made, and cast no shadow.
    hung = set(re.findall(r'TEXT\("(chest_light|eye_l|eye_r)"\)', LIGHT))
    assert hung == {"chest_light", "eye_l", "eye_r"} and hung <= set(tested)
    assert LIGHT.count("NewObject<UPointLightComponent>") == 1 and "Light->SetCastShadows(false);" in LIGHT
    # THE BODY OF BOTH FIGHTS hangs them on and dims them with its glow; the film adds none of its own.
    assert "FCataclysmAbominationLight::Put(*MeshComponent);" in BODY and "FCataclysmAbominationLight::Set(*GetMesh(), Glow);" in BODY
    assert "FCataclysmAbominationLight" not in GAME


def test_every_material_has_the_two_numbers_the_fights_set():
    for number in ("Glow", "FacesLit"):
        assert f'SetScalarParameterValueOnMaterials(TEXT("{number}")' in BODY, number
        assert f'parameter_name="{number}"' in IMPORT, number
        assert f'TEXT("{number}")' in ENGINE_TEST, number
    # ONE MATERIAL A SET, all made by the one function, so none is without them.
    assert "wears = {name: material(name, pictures(name), name != \"head\") for name in SETS}" in IMPORT
    assert 'SETS = ("dead_a", "dead_b", "head")' in IMPORT and 'SETS = ("dead_a", "dead_b", "head")' in EXPORT
    assert "constexpr int32 Places = 3;" in ENGINE_TEST


def test_the_films_two_halves_use_the_same_names(tmp_path):
    command = film.command(ROOT, tmp_path, "lair")
    for flag in ("-CataclysmAbominationBodyFilm=", "-CataclysmAbominationBodyFilmOf=", "-UserDir="):
        assert f'TEXT("{flag}")' in GAME and flag in command, flag
    assert " /Game/Maps/L_Dungeon -game -RenderOffscreen " in command
    assert 'TEXT("ABOMINATION BODY FILM: done. %s")' in GAME and 'TEXT("ABOMINATION BODY FILM FAILED: %s")' in GAME
    assert f"FramesPerSecond = {2 * film.PICTURES_A_SECOND};" in GAME and "FramesAPicture = 2;" in GAME
    assert 'TArray<FString>{TEXT("lair"), TEXT("graveyard"), TEXT("stills"), TEXT("cost")}' in GAME and film.OF == ("lair", "graveyard", "stills", "cost")
    stills = GAME[GAME.index("const TArray<FStill>& Stills()"):GAME.index("void Say(")]
    assert tuple(re.findall(r'\{TEXT\("(\w+)"\), &FMoves::', stills)) == film.STILLS
    assert set(film.FINE) <= set(film.STILLS)
    assert 'TEXT("BLOW %s %d")' in GAME and 'TEXT("STILL %s")' in GAME and "COST among %d of the dead" in GAME


def test_a_blow_is_read_out_of_the_log_and_the_cost_must_be_said(tmp_path):
    log = ("LogCataclysm: Display: ABOMINATION BODY FILM: SCENE Up_Fall 3.10 s, once, goes 0 cm\n"
           "LogCataclysm: Display: ABOMINATION BODY FILM: BLOW Up_Fall 60\nLogCataclysm: Display: ABOMINATION FILM: BLOW fall 7\n")
    assert film.blows(log) == {"Up_Fall": [60]}
    assert film.join(ROOT, tmp_path, "cost", log, None) == ["the cost was not said"]
    assert film.join(ROOT, tmp_path, "cost", "ABOMINATION BODY FILM: COST among 12 of the dead, at 59600 triangles near: with", None) == []
    assert film.join(ROOT, tmp_path, "stills", log, None) == [f"no still {name}" for name in film.STILLS]


def test_no_call_in_the_import_gives_a_setting_the_name_of_a_parameter():
    """The first import stopped at `g.one("ComponentMask", source, ..., a=False)`: `one` had a parameter `a` of its own. Python finds such a clash only when the line runs, and it runs in the editor alone."""
    tree = ast.parse((ROOT / "tools" / "models" / "abomination_import.py").read_text(encoding="utf-8"))
    own = {f.name: {one.arg for one in f.args.args} for c in ast.walk(tree) if isinstance(c, ast.ClassDef) and c.name == "Graph" for f in c.body if isinstance(f, ast.FunctionDef)}
    assert {"node", "one", "two", "times"} <= set(own)
    calls = [c for c in ast.walk(tree) if isinstance(c, ast.Call) and isinstance(c.func, ast.Attribute) and c.func.attr in ("node", "one", "two") and isinstance(c.func.value, ast.Name) and c.func.value.id in ("g", "self")]
    clash = [(c.lineno, k.arg) for c in calls for k in c.keywords if k.arg in own[c.func.attr] - {"pin", "a_pin", "b_pin"}]
    assert len(calls) > 20 and not clash, clash
