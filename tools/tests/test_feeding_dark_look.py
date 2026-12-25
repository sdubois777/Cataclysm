"""The scripts that make what Feeding Dark is seen as and the code that places it name the same things and mean the same by each number.

`generate_feeding_dark.py` runs inside the editor, so it is read here and not run. How it looks is judged in pictures and a film.
"""
from __future__ import annotations

import math
import pathlib
import re
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import feeding_dark_shapes as shapes  # noqa: E402
import feeding_dark_texts as texts  # noqa: E402
import void_form_shapes  # noqa: E402

ABILITY = ROOT / "game/Source/Cataclysm/AbilitySystem"
SCRIPT = (ROOT / "tools/generate_feeding_dark.py").read_text(encoding="utf-8")
PLACED = (ABILITY / "CataclysmFeedingDarkLook.cpp").read_text(encoding="utf-8")
HEADER = (ABILITY / "CataclysmFeedingDarkLook.h").read_text(encoding="utf-8")
WAY = (ABILITY / "CataclysmSwimmersWay.h").read_text(encoding="utf-8")


def number(name: str, text: str = HEADER) -> float:
    return float(re.search(rf"constexpr \w+ {name} = ([\d.]+)f?;", text)[1])


def test_the_game_loads_what_the_script_makes():
    asked = set(re.findall(r'TEXT\("/Game/Effects/(?:Meshes|Materials)/(\w+)\.', PLACED))
    models = set(re.findall(r'forms\.model\("(\w+)"', SCRIPT))
    decals = {f"M_Void_{name}" for name in re.findall(r'decal\("(\w+)"', SCRIPT)}
    assert models == set(shapes.SHAPES)
    assert asked == models | {name.replace("SM_", "M_") for name in models} | decals


def test_every_number_the_game_sets_is_one_a_decal_reads():
    told = set(re.findall(r'ParameterValue\(TEXT\("(\w+)"\)', PLACED)) | {"BornAt"}
    numbers = set(re.findall(r'"(\w+)": -?[\dN]', SCRIPT))
    assert told == numbers | {"Middle", "Way", "Looks"}
    pairs = re.findall(r'TEXT\("(P\d)"\)', PLACED)
    assert pairs == [f"P{one}" for one in range(texts.PLACES // 2)]
    assert texts.PLACES == number("Places", WAY)
    for name in sorted(numbers - {"Shown"}) + ["Shown", "Way", "Looks", *pairs]:
        assert re.search(rf"\b{name}\b", texts.SWIMS + texts.RUNS), name


def test_the_jaws_meet_when_the_game_takes_the_body_away():
    from_, over = re.search(r"Shuts = saturate\(\(t - ([\d.]+)\) / ([\d.]+)\)", texts.JAWS).groups()
    assert float(from_) + float(over) == pytest.approx(number("ShutsAfterSeconds"))
    # THE ORDER: shut within 0.15 seconds, down within 0.25, and all of it 0.6 long.
    assert float(over) <= 0.15
    sinks = float(re.search(r"saturate\(Left / ([\d.]+)\)", texts.JAWS)[1])
    assert sinks <= 0.25 and number("BiteSeconds") == 0.6
    assert number("BreakSeconds") <= 1.0 and number("LumpSeconds") == 0.3


def test_a_decal_gives_no_light():
    assert "EMISSIVE" not in SCRIPT


@pytest.mark.parametrize("name", shapes.SHAPES)
def test_a_shape_has_whole_faces_and_places_within_its_pictures(name):
    faces = shapes.SHAPES[name]()
    assert 100 < len(faces) < 8000
    for face in faces:
        places = {corner[0] for corner in face}
        assert len(face) == 3 and all(math.isfinite(one) for place in places for one in place)
    if name == "SM_Void_Jaws":
        across = {corner[1][0] for face in faces for corner in face}
        assert min(across) >= 0 and max(across) <= shapes.OTHER_JAW + 1
        assert not any(1 < one < shapes.OTHER_JAW for one in across), "the material tells the two jaws apart by it"
        assert all(0 <= corner[1][1] <= 1 for face in faces for corner in face)


def test_the_jaws_stand_shut_and_their_teeth_cross():
    rim = [corner[0] for face in shapes.jaws() for corner in face]
    # SHUT IT IS A DOME about as high as it is wide, and reaches over a body that lies in it.
    assert 95 < max(place[2] for place in rim) < 115
    assert max(abs(place[0]) for place in rim) < 125
    teeth = [corner for face in shapes.jaws() for corner in face if corner[1][1] > 0.75]
    over = [corner for corner in teeth if (corner[0][0] < -3) == (corner[1][0] < 1.5)]
    assert len(over) > 40, "no tooth of one jaw reaches past the middle to the other"


def test_the_material_turns_each_slab_round_its_own_place():
    """The way a slab lies is worked out twice, in Python where it is built and in the shader where it is tipped."""
    many = shapes.LEANING
    assert f"(k + 0.24 * sin(k * 2.7)) / {many} * 6.2831853" in texts.BREAK
    assert f"k < {many}.5" in texts.BREAK
    assert f"min(floor(UV.x), {many + shapes.THROWN})" in texts.BREAK
    for one in range(1, many + 1):
        assert shapes.slab_turn(one) == pytest.approx((one + 0.24 * math.sin(one * 2.7)) / many * math.tau)


def test_the_broken_floor_keeps_its_sharp_edges():
    faces = shapes.broken()
    keys = {void_form_shapes.corner_key("SM_Void_Break", at, face, face[0][0]) for at, face in enumerate(faces)}
    assert len(keys) == len(faces)
