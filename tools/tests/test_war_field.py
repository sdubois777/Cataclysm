"""The ground of War's battlefield: what three files have to agree on.

`tools/models/war_mud.py` draws the pictures, `tools/generate_war_field.py` holds the material's words that read them, and `CataclysmFieldSoil` writes what a
floor says about itself. A change on one side alone shows as prints in the wrong place, or as ground that lies under water.
"""
from __future__ import annotations

import ast
import importlib
import pathlib
import re
import sys

import pytest

np = pytest.importorskip("numpy")

ROOT = pathlib.Path(__file__).resolve().parents[2]
DUNGEON = ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"
GENERATOR = ROOT / "tools" / "generate_war_field.py"


@pytest.fixture(scope="module")
def mud():
    sys.path.insert(0, str(ROOT / "tools" / "models"))
    try:
        yield importlib.import_module("war_mud")
    finally:
        sys.path.remove(str(ROOT / "tools" / "models"))


@pytest.fixture(scope="module")
def generator():
    """The generator's plain values, without the editor that it runs in."""
    made = {}
    for node in ast.parse(GENERATOR.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and node.targets[0].id in ("PICTURES", "FLOOR", "LOOKS", "GROUND", "READ", "HAZE", "HAZED", "SOWN"):
            made[node.targets[0].id] = ast.literal_eval(node.value)
    return made


@pytest.fixture(scope="module")
def header():
    return (DUNGEON / "CataclysmFieldSoil.h").read_text(encoding="utf-8")


def held(header: str, name: str) -> float:
    return float(re.search(rf"{name} = (-?[\d.]+)f?", header).group(1))


def test_the_material_reads_the_pictures_as_they_were_written(mud, generator):
    assert {name: list(pair) for name, pair in mud.HELD.items()} == generator["READ"]


def test_the_sun_of_the_pictures_is_the_sun_of_the_strip(mud):
    x, y, z = map(float, re.search(r"SunGoes\(([^)]*)\)", (DUNGEON / "CataclysmFieldStripFilm.cpp").read_text(encoding="utf-8")).group(1).split(","))
    # The pictures count to the right first, the world up the screen.
    assert (y, x, z) == pytest.approx(tuple(mud.SUN))


def test_the_sun_of_the_pictures_is_the_sun_of_the_field(mud):
    x, y, z = map(float, re.search(r"SunGoes = FVector\(([^)]*)\)", (DUNGEON / "CataclysmFieldGround.cpp").read_text(encoding="utf-8")).group(1).split(","))
    assert (y, x, z) == pytest.approx(tuple(mud.SUN))


def test_the_haze_begins_below_the_deepest_trench(generator, header):
    assert float(re.search(r"Down - (\d+)", generator["HAZE"]).group(1)) > held(header, "TrenchDeepCm")
    assert "HAZE" in generator["GROUND"] and "HAZED" in generator["GROUND"]


def test_everything_the_field_sets_on_its_small_things_is_in_their_material(generator):
    ground = (DUNGEON / "CataclysmFieldGround.cpp").read_text(encoding="utf-8")
    names = re.findall(r"Own->Set\w+ParameterValue\(TEXT\(\"(\w+)\"\)", ground)
    assert len(names) == 2
    for name in names:
        assert re.search(rf"\b{name}\b", generator["SOWN"]), name


def test_the_floors_film_and_its_script_mean_the_same_pictures_and_states():
    film = (DUNGEON / "CataclysmFieldFloorFilm.cpp").read_text(encoding="utf-8")
    script = ast.parse((ROOT / "tools" / "war_field_floor.py").read_text(encoding="utf-8"))
    told = {node.targets[0].id: node.value for node in script.body if isinstance(node, ast.Assign)}
    places = re.findall(r'TEXT\("(\w+)"\)', re.search(r"PlaceNames\[\] = \{(.*?)\};", film, re.S).group(1))
    assert [*places, "above"] == list(ast.literal_eval(told["PLACES"]))
    assert len(re.findall(r"TEXT\(", re.search(r"States\[\] = \{(.*?)\};", film, re.S).group(1))) == ast.literal_eval(told["STATES"])


def test_the_material_reads_water_as_the_floor_writes_it(generator, header):
    driest, deepest = held(header, "DriestCm"), held(header, "DeepestCm")
    span, low = map(float, re.search(r"F\.r \* (\d+) - (\d+)", generator["GROUND"]).groups())
    assert (span, -low) == (deepest - driest, driest)
    trench = float(re.search(r"Below - (\d+), InTrench", generator["GROUND"]).group(1))
    assert 0 < held(header, "TrenchWaterCm") - trench < 10, "the model is cut off at the water's level, and the material must find it under water there"


def test_the_squares_of_the_prints_are_as_large_on_both_sides(mud, generator, header):
    assert held(header, "PrintCm") == mud.STEP == float(re.search(r"Squares = W / (\d+)", generator["GROUND"]).group(1))
    assert int(held(header, "PrintLays")) * 4 == int(re.search(r"Ask < (\d+)", generator["GROUND"]).group(1))


def test_everything_the_game_sets_is_in_the_material(generator):
    told = re.findall(r"Set(?:Scalar|Texture)ParameterValue\(TEXT\(\"(\w+)\"\)", (DUNGEON / "CataclysmFieldSoilModels.cpp").read_text(encoding="utf-8"))
    assert {"Fields", "More", "Steps", "PrintsX"} <= set(told)
    for name in (*told, "Ruts0", "Ruts1", "Ruts2", *generator["FLOOR"], *generator["LOOKS"]):
        assert re.search(rf"\b{name}\b", generator["GROUND"]), name


def test_a_print_ends_inside_its_square(mud):
    table = mud.prints()
    ways, across = mud.WAYS, mud.ACROSS
    assert table.shape[:2] == (2 * mud.AGES * across, ways * across)
    for k in range(2 * mud.AGES * ways):
        one = table[k // ways * across : (k // ways + 1) * across, k % ways * across : (k % ways + 1) * across, 0]
        assert np.abs(np.concatenate((one[0], one[-1], one[:, 0], one[:, -1]))).max() < 0.01, k
        # THE OLDER, the flatter.
        assert one.min() < (-0.9, -0.9, -0.3, -0.2)[k // (2 * ways)], k


def test_the_material_finds_a_print_in_the_table_where_it_was_drawn(mud, generator):
    mask, shift, wide, high = map(int, re.search(r"float2\(Which & (\d+), Which >> (\d+)\) \+ From / 40 \+ 0\.5\) / float2\((\d+), (\d+)\)", generator["GROUND"]).groups())
    assert (mask + 1, 1 << shift, wide, high) == (mud.WAYS, mud.WAYS, mud.WAYS, 2 * mud.AGES)


def test_the_material_reads_how_far_its_picture_is_moved_up_a_bank(generator, header):
    assert held(header, "HighestRaisedCm") == float(re.search(r"More4\.a \* (\d+) - ", generator["GROUND"]).group(1))


def test_the_tiles_close_on_themselves(mud):
    for dug in (False, True):
        height = mud.earth(dug)[..., 0]
        across = np.abs(height[:, 0] - height[:, -1]).mean()
        assert across < 1.6 * np.abs(np.diff(height, axis=1)).mean()
