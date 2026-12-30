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
#: What belongs to each part of the one model, by the whole part of a corner's first number.
PARTS = {part: [face for face in FACES if int(face[0][1][0]) == part] for part in range(shapes.TAIL + 1)}
WOUND = PARTS[shapes.WOUND]


def number(name: str) -> float:
    return float(re.search(rf"constexpr \w+ {name} = ([\d.]+)f?;", HEADER)[1])


def spread(faces, axis: int) -> float:
    return max(at[axis] for face in faces for at, _, _ in face) - min(at[axis] for face in faces for at, _, _ in face)


def test_the_game_loads_what_the_script_makes():
    asked = set(re.findall(r'TEXT\("/Game/Effects/(?:Meshes|Materials)/(\w+)\.', PLACED))
    models = set(re.findall(r'forms\.model\("(\w+)"', SCRIPT))
    materials = {f"M_Void_{name}" for name in re.findall(r'forms\.material\("(\w+)"', SCRIPT)}
    assert models == set(shapes.SHAPES)
    assert asked == models | materials


def test_the_game_tells_a_piece_as_many_numbers_as_the_material_reads():
    told = re.search(r"Numbers\.Append\(\{(Long.*?)\}\);", PLACED)[1].split(", ")
    assert told == ["Long", "Wide", "Own", "Stick", "Flash", "Shape", "SeeThrough"]
    assert len(told) == number("NumbersEach") == 7
    assert "float3 Size = float3(When.x, When.y, When.y);" in texts.MOVES
    assert "Told = float4(See, 1 + Shape.y, Glass ? saturate(Shape.x) : k, frac(When.z + In));" in texts.MOVES


def test_the_game_and_the_material_mean_the_same_piece():
    assert number("Shapes") == len(shapes.PIECES) == shapes.WOUND == 3
    assert (shapes.FLASH, shapes.TAIL) == (4, 5)
    assert "bool Glass = k < 2.5, Wound = k == 3, Flash = k == 4, Tail = k > 4.5;" in texts.MOVES
    # THE FLASH ALONE is asked for with the number after the last piece, and splinters with a stick below nought.
    assert "Number < 0 ? FCataclysmShardRainLook::Shapes" in PLACED and "Flash ? Shape.z > 2.5" in texts.MOVES
    assert "/*Stick=*/bWithATail ? -On : 0.0f" in PLACED and "Shape.x < 0" in texts.MOVES
    assert f"floor(In * {shapes.SPLINTERS})" in texts.MOVES and f"Off = On.y * {shapes.EDGE_CM:g}" in texts.SKIN


def test_the_skin_lies_where_both_sides_say():
    assert number("SkinAtCm") == shapes.SKIN_AT
    assert f"float3({shapes.SKIN_AT:g} * Size.x, 0, 0)" in texts.MOVES
    rim = [at for face in WOUND for at, on, _ in face if on[1] == 0.25]
    assert all(at[0] == shapes.SKIN_AT for at in rim)


def test_the_pieces_are_as_large_as_was_asked_for():
    """The coordinating session, 2026-12-30: 60 to 80 cm long, 15 to 20 wide, 40 to 50 still stick out."""
    for part, line in enumerate(shapes.PIECES):
        faces = PARTS[part]
        assert (min(at[0] for face in faces for at, _, _ in face), max(at[0] for face in faces for at, _, _ in face)) == (-50.0, 50.0)
        assert 60 <= 100 * number("DrawnLong") <= 80
        assert 15 <= spread(faces, 1) * number("DrawnWide") <= 20, part
        assert spread(faces, 2) < 0.5 * spread(faces, 1), "a piece of a pane and not a stake"
        assert len(line[0]) >= 9, "broken and not cut"
    assert 40 <= (50 + shapes.SKIN_AT) * number("DrawnLong") <= 50


def test_no_piece_is_like_the_next():
    outlines = [{(x, y) for x, y, _ in line} for line, _ in shapes.PIECES]
    assert all(len(one & other) <= 1 for at, one in enumerate(outlines) for other in outlines[at + 1:])


def test_the_glass_is_whole_and_turned_outward_and_the_wound_opens_toward_the_broken_end():
    for part in (0, 1, 2, shapes.TAIL):
        faces = PARTS[part]
        if part == shapes.TAIL:
            faces = [face for face in faces if face[0][1][0] == faces[0][0][1][0]]
        corners = [[tuple(round(one, 3) for one in at) for at, _, _ in face] for face in faces]
        edges = {(face[i - 1], face[i]) for face in corners for i in range(3)}
        assert edges and not [edge for edge in edges if edge[::-1] not in edges], part
        # WHAT IS CLOSED AND TURNED OUTWARD has a volume above nought.
        volume = sum(a[0] * (b[1] * c[2] - b[2] * c[1]) + a[1] * (b[2] * c[0] - b[0] * c[2]) + a[2] * (b[0] * c[1] - b[1] * c[0]) for a, b, c in corners) / 6
        assert volume > 20, part
    lips = [face for face in WOUND if min(on[1] for _, on, _ in face) in (0.25, 0.5)]
    assert lips and all(void_form_shapes.normal(face)[0] < 0 for face in lips)
    assert all(void_form_shapes.normal(face)[0] > 0 for face in PARTS[shapes.FLASH])
    assert all(math.isfinite(one) for face in FACES for at, _, _ in face for one in at)


def test_the_light_sits_on_the_broken_edge_and_the_middle_stays_black():
    for part in range(3):
        rim = [face for face in PARTS[part] if all(on[1] == 0 for _, on, _ in face)]
        assert len(rim) == 2 * len(shapes.PIECES[part][0]), "the broken edge itself is lit all round"
        # EVERY OTHER FACE begins at that edge, and its far corner lies beyond the light, which is 2 to 3 cm wide.
        assert all(max(on[1] for _, on, _ in face) * shapes.EDGE_CM > 3.5 for face in PARTS[part] if face not in rim)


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
