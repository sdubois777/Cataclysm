"""The pieces of the Void's town: that each keeps its measures, that the game's table tells what they are, and that the game's eyes do what the drawn ones do.

The pieces are made by `tools/models/void_piece_*.py`, written out by `void_town_export.py`, brought in by `tools/generate_void_pieces.py` and read by the game
from `CataclysmTownPieceRows.inl`, which is made from the pieces. Making all of them takes about half a minute, so it is done once.
"""
from __future__ import annotations

import importlib
import pathlib
import re
import sys

import pytest

np = pytest.importorskip("numpy")

ROOT = pathlib.Path(__file__).resolve().parents[2]
MODELS = ROOT / "tools" / "models"
DUNGEON = ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"
GENERATOR = ROOT / "tools" / "generate_void_pieces.py"
#: The most triangles a kind may have: the coordinator's budgets of 2026-12-31 and 2027-01-01.
MOST = {"House": 16000, "HouseRuin": 7000, "HouseLow": 3900, "Heap": 3100, "Wall": 2500, "Corner": 2500, "Buttress": 2500, "Door": 2500, "Column": 1600, "Drum": 1600, "Altar": 1600, "Tomb": 1600, "Rafters": 2500,
        "ArmStanding": 6000, "ArmOverEdge": 6000, "ArmRoundHouse": 6000, "ArmToCity": 6000, "GrowthOnGround": 2500, "GrowthOnWall": 2500, "Sac": 400, "Slime": 500,
        "Fountain": 7000, "FountainEye": 400, "Well": 3000, "Stall": 3000, "Wagon": 3000, "Bench": 300, "Small": 1000, "OnRuinFloor": 2000, "Plate": 2000, "Sunken": 1500, "City": 20}


@pytest.fixture(scope="module")
def out():
    sys.path.insert(0, str(MODELS))
    try:
        yield importlib.import_module("void_town_export")
    finally:
        sys.path.remove(str(MODELS))


@pytest.fixture(scope="module")
def made(out):
    return {name: out.piece(name) for name in out.CATALOGUE}


@pytest.fixture(scope="module")
def told(out, made):
    first, out.piece = out.piece, made.__getitem__
    try:
        return {name: out.told(name) for name in out.CATALOGUE}
    finally:
        out.piece = first


def test_the_table_is_what_the_pieces_are(out, told):
    assert out.TABLE.read_text(encoding="utf-8") == out.table(told), "make it again: python tools/models/void_town_export.py table"


def test_every_piece_is_in_the_table_once_and_the_table_has_no_other(out):
    held = re.findall(r'^\{TEXT\("(\w+)"\)', out.TABLE.read_text(encoding="utf-8"), re.M)
    assert held == list(out.CATALOGUE)
    assert len(set(held)) == len(held) == 100


def test_no_piece_has_more_triangles_than_its_kind_may(told):
    assert {one["kind"] for one in told.values()} == set(MOST)
    assert not {name: one["triangles"] for name, one in told.items() if one["triangles"] > MOST[one["kind"]]}


def test_each_piece_stands_on_the_ground_about_its_origin(told):
    for name, one in told.items():
        (x0, y0, z0), (x1, y1, _) = one["low"], one["high"]
        assert z0 < 60 or name in ("rafters", "fountain_eye"), f"{name} floats"
        if one["look"] in ("House", "Chapel") and name not in ("buttress", "rafters"):
            assert -25 < z0 < 0, f"{name} begins at {z0}"
            assert x0 < 0 < x1 and y0 < 0 < y1, name
        for cell, low, high in zip(one["cells"], (x0, y0), (x1, y1), strict=True):
            # A ROOF or what fell may reach over the lane by up to 1.1 m, a heap and steps by less.
            assert not cell or (low > -cell * 200 - 110 and high < cell * 200 + 110), f"{name} reaches from {low} to {high} on {cell} cells"


def test_what_stops_a_body_lies_where_something_is_drawn(told):
    for name, one in told.items():
        assert len(one["boxes"]) <= 3
        for x, y, half_x, half_y, _, high in one["boxes"]:
            assert half_x > 15 and half_y > 15 and high > 22, name
            assert one["low"][0] - 40 < x < one["high"][0] + 40 and one["low"][1] - 40 < y < one["high"][1] + 40, name
        if not one["boxes"]:
            assert one["high"][2] <= 22 or one["kind"] in ("Rafters", "ArmStanding", "ArmToCity", "GrowthOnWall", "Slime", "FountainEye", "OnRuinFloor", "Sunken"), f"{name} is {one['high'][2]} cm high and stops nobody"


def test_every_face_keeps_to_one_panel_of_its_picture(out, made):
    for name, (_, _, _, laid, *_) in made.items():
        panels = importlib.import_module("void_piece_atlas").PANELS if out.look_of(name) == "House" else out.chapel.PANELS if name in out.chapel.CATALOGUE else importlib.import_module("void_piece_thing_set").PANELS if out.look_of(name) in ("Things", "Sunken") else None if name == "city" else out.living.PANELS
        low, high, inside = laid.min(1), laid.max(1), False
        if panels is None:
            assert low.min() > 0 and high.max() < out.SIZE, "the city's sheet keeps to its picture"
            continue
        for p in panels.values():
            inside = inside | ((low >= (p.left - 4.01, p.low - 4.01)).all(1) & (high <= (p.left + p.wide + 4.01, p.low + p.high + 4.01)).all(1))
        assert np.all(inside), f"{name}: {np.count_nonzero(~inside)} faces leave their panel and would show another material"


