"""The script that makes the forms of the Void's Staff and the code that places them name the same things and mean the same by each number.

`generate_void_staff.py` runs inside the editor, so it is read here and not run. How the forms look is judged in pictures and a film.
"""
from __future__ import annotations

import math
import pathlib
import re
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import own_movements  # noqa: E402
import void_form_shapes  # noqa: E402
import void_staff_shapes as shapes  # noqa: E402
import void_staff_texts as texts  # noqa: E402

ABILITY = ROOT / "game/Source/Cataclysm/AbilitySystem"
SCRIPT = (ROOT / "tools/generate_void_staff.py").read_text(encoding="utf-8")
FORMS = (ROOT / "tools/generate_void_forms.py").read_text(encoding="utf-8")
PLACED = (ABILITY / "CataclysmVoidForm.cpp").read_text(encoding="utf-8")
ROWS = (ABILITY / "CataclysmSkillVisualsVoid.cpp").read_text(encoding="utf-8")
MOVES = (ABILITY / "CataclysmSkillMovementsVoid.cpp").read_text(encoding="utf-8")
MOVING = {"Ball": texts.BALL, "Lens": texts.LENS, "Stones": texts.STONES, "Sack": texts.SACK, "Fold": texts.FOLD}
#: The staff's skills, by the row of the design data.
SKILLS = ("Basic", "Support", "Heavy", "Ultimate", "Movement", "Special")


def test_the_script_makes_each_form_with_its_shape_and_its_reach():
    reaches = dict(re.findall(r'"(\w+)": ([\d.]+)', re.search(r"^REACHES = \{(.*?)\}", SCRIPT, re.MULTILINE)[1]))
    solid = set(re.findall(r'"(\w+)": \(texts\.', SCRIPT))
    clear = set(re.findall(r'clear\("(\w+)"\)', SCRIPT))
    assert set(reaches) == solid | clear == set(MOVING) == {name.removeprefix("SM_Void_") for name in shapes.SHAPES}
    # WHAT A FORM IS DRAWN OUTSIDE OF ITS REACH IS LEFT OUT by the engine: ten metres of No Way Out, fourteen more with twice and a half the area.
    assert float(reaches["Sack"]) >= 1000 * 1.5 * 2 and float(reaches["Fold"]) >= 1200 * 1.5


@pytest.mark.parametrize("name", MOVING)
def test_every_text_answers_all_that_the_nodes_ask_for(name):
    text = MOVING[name]
    assert re.search(r"\bBent = ", text) and re.search(r"\bTold = float4\(", text) and re.search(r"\breturn .+ - P;\n$", text)
    if name != "Lens":
        assert re.search(r"\bOn = ", text)
    # ALL PARTS OF ONE TEXT ARE ONE FUNCTION: `AGE` comes first, and what it names cannot be named again.
    named = set(re.findall(r"\b(?:float\d?|bool|int) (\w+) =", re.search(r'^AGE = """(.*?)"""', FORMS, re.MULTILINE | re.DOTALL)[1]))
    assert named == {"ClosingSeconds", "t", "Left", "Seed"}
    assert not named & set(re.findall(r"\b(?:float\d?|bool|int) (\w+)\b", text))
    assert text.count("{") == text.count("}") and text.count("(") == text.count(")")


def test_the_skins_name_nothing_twice():
    # EACH IS PUT BEHIND THE WET SKIN of every form, in one function.
    wet = re.search(r'^WET_ONLY = """(.*?)"""', FORMS, re.MULTILINE | re.DOTALL)[1]
    dots = "Dots"
    first = set(re.findall(r"\b(?:float\d?|bool) (\w+) =", wet))
    assert {"Deep", "Rim", "Skins"} <= first
    for text, before in ((texts.BALL_SKIN, first), (texts.STONES_SKIN, first | {dots}), (texts.SACK_SKIN, first | {dots})):
        assert not before & set(re.findall(r"\b(?:float\d?|bool) (\w+) =", text))


def test_the_game_and_the_material_mean_the_same_by_the_third_number():
    assert "Piece.Bend = Ask.bShrinks ? 1.0f : 0.0f;" in PLACED and "bool Shuts = Shape.z > 0.5;" in texts.WIDE
    assert "Piece.Bend = static_cast<float>(Ask.SackHalf);" in PLACED
    assert "Half = Shape.z < 0.5 ? 0 : Shape.z < 1.5 ? 1 : 2" in texts.SACK
    # A STONE IS A CHIP FROM THE FIRST SMALL ONE ON.
    assert f"bool Chip = k > {shapes.STONES - 0.5};" in texts.STONES


def test_the_closing_sack_begins_where_the_rising_one_ends():
    # BETWEEN THEM FALLS THE BLOW, and what is seen there must not jump.
    assert "smoothstep(0.0, 0.7, Part) : Half < 1.5 ? 1 :" in texts.SACK and "Runs = Half < 0.5 ? 0 : Half < 1.5 ? Part" in texts.SACK
    assert "Seed" not in texts.SACK and "Shape.x" in texts.SACK


def faces_of(name):
    return [face for face in shapes.SHAPES[name]() if len({tuple(round(one, 3) for one in at) for at, _, _ in face}) == 3]


def outward(faces):
    middle = [sum(at[i] for face in faces for at, _, _ in face) / 3 / len(faces) for i in range(3)]
    return all(sum(n * (sum(at[i] for at, _, _ in face) / 3 - middle[i]) for i, n in enumerate(void_form_shapes.normal(face))) > 0 for face in faces)


