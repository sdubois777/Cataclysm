"""The script that makes Shard Rain's glass and the code that places it name the same things and mean the same by each number.

`generate_shard_rain.py` runs inside the editor, so it is read here and not run. How it looks is judged in pictures and a film.
"""
from __future__ import annotations

import math
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import own_movements  # noqa: E402
import shard_rain_shapes as shapes  # noqa: E402
import shard_rain_texts as texts  # noqa: E402
import void_form_shapes  # noqa: E402

ABILITY = ROOT / "game/Source/Cataclysm/AbilitySystem"
SCRIPT = (ROOT / "tools/generate_shard_rain.py").read_text(encoding="utf-8")
PLACED = (ABILITY / "CataclysmShardRainLook.cpp").read_text(encoding="utf-8")
HEADER = (ABILITY / "CataclysmShardRainLook.h").read_text(encoding="utf-8")
FACES = shapes.glass()
GLASS = [face for face in FACES if face[0][1][0] < 1]
WOUND = [face for face in FACES if face[0][1][0] >= 1]


def number(name: str) -> float:
    return float(re.search(rf"constexpr \w+ {name} = ([\d.]+)f?;", HEADER)[1])


def test_the_game_loads_what_the_script_makes():
    asked = set(re.findall(r'TEXT\("/Game/Effects/(?:Meshes|Materials)/(\w+)\.', PLACED))
    models = set(re.findall(r'forms\.model\("(\w+)"', SCRIPT))
    materials = {f"M_Void_{name}" for name in re.findall(r'forms\.material\("(\w+)"', SCRIPT)}
    assert models == set(shapes.SHAPES)
    assert asked == models | materials


def test_the_game_tells_a_piece_as_many_numbers_as_the_material_reads():
    told = re.search(r"Numbers\.Append\(\{(Long.*?)\}\);", PLACED)[1].split(", ")
    assert told == ["Long", "Wide", "Own", "Stick", "Flash", "0.0f", "SeeThrough"]
    assert len(told) == number("NumbersEach") == 7
    assert "float3 Size = float3(When.x, When.y, When.y);" in texts.MOVES
    assert "Told = float4(See, 1 + Shape.y, Wound ? 9 : Shape.x, When.z);" in texts.MOVES


def test_the_skin_lies_where_both_sides_say():
    assert number("SkinAtCm") == shapes.SKIN_AT
    assert f"float3({shapes.SKIN_AT:g} * Size.x, 0, 0)" in texts.MOVES
    rim = [at for face in WOUND for at, on, _ in face if on[1] == 0.25]
    assert all(at[0] == shapes.SKIN_AT for at in rim)


def test_it_is_a_long_thin_piece_with_a_point_and_as_long_as_the_numbers_are_a_share_of():
    along, side, up = ([at[i] for face in GLASS for at, _, _ in face] for i in range(3))
    assert (min(along), max(along)) == (-50.0, 50.0)
    assert 15 < max(side) - min(side) < 20
    assert max(up) - min(up) < 0.5 * (max(side) - min(side)), "a piece of a pane and not a stake"
    # WHAT MOVES IS NEVER THINNER THAN 3 CM, seen from its flat side, where it is as wide as the game draws it.
    assert (max(side) - min(side)) * min(number("FliesWide"), number("StuckWide")) > 3 * 3


def test_the_glass_is_whole_and_turned_outward_and_the_wound_opens_toward_the_broken_end():
    middle = [sum(at[i] for face in GLASS for at, _, _ in face) / 3 / len(GLASS) for i in range(3)]
    corners = [[tuple(round(one, 3) for one in at) for at, _, _ in face] for face in GLASS]
    edges = {(face[i - 1], face[i]) for face in corners for i in range(3)}
    assert not [edge for edge in edges if edge[::-1] not in edges]
    for face in GLASS:
        away = sum(n * (sum(at[i] for at, _, _ in face) / 3 - middle[i]) for i, n in enumerate(void_form_shapes.normal(face)))
        assert away > 0
    lips = [face for face in WOUND if min(on[1] for _, on, _ in face) in (0.25, 0.5)]
    assert lips and all(void_form_shapes.normal(face)[0] < 0 for face in lips)
    assert all(math.isfinite(one) for face in FACES for at, _, _ in face for one in at)


def test_the_glass_keeps_its_sharp_edges():
    keys = {void_form_shapes.corner_key("SM_Void_Glass", at, face, face[0][0]) for at, face in enumerate(FACES)}
    assert len(keys) == len(FACES)


def test_the_first_throw_comes_when_the_staff_is_up_and_what_is_sent_off_moves_no_foot():
    clips = own_movements.every_clip()
    first = clips["PM_Own_Staff_Rain"]
    assert first["strike"] <= 0.2
    for name in ("PM_Own_Staff_Rain", "PM_Own_Staff_Send_Over", "PM_Own_Staff_Send_Out"):
        assert not any("foot_l" in key and key["foot_l"] != (0.0, 0.0, 0.0) for key in clips[name]["keys"]), name
        assert all(key["blade"][2] > 0.9 for key in clips[name]["keys"] if 0.0 < key["at"] < clips[name]["seconds"]), f"{name}: the staff stands upright"