def test_an_eye_of_the_game_does_what_the_drawn_one_does(out, made):
    eyes = 0
    for name in ("arm_stand_2", "arm_edge_1", "arm_house_1"):
        piece = made[name]
        file = out.kept(name)
        for open_ in (1.0, 0.45, 0.0):
            drawn = out.to_the_game(out.living.moved(piece, open_)[0])
            assert np.abs(out.seen_by_the_game(file, open_) - drawn).max() < 0.05, f"{name}, {open_} open"
        # THE BALL: a player aside and higher is looked at, and the drawing's own turn by the same angles gives the same corners.
        hinge, pivot, lid = piece[6], piece[5], piece[7]
        ball = (np.linalg.norm(hinge, axis=1) > 0.5) & (lid == 0)
        for middle in np.unique(pivot[ball], axis=0):
            mine = ball & (pivot == middle).all(1)
            z = hinge[mine][0]
            x = np.cross((0, 0, 1.0) if abs(z[2]) < 0.94 else (0, 1.0, 0), z)
            x /= np.linalg.norm(x)
            y = np.cross(z, x)
            way = z * np.cos(0.2) * np.cos(0.4) + x * np.cos(0.2) * np.sin(0.4) + y * np.sin(0.2)
            seen = out.seen_by_the_game(file, 1.0, out.to_the_game(middle + 500 * way))
            drawn = out.to_the_game(out.living.moved(piece, 1.0, (0.2, 0.4))[0])
            assert np.abs(seen - drawn)[mine].max() < 0.05
            assert np.abs(seen - out.to_the_game(piece[0]))[mine].max() > 2, "it does turn"
            eyes += 1
    assert eyes == 9


def test_the_material_takes_the_same_steps_as_the_script():
    """`seen_by_the_game` stands for `MOVES`; a number changed in one alone would make the test above say nothing of the game."""
    moves = re.search(r'MOVES = """(.*?)"""', GENERATOR.read_text(encoding="utf-8"), re.S).group(1)
    script = (MODELS / "void_town_export.py").read_text(encoding="utf-8")
    for there, here in (("-Lid * (Long - 0.86) * (1 - Open)", "-lid[i] * (long - 0.86) * (1 - open_)"), ("-0.55, 0.55", "-0.55, 0.55"), ("-0.25, 0.25", "-0.25, 0.25"), ("smoothstep(-0.5, 0.1,", "+ 0.5) / 0.6")):
        assert there in moves and here in script


def test_every_look_of_the_table_is_made(out):
    text = GENERATOR.read_text(encoding="utf-8")
    looks = set(re.findall(r'^    "(\w+)": \("(?:Stone|Living|Growth|City)"', text, re.M))
    header = (DUNGEON / "CataclysmTownPieces.h").read_text(encoding="utf-8")
    declared = re.sub(r"/\*.*?\*/|//[^\n]*", "", re.search(r"enum class ECataclysmTownPieceLook : uint8\s*\{(.*?)\};", header, re.S).group(1), flags=re.S)
    assert looks == set(re.findall(r"\w+", declared)) == {out.look_of(name) for name in out.CATALOGUE}


def test_the_game_asks_for_what_the_importer_makes():
    text = GENERATOR.read_text(encoding="utf-8")
    game = (DUNGEON / "CataclysmTownPieces.cpp").read_text(encoding="utf-8")
    here = re.search(r'^HERE = "([^"]+)"', text, re.M).group(1)
    assert f"{here}/SM_Void_%s" in game and f"{here}/MPC_Void_Town" in game
    assert 'f"SM_Void_{name}"' in text and '"MPC_Void_Town"' in text
    assert 'TEXT("Player")' in game and '"parameter_name", "Player"' in text
    film = (DUNGEON / "CataclysmTownPiecesFilm.cpp").read_text(encoding="utf-8")
    for name in re.findall(r'SetScalarParameterValue\(TEXT\("(\w+)"\)', film):
        assert f'number(g, "{name}"' in text


def test_the_runner_waits_for_every_picture_the_game_takes():
    sys.path.insert(0, str(ROOT / "tools"))
    try:
        runner = importlib.import_module("void_town_pieces")
    finally:
        sys.path.remove(str(ROOT / "tools"))
    film = (DUNGEON / "CataclysmTownPiecesFilm.cpp").read_text(encoding="utf-8")
    assert tuple(re.findall(r'\bEye\(TEXT\("(\w+)"\)', film)) == runner.EYES
    starts = [start for group, _ in runner.SHEETS.values() for start in group]
    assert len(runner.names()) == 100
    assert all(sum(name.startswith(start) for start in starts) == 1 for name in runner.names())


@pytest.mark.parametrize("name", ["T_Void_house_colour", "T_Void_chapel_colour", "T_Void_living_colour", "T_Void_things_colour", "T_Void_city_colour", "MPC_Void_Town", "M_Void_Stone", "M_Void_Living", "M_Void_Growth", "M_Void_City"])
def test_what_the_importer_made_is_there_or_still_to_be_made(name):
    folder = ROOT / "game" / "Content" / "Models" / "VoidTown" / "Pieces"
    if not folder.is_dir():
        pytest.skip(f"{folder} is not there: the pieces were not imported yet")
    file = folder / f"{name}.uasset"
    assert file.is_file()
    head = file.read_bytes()[:8]
    if head.startswith(b"version"):
        pytest.skip(f"{file} is a pointer of Git LFS here")
    assert head[:4] == b"\xc1\x83\x2a\x9e"