def test_what_is_closed_turns_its_front_outward():
    assert outward(faces_of("SM_Void_Ball"))
    stones: dict = {}
    for face in faces_of("SM_Void_Stones"):
        assert len({int(on[0]) for _, on, _ in face}) == 1
        stones.setdefault(int(face[0][1][0]), []).append(face)
    strands = range(shapes.STONES + shapes.CHIPS, shapes.STONES + shapes.CHIPS + shapes.STRANDS)
    assert set(stones) == set(range(strands.stop))
    assert all(outward(faces) for which, faces in stones.items() if which not in strands)
    for which in strands:
        for face in stones[which]:
            middle = [sum(at[i] for at, _, _ in face) / 3 for i in range(3)]
            assert void_form_shapes.normal(face)[1] * middle[1] + void_form_shapes.normal(face)[2] * middle[2] > 0


def test_the_wall_and_the_floor_turn_their_front_out_and_up():
    for face in faces_of("SM_Void_Sack"):
        middle = [sum(at[i] for at, _, _ in face) / 3 for i in range(2)]
        assert sum(n * m for n, m in zip(void_form_shapes.normal(face), middle, strict=False)) > 0
    assert all(void_form_shapes.normal(face)[2] > 0 for face in faces_of("SM_Void_Fold"))


def test_no_way_out_hides_nobody_until_it_shuts():
    """The coordinating session's answer of 2026-12-30: no higher than a hip, and only in the last two metres it closes over, for at most 0.6 seconds."""
    asked = re.search(r"/\*high\*/ ([\d.]+)f", ROWS)
    lasts = re.search(r"bBoth \? 2 : 1, bBoth \? [\d.]+f : ([\d.]+)f", ROWS)
    assert float(asked[1]) <= 95 and "Near = min(200," in texts.SACK
    assert float(lasts[1]) * 0.86 * (1 - 0.62) <= 0.6 and "(Runs - 0.62) / 0.30" in texts.SACK


def test_the_strands_of_the_well_begin_where_it_ends():
    first = shapes.STONES + shapes.CHIPS
    assert f"if (k > {first - 0.5})" in texts.STONES and f"(k - {first} +" in texts.STONES and f"/ {shapes.STRANDS} * 6.28" in texts.STONES
    assert "r = Shape.x - Long * u" in texts.STONES and "From = Shape.x * lerp(0.93, 1.0" in texts.STONES
    assert f"Told.z > {first - 0.5} ? 1" in texts.STONES_SKIN
    # TURNED AND NOT MIRRORED: a strand's own ahead is inward, so its own right has to be the other way round as well. Mirrored, only its inside would be drawn.
    signs = re.search(r"To = float3\(ca \* r ([+-]) sa \* P\.y \* Thick, sa \* r ([+-]) ca \* P\.y", texts.STONES)
    ahead, right = (-1.0, 0.0), {("+", "-"): (0.0, -1.0), ("-", "+"): (0.0, 1.0)}[signs.groups()]
    assert ahead[0] * right[1] - ahead[1] * right[0] > 0


def test_the_floor_is_creased_only_where_it_has_corners():
    along = {round(on[0], 6) for face in faces_of("SM_Void_Fold") for _, on, _ in face}
    assert all(any(math.isclose(step / (2 * shapes.FOLDS), at, abs_tol=1e-5) for at in along) for step in range(2 * shapes.FOLDS + 1))
    assert f"UV.x * {shapes.FOLDS}," in texts.FOLD and f"Shape.x / {2 * shapes.FOLDS}," in texts.FOLD
    # NO FOLD IS HIGHER THAN A KNEE.
    assert float(re.search(r"\* Shape\.x / 10, (\d+)\)", texts.FOLD)[1]) <= 50
    # NEVER STEEPER THAN HALF A RIGHT ANGLE: the camera looks down by 60 degrees and must see both slopes.
    assert float(re.search(r"min\(([\d.]+) \* Shape\.x", texts.FOLD)[1]) <= 1


def test_nothing_that_moves_is_thinner_than_three_centimetres():
    smallest = min(max(at[i] for face in faces_of("SM_Void_Stones") for at, on, _ in face if int(on[0]) == which)
                   - min(at[i] for face in faces_of("SM_Void_Stones") for at, on, _ in face if int(on[0]) == which)
                   for which in range(shapes.STONES + shapes.CHIPS) for i in (0, 1))
    chip = float(re.search(r"\(Chip \? ([\d.]+) \+", texts.STONES)[1])
    assert smallest * chip > 2.5, smallest * chip


def test_each_of_the_six_skills_has_its_own_look_and_its_own_movement():
    used: list = []
    for skill in SKILLS:
        clips = re.findall(rf'TEXT\("Void_Staff_{skill}"\), EPart::\w+, OURS\("(\w+)"\)', MOVES)
        assert clips, skill
        assert all(f"PM_Own_{clip}" in own_movements.every_clip() for clip in clips)
        used += clips
        if skill != "Special":
            assert re.search(rf'TEXT\("Void_Staff_{skill}"\), EMoment::\w+, &\w+, EForm::', ROWS), skill
    assert len(used) == len(set(used)), "two skills move alike"
    assert 'SkillRow = TEXT("Void_Staff_Special")' in (ABILITY / "CataclysmShardRainLook.cpp").read_text(encoding="utf-8")


def test_a_look_that_needs_a_wind_up_has_one():
    """Crush's ball shrinks and No Way Out's walls rise only until the blow falls. A clip without a strike would show neither."""
    clips = own_movements.every_clip()
    assert clips["PM_Own_Staff_Press"]["strike"] >= 0.6 and clips["PM_Own_Staff_Clap"]["strike"] >= 0.5
