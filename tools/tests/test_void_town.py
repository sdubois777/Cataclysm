"""The ground of the Void's town: what the game's half holds of the drawing's, and that the drawing keeps the order's limits.

The picture of the paving is drawn by `tools/models/void_ground.py`; `CataclysmTownSoil.cpp` lays the pale rings between its rows and must know where
those lie, and `tools/generate_void_town.py` undoes what `Dress` writes. A change on one side alone shows as cut stones or as ground that is not there.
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
SOIL = ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmTownSoil"
GENERATOR = ROOT / "tools" / "generate_void_town.py"


@pytest.fixture(scope="module")
def ground():
    sys.path.insert(0, str(MODELS))
    try:
        yield importlib.import_module("void_ground")
    finally:
        sys.path.remove(str(MODELS))


def numbers_in(text: str) -> list[float]:
    return [float(one) for one in re.findall(r"(\d+\.\d+)f", text)]


def test_the_game_knows_where_the_rows_of_the_picture_lie(ground):
    held = numbers_in(re.search(r"RowSides\[\] = \{([^}]*)\}", SOIL.with_suffix(".cpp").read_text(encoding="utf-8")).group(1))
    _, sides = ground._cells(np.random.default_rng(7))
    assert len(held) == ground.SETTS + 1
    assert held == pytest.approx(list(sides[:ground.SETTS + 1]), abs=0.001)


def test_the_limits_are_the_same_on_both_sides(ground):
    header = SOIL.with_suffix(".h").read_text(encoding="utf-8")
    held = [float(re.search(rf"{name} = ([\d.]+)f", header).group(1)) for name in ("MostPastCm", "LeastPastCm", "MostPavedCm", "WidestCrackCm")]
    assert held == [ground.MOST_PAST, ground.LEAST_PAST, ground.MOST_PAVED, ground.WIDEST_CRACK] == [150, 12, 60, 30]


def test_the_drawn_ground_keeps_the_limits(ground):
    cells = np.array([[0, 0, 1, 1, 0, 0], [0, 1, 1, 1, 1, 0], [1, 1, 1, 1, 1, 1], [0, 0, 1, 1, 1, 1]], bool)
    floor = ground.Floor(cells, 5, [])
    drawn, crack = floor.line > 0, floor.crack < 4.5
    assert not (~drawn & (floor.past <= 10) & ~crack).any(), "no ground and no crack where a body can stand"
    assert not (drawn & (floor.past > 150)).any()
    assert not (drawn & (floor.past > 60) & (floor.height > -13)).any()
    assert not ((floor.past <= 0) & (floor.height < 0)).any()
    assert floor.reach.max() + 9 <= 60.01


@pytest.mark.parametrize("name", ["Fields", "Whose", "Layings", "FromX", "FromY", "SpanX", "SpanY", "FloorAt", "Seed", "HoleX", "HoleY", "HoleDeep", "HoleWide"])
def test_every_name_the_game_sets_is_in_the_material(name):
    game = "".join((SOIL.parent / file).read_text(encoding="utf-8") for file in ("CataclysmTownSoil.cpp", "CataclysmTownGround.cpp"))
    assert f'Value(TEXT("{name}")' in game
    assert f'"{name}"' in GENERATOR.read_text(encoding="utf-8")


def test_the_runner_waits_for_every_picture_the_game_takes():
    sys.path.insert(0, str(ROOT / "tools"))
    try:
        runner = importlib.import_module("void_town_floor")
    finally:
        sys.path.remove(str(ROOT / "tools"))
    film = (SOIL.parent / "CataclysmTownFloorFilm.cpp").read_text(encoding="utf-8")
    assert set(re.findall(r'Add\(TEXT\("(\w+)"\)', film)) | set(re.findall(r'TEXT\("(\w+)"\)', re.search(r"Names\[\] = \{([^}]*)\}", film).group(1))) == {
        *runner.PLACES}
    assert tuple(re.findall(r'TEXT\("(\w+)"\)', re.search(r"Called\[\] = \{([^}]*)\}", film).group(1))) == runner.LAST
    assert tuple(re.findall(r'TEXT\("(\w+)"\)', re.search(r"InShort\[\] = \{([^}]*)\}", film).group(1))) == runner.SHORT
    assert set(runner.SHORT) < set(runner.VIEWS) and 'Told.Name = TEXT("light");' in film
    assert len(re.findall(r'TEXT\("', re.search(r"States\[\] = \{(.*?)\};", film, re.S).group(1))) == runner.STATES


def test_the_game_asks_for_the_materials_that_are_made():
    made = set(re.findall(r'begun\("(\w+)"', GENERATOR.read_text(encoding="utf-8"))) | {"Small", "Drifting"}
    town = (SOIL.parent / "CataclysmTownGround.cpp").read_text(encoding="utf-8")
    files = re.search(r"TownGround::Files\(\)\s*\{(.*?)\n\}", town, re.S).group(1)
    assert set(re.findall(r'TEXT\("(\w+)"\)', files)) == made
    assert "CataclysmTownPieces::All()" in files and "MPC_Void_Town" in files
    wears = re.search(r"SownWears\[.*?\] = \{(.*?)\};", town, re.S).group(1)
    assert set(re.findall(r'TEXT\("(\w+)"\)', wears)) < made


def test_every_number_the_game_gives_what_is_sown_is_in_its_material():
    words = GENERATOR.read_text(encoding="utf-8")
    town = (SOIL.parent / "CataclysmTownGround.cpp").read_text(encoding="utf-8")
    for name in ("Tint", "Far", "FloorAt"):
        assert f'ParameterValue(TEXT("{name}")' in town and (f'number(g, "{name}"' in words or f'parameter_name="{name}"' in words)


def test_the_folder_holds_only_what_is_still_made():
    folder = ROOT / "game" / "Content" / "Models" / "VoidTown"
    made = {"Ground", "Torn", "Depth", "Small", "Drifting", "Grass", "Dust"}
    assert {path.stem.removeprefix("M_Void_") for path in folder.glob("M_*.uasset")} <= made
