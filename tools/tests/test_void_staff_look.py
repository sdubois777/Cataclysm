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
    for text, before in ((texts.STONES_SKIN, first | {dots}), (texts.SACK_SKIN, first | {dots})):
        assert not before & set(re.findall(r"\b(?:float\d?|bool) (\w+) =", text))
    # THE BALL'S STANDS ALONE: a hole has no wet skin.
    assert '"Ball": (texts.BALL, texts.BALL_SKIN, False)' in SCRIPT and '"Stones": (texts.STONES, forms.WET + texts.STONES_SKIN, False)' in SCRIPT


def test_the_game_and_the_material_mean_the_same_by_the_third_number():
    assert "Piece.Bend = Ask.bShrinks ? 1.0f : 0.0f;" in PLACED and "bool Shuts = Shape.z > 0.5," in texts.WIDE
    assert "Piece.Bend = 2.0f;" in PLACED and "Dark = Shape.z > 1.5" in texts.WIDE and "Told = float4(Shape.z," in texts.LENS
    # THE LIGHT THAT RAN INTO CRUSH'S FIST went out with the ring round it (2026-12-30): nothing is told 3.
    assert "bRunsIn" not in PLACED + ROWS and not re.search(r"(Shape\.z|Told\.x) > 2\.5", texts.WIDE + texts.LENS + texts.LENS_LIGHT + texts.LENS_BENDS)
    # STONES RUN INTO A HOLE, or once into Crush's fist.
    assert "Ask.Form == ECataclysmVoidForm::Stones)\n\t\t{\n\t\t\tPiece.Bend = Ask.bShrinks ? 1.0f : 0.0f;" in PLACED and "Fist = Shape.z > 0.5;" in texts.STONES
    assert "Piece.Bend = static_cast<float>(Ask.SackHalf);" in PLACED
    assert "Half = Shape.z < 0.5 ? 0 : Shape.z < 1.5 ? 1 : 2" in texts.SACK
    # A STONE IS A CHIP FROM THE FIRST SMALL ONE ON.
    assert f"bool Chip = k > {shapes.STONES - 0.5}, " in texts.STONES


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
    assert set(stones) == set(range(shapes.STONES + shapes.CHIPS))
    assert all(outward(faces) for faces in stones.values())


def test_the_wall_and_the_floor_turn_their_front_out_and_up():
    for face in faces_of("SM_Void_Sack"):
        middle = [sum(at[i] for at, _, _ in face) / 3 for i in range(2)]
        assert sum(n * m for n, m in zip(void_form_shapes.normal(face), middle, strict=False)) > 0
    assert all(void_form_shapes.normal(face)[2] > 0 for face in faces_of("SM_Void_Fold"))


def test_no_way_out_hides_nobody_until_it_shuts():
    """The coordinating session's answers of 2026-12-30: no higher than a hip, only in the last two metres it closes over, for at most 0.6 seconds, and of those it stands
    shut for about 0.2."""
    asked = re.search(r"/\*high\*/ ([\d.]+)f", ROWS)
    lasts = float(re.search(r"bBoth \? 2 : 1, bBoth \? [\d.]+f : ([\d.]+)f", ROWS)[1])
    takes = lasts * float(re.search(r"\(Half < 0\.5 \? 1 : ([\d.]+)\)", texts.SACK)[1])
    begins, shut = map(float, re.search(r"Shut = smoothstep\(([\d.]+), ([\d.]+), Runs\)", texts.SACK).groups())
    falls, over = map(float, re.search(r"Drops = Half < 0\.5 \? 0 : smoothstep\(0\.0, ([\d.]+), t - Takes \* ([\d.]+)\)", texts.SACK).groups())
    assert float(asked[1]) <= 95 and "Near = min(200," in texts.SACK
    assert 0.15 <= takes * (over - shut) <= 0.25
    assert takes * (over - begins) + falls <= 0.62
    assert takes * over + falls <= lasts, "it lies on the floor before it is taken away"


def test_the_shut_sack_ends_in_one_point():
    """A line bent by `k` in all and `L` long comes in by L (1 - cos k) / k: at least as far as its foot is from the middle."""
    k = float(re.search(r"lerp\(0\.35 \+ 0\.75 \* In, ([\d.]+), Shut\)", texts.SACK)[1])
    long = float(re.search(r"Reach \* ([\d.]+), Shut\) \* Up", texts.SACK)[1])
    assert 1.0 <= long * (1 - math.cos(k)) / k <= 1.15
    wide, fuller = 160, float(re.search(r"lerp\(1, ([\d.]+), Shut\)", texts.SACK)[1])
    assert f"min({wide}, Edge * 0.5), Shut)" in texts.SACK
    assert 200 <= wide * long * math.sin(k) / k * fuller <= 280, "over a man's head and not over two"
    # AND ALSO OVER ONE who stands 90 cm from the middle: how high the line is where it is that far in.
    turned = math.acos(1 - (wide - 90) * k / (wide * long))
    assert wide * long / k * math.sin(turned) * fuller >= 180


def test_nothing_violet_runs_along_the_sack():
    """Its edge and its rim were violet, and the low wall of the first moment was one lilac band (2026-12-30)."""
    violet = [line for line in texts.SACK_SKIN.splitlines() if "Violet" in line]
    assert len(violet) == 1 and "Violet * Violet * Folds" in violet[0] and "Folds = pow(1 - Deep," in texts.SACK_SKIN
    assert "Rim" not in texts.SACK_SKIN and "Glow *" not in texts.SACK_SKIN


def test_the_well_has_no_strands():
    assert "47.5" not in texts.STONES + texts.STONES_SKIN and not hasattr(shapes, "STRANDS")


def test_crush_hangs_as_long_as_the_game_says_and_has_no_grain():
    hangs = float(re.search(r"HangsSeconds = ([\d.]+)f", (ABILITY / "CataclysmVoidForm.h").read_text(encoding="utf-8"))[1])
    assert f"const float Hangs = {hangs:g};" in texts.WIDE and 0.15 <= hangs <= 0.25
    assert "InterleavedGradientNoise" not in texts.LENS_LIGHT + texts.LENS_BENDS
    # THE CRUMBS ARE IN THE FIST AS THE BLOW FALLS, which is that long before their time ends.
    assert f"Ends = max(When.y - {hangs:g}, 0.1)" in texts.STONES
    assert "Form(EForm::Stones, Scene.Place.At, Scene.Place.At, Scene.Place.RadiusCm, FistCm, Seconds + Hangs)" in ROWS


def test_pressed_space_has_no_edge_no_ring_and_no_disc():
    """Crush was a see-through grey disc with a violet ring, and the basic attack a black ball in a white ring (the coordinating session, 2026-12-30)."""
    # NOTHING AT ITS RIM, where the line of sight only touches it, AND NOTHING WHERE IT MEETS THE FLOOR.
    assert "float Space = Face * Face * Face * Floor * Floor;" in texts.PRESSED
    assert "float Floor = Crush ? saturate(max(Nn.z * R + 95 * Fall * Fall, 0) / max(V.z, 0.2) / R) : 1;" in texts.PRESSED
    assert "Dark ? 95 * Fall * Fall : 0" in texts.LENS, "the middle rises as far as the text of the pixels says"
    assert texts.LENS_LIGHT.startswith(texts.PRESSED) and texts.LENS_BENDS.startswith(texts.PRESSED)
    # ALL OF CRUSH THAT DARKENS OR SHIFTS goes by that, but for the core and its one arc. ROUND THE SMALL CORE THE FLOOR IS A FOURTH DARKER AT MOST, with no
    # edge: it is gone before the rim, and reaches further behind the core than before it.
    darker = float(re.search(r"float Dark = Crush \? Space \* lerp\(0\.72, 0\.97, Fall\) : ([\d.]+) \* smoothstep\(Reach, Reach - 0\.45, Out\);", texts.LENS_LIGHT)[1])
    assert 0.15 <= darker <= 0.25 and "float Reach = 0.9 - 0.1 * cos(Turn);" in texts.LENS_LIGHT
    assert "* pow(Space, 0.25) * smoothstep(0.12, 0.35, Out)" in texts.LENS_LIGHT
    assert "Clear = saturate(max(max(max(Dark, Core), max(0.7 * Streak, Smear)), max(Arc, 0.6 * Over)))" in texts.LENS_LIGHT
    assert "return Side * (Space * Cm + Edge) * Drawn" in texts.LENS_BENDS
    assert "Edge" not in texts.LENS_LIGHT and "Ring" not in texts.LENS_LIGHT + texts.LENS_BENDS
    # THE BLACK CORE IS 40 TO 60 CM with its tongues of 4 to 12, and there for the last 0.12 seconds of the 0.2 it hangs.
    fist = float(re.search(r"constexpr float FistCm = ([\d.]+)f;", ROWS)[1])
    rim = float(re.search(r"float Rim = Crush \? ([\d.]+) ", texts.LENS_LIGHT)[1])
    least, more = map(float, re.search(r"\* \(([\d.]+) \+ ([\d.]+) \* Its\) \* pow\(", texts.LENS_LIGHT).groups())
    assert 40 <= fist * rim and fist * rim + fist / 2 * (least + more) <= 60
    assert 4 <= fist / 2 * least and fist / 2 * (least + more) <= 12
    assert "smoothstep(0.0, 0.4, Hung)" in texts.LENS_LIGHT and "(Crush ? smoothstep(0.35, 0.5, Hung) : 1)" in texts.LENS_LIGHT
    # THE BASIC ATTACK'S CORE IS SMALL, a body of its own, and the lens round it lays the arc a centimetre outside it. The floor is darker and bent as far as
    # 60 cm from its middle and no further.
    assert "return FMath::Clamp(Scene.Place.RadiusCm, 35.0f, 45.0f);" in ROWS
    wider = float(re.search(r"constexpr float RingIsWider = ([\d.]+)f;", ROWS)[1])
    small = float(re.search(r"Rim = Crush \? .*? : ([\d.]+) \+", texts.LENS_LIGHT)[1])
    assert abs(small - 1 / wider) < 0.005 and "abs(Out - Rim - 1.0 / R)" in texts.LENS_LIGHT
    assert 50 <= 45 * wider / 2 <= 60


def test_one_sees_that_a_ball_closes():
    """A soft shadow on the floor was all of Crush (the coordinating session, 2026-12-30): its surface bends the picture sharply, and dust runs down over it."""
    # A BAND AT ITS SURFACE, 30 to 40 cm, that goes inward with it: nothing at the very rim, nothing inside the band, nothing on the floor, nothing while it hangs.
    band = re.search(r"float Band = min\(([\d.]+) / R, 0\.5\);\nfloat Edge = Crush \? smoothstep\(1 - Band, 1 - ([\d.]+) \* Band, Out\) \* smoothstep\(1\.0, 1 - ([\d.]+) \* Band, Out\)"
                     r" \* sqrt\(Floor\) \* ([\d.]+) / max\(Out, 0\.2\) \* \(1 - Hung\) : 0;", texts.LENS_BENDS)
    assert band and 30 <= float(band[1]) <= 40 and float(band[3]) < float(band[2]) < 1 and 30 <= float(band[4]) <= 60
    # IT IS A BEND ALONE: the pixels' own text has no word for it.
    assert "Band" not in texts.LENS_LIGHT
    # ABOVE THE ENEMIES TOO: 8 to 14 arcs of dust lie on the ball, by where its surface faces in the world, and run down to the floor.
    lanes = re.search(r"Lane = atan2\(Nn\.y, Nn\.x\) / 6\.2831853 \* (\d+) \+", texts.LENS_LIGHT)
    there = float(re.search(r"step\(([\d.]+), frac\(Mine \* 7\.3 \+ 0\.2\)\)\n", texts.LENS_LIGHT)[1])
    lots = [math.sin(lane * 12.9 + 7.7) * 437.5453 % 1 for lane in range(int(lanes[1]))]
    seen = sum((lot * 7.3 + 0.2) % 1 >= there for lot in lots)
    assert 8 <= seen <= 14 and len({round(lot, 3) for lot in lots}) == len(lots)
    assert "float Lower = 1 - saturate(Nn.z)" in texts.LENS_LIGHT and "Sinks = frac(Lower * 1.2 - Told.y * (0.5 + 0.6 * Mine) + Mine * 7.3)" in texts.LENS_LIGHT
    # WITH GAPS, never where it meets the floor, never while it hangs, and only on Crush's.
    assert "float Over = Crush ? " in texts.LENS_LIGHT and "* saturate(Floor * 6) * (1 - Hung)" in texts.LENS_LIGHT
    assert "smoothstep(0.35, 0.7, Sinks) * smoothstep(1.0, 0.9, Sinks)" in texts.LENS_LIGHT
    # DUST GREY TO DARK VIOLET, and never brighter than 150 of 255.
    grey, violet = re.search(r"float3 Carried = lerp\(float3\(([\d., ]+)\), float3\(([\d., ]+)\), frac\(Mine \* 9\.1\)\);", texts.LENS_LIGHT).groups()
    assert all(srgb(float(one)) <= 150 for one in (grey + ", " + violet).split(", "))


def srgb(value: float) -> float:
    return 255 * (value * 12.92 if value <= 0.0031308 else 1.055 * value ** (1 / 2.4) - 0.055)


def test_the_one_arc_is_light_bent_round_the_edge_and_no_rim_light():
    """The coordinating session on the first drawing, 2026-12-30: "a thick white arc". At most 1.5 cm thick in its middle, tapering to nothing at both ends,
    broken once or twice, on the side it flies towards, brightness about 130 to 170 and not white; the same for Crush's last 0.12 seconds."""
    light = texts.LENS_LIGHT
    # ON THE SIDE IT FLIES TO: the lens's own +X, seen in the world and then across the picture. It does not turn round the core.
    assert "unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(1.0, 0.0, 0.0, 0.0)), True)" in SCRIPT and '"Flies": forms.carried(g, flies)' in SCRIPT
    assert "float3 Goes = Flies - V * dot(Flies, V);" in light and "float Turn = Round - atan2(dot(Goes, View.ViewUp), dot(Goes, View.ViewRight) + 0.00001);" in light
    assert not re.search(r"Turn = [^;]*Now", light), "it lies before the core and does not run round it"
    # A THIRD OF THE WAY ROUND, AND NOTHING AT ITS ENDS: as thick as one less the square of how far along its half it is.
    half = float(re.search(r"float Third = Turn / ([\d.]+), Thins = saturate\(1 - Third \* Third\);", light)[1])
    assert abs(2 * half / math.tau - 1 / 3) < 0.01
    # AT MOST 1.5 CM THICK: beyond `Thin` to either side of its line there is nothing of it.
    thin = float(re.search(r"Thin = ([\d.]+) / R \* Thins,", light)[1])
    assert 1.0 <= 2 * thin <= 1.5
    # THINNER THAN A LINE OF THE PICTURE it is as wide as one and fainter by as much, so it neither flickers nor grows.
    assert "Shown = max(max(Thin, 0.5 * Pixel), 0.00001);" in light and "* Thin / Shown * Breaks *" in light
    # BROKEN TWICE, at places inside its span.
    at = [float(one) for one in re.findall(r"abs\(Turn [+-] ([\d.]+) ", re.search(r"float Breaks = (.*);", light)[1])]
    assert len(at) == 2 and all(0.1 < one < half - 0.3 for one in at)
    # PALE AND NOT WHITE: each colour of it between 120 and 175 of 255, and they differ.
    share = float(re.search(r"Pale \* ([\d.]+), saturate\(Arc\)\);", light)[1])
    violet = (0.485, 0.188, 0.913)
    assert all(str(one) in FORMS for one in violet)
    pale = [srgb((one * 0.4 + lit * 0.6) * share) for one, lit in zip(violet, (0.86, 0.78, 1.0), strict=True)]
    assert "float3 Pale = lerp(Violet, float3(0.86, 0.78, 1.0), 0.6)" in light
    assert all(120 <= one <= 175 for one in pale) and max(pale) - min(pale) >= 20 and 130 <= sum(pale) / 3 <= 170
    assert "Sheen" not in light.split("float Arc = ")[1], "no parameter makes it brighter"
    # THE SAME ARC FOR CRUSH: one line of the text draws both.
    assert light.count("float Arc = ") == 1 and "(Crush ? smoothstep(0.35, 0.5, Hung) : 1)" in light.split("float Arc = ")[1]


def test_the_picture_is_shifted_outward_by_the_engines_own_measure():
    """Read in the engine's `DistortionCommon.ush` and `DistortApplyScreenPS.usf` on 2026-12-30: what the material says is taken with y upward, times 0.00023,
    times the picture's width and how narrow the view is, and added to the place that is read."""
    # ACROSS THE PICTURE, AND NOUGHT IN ITS MIDDLE wherever on the picture it stands: by how its skin leans away from whoever looks.
    assert "float3 Leans = Nn - V * dot(Nn, V);" in texts.PRESSED and "float2 Side = float2(dot(Leans, View.ViewRight), dot(Leans, View.ViewUp));" in texts.PRESSED
    assert "float Round = atan2(Side.y, Side.x);" in texts.LENS_LIGHT and "dot(Nn, View." not in texts.LENS_LIGHT + texts.LENS_BENDS
    assert "/ (0.00023 * View.ViewSizeAndInvSize.x * View.ViewToClip[0][0])" in texts.LENS_BENDS
    assert "RM_2D_OFFSET" in SCRIPT
    # THE SMALL CORE ITSELF IS NOT SHIFTED: only what lies outside its rim, which is where its arc lies.
    rim = re.search(r"Rim = Crush \? .*? : ([\d.]+) \+", texts.LENS_LIGHT)[1]
    assert f": 0.8 * R * smoothstep({rim}, 0.55, Out);" in texts.LENS_BENDS


def parts_of_the_ball():
    parts: dict = {}
    for face in faces_of("SM_Void_Ball"):
        assert len({int(on[0]) for _, on, _ in face}) == 1
        parts.setdefault(int(face[0][1][0]), []).append(face)
    return parts


def test_the_ball_is_a_hole_that_throws_nothing_back():
    """The coordinating session on the first drawing, 2026-12-30: "a smooth round ball with a shine dot". No shine at all: specular 0, no highlight."""
    skin = texts.BALL_SKIN
    assert "Spec = 0;" in skin and "Rough = 1;" in skin and "return float3(0, 0, 0);" in skin
    assert not re.search(r"Shine|Sheen|Violet|Rim|Edge|Wet|\bNoise\b|\bH\b", skin)
    # WHAT IT HAS OF ITS OWN is under 6 of 255, so that it is not cut out of the picture.
    glow = [float(one) for one in re.search(r"Glow = float3\(([\d.]+), ([\d.]+), ([\d.]+)\);", skin).groups()]
    assert all(0 < srgb(one) < 8 for one in glow)
    # NO GAPS IN A THREAD: the loose round dabs were what the gaps left of it.
    assert "Cover *=" not in skin and "Told.z > 1.5" not in skin and "Told.z = 2" not in texts.BALL


def test_the_ball_tears_into_tongues_behind_and_threads_grow_out_of_four():
    """The coordinating session, 2026-12-30: rounder in front, and towards the back the edge itself tears into 8 to 14 unequal tongues of 4 to 12 cm that waver,
    so the threads grow out of the body and do not hang from it. Threads from 5 cm down to under 1 cm, pointed ends, unequal lengths, one or two that cross."""
    parts, ball = parts_of_the_ball(), texts.BALL
    assert set(parts) == set(range(shapes.TONGUES + shapes.THREADS + 1)) and 8 <= shapes.TONGUES <= 14 and 3 <= shapes.THREADS <= 4
    # NO TWO CORNERS OF TWO OF THEM ARE ONE PLACE: the editor keeps one corner for a place of this model.
    places: dict = {}
    for which in range(1, shapes.TONGUES + shapes.THREADS + 1):
        for face in parts[which]:
            for at, _, _ in face:
                assert places.setdefault(at, which) == which
        assert all(at[0] < 0 and 0 <= on[1] <= 1 for face in parts[which] for at, on, _ in face), "behind it, along -X"
    assert all(int(on[0]) == 0 for face in faces_of("SM_Void_Lens") for _, on, _ in face), "the lens has none"
    assert f"bool Thread = k > {shapes.TONGUES}.5;" in ball and f"float j = k - {shapes.TONGUES}, " in ball and f"sqrt((i - 0.5) / {shapes.TONGUES})" in ball
    # A TONGUE REACHES 4 TO 12 CM BEYOND THE ROUND IT WOULD BE, for every width the core has; each by its own lot, and it wavers.
    root = float(re.search(r"float3 Stem = float3\(-Half \* ([\d.]+) - Along \* Long, Half \* Off \+ Wavers\);", ball)[1])
    least, more = map(float, re.search(r"Long = Half \* \(sqrt\(1 - Far \* Far\) \+ ([\d.]+) \+ ([\d.]+) \* Lot\.x\) \* \(1 - Fall\);", ball).groups())
    assert 4 <= 35 / 2 * (root + least) and 45 / 2 * (root + least + more) <= 12 and more >= least
    assert re.search(r"float2 Wavers = float2\(sin\(Along \* [\d.]+ - Now \* [\d.]+ \+ Lot\.y \* 6\.28\)", ball)
    # A THREAD GROWS OUT OF A TONGUE, past its middle, and is its own: four tongues, each named once.
    grows = re.search(r"i = !Thread \? k : j < 1\.5 \? (\d+) : j < 2\.5 \? (\d+) : j < 3\.5 \? (\d+) : (\d+), Along = Thread \? ([\d.]+) : s;", ball).groups()
    assert len(set(grows[:4])) == shapes.THREADS == 4 and all(1 <= int(one) <= shapes.TONGUES for one in grows[:4]) and 0.5 <= float(grows[4]) < 1
    # 5 CM THICK AT MOST where it begins, under 1 cm from three quarters of its way on, and it ends in a point.
    thick, own, lot, point = map(float, re.search(r"Thick = max\(([\d.]+) \* \(([\d.]+) \+ ([\d.]+) \* Lots\.y\) \* pow\(saturate\(1 - s\), ([\d.]+)\), "
                                                 r"0\.4 / Drawn \* saturate\(\(1 - s\) \* 6\)\);", ball).groups())
    assert 2 * thick * (own + lot) == 5 and 2 * thick * own >= 3.5 and 2 * thick * (own + lot) * 0.25 ** point < 1
    # EACH LONGER THAN THE ONE BEFORE, whatever its lot.
    first, step, lots = map(float, re.search(r"Trails = Wide \* \(([\d.]+) \+ ([\d.]+) \* \(j - 1\) \+ ([\d.]+) \* Lots\.x\)", ball).groups())
    assert step > lots and first >= 0.8
    # THE FIRST TWO CHANGE SIDES: each ends where the other's tongue is, so each crosses over the other from wherever it is seen.
    assert f"float Other = j < 1.5 ? {grows[1]} : {grows[0]}," in ball and "Half * (j < 2.5 ? lerp(Off, Others, s) : Off * (1 - 0.4 * s))" in ball
    # ONE THAT FALLS INTO ITSELF has no threads, and its tongues go into it.
    assert "Stem = Shuts ? float3(0, 0, 0) : Stem;" in ball and "Thick = Shuts ? 0 : Thick;" in ball


def test_seen_from_above_the_balls_outline_is_no_circle():
    """The coordinating session, 2026-12-30: seen from above, its outline should differ from a circle by at least 15%. Worked out here from the text's own
    numbers, at rest: a tongue is round across the way it flies, so from above it is as wide as it is thick."""
    ball = texts.BALL
    far = float(re.search(r"float Far = ([\d.]+) \* sqrt\(", ball)[1])
    fans = float(re.search(r"float2 Off = Far \* float2\(cos\(Turn\), sin\(Turn\)\) \* \(1 \+ ([\d.]+) \* Along\);", ball)[1])
    root = float(re.search(r"float3 Stem = float3\(-Half \* ([\d.]+) - ", ball)[1])
    least, more = map(float, re.search(r"Long = Half \* \(sqrt\(1 - Far \* Far\) \+ ([\d.]+) \+ ([\d.]+) \* Lot\.x\)", ball).groups())
    thick, lot, less, point = map(float, re.search(r"float Thick = Half \* \(([\d.]+) \+ ([\d.]+) \* Lot\.z - ([\d.]+) \* Far\) \* pow\(saturate\(1 - s\), ([\d.]+)\);", ball).groups())
    flat = float(re.search(r"float3\(D\.x < 0 \? ([\d.]+) : 1, 1, 1\);", ball)[1])
    assert flat < 1, "round where it flies to, flatter behind"
    # WHERE A TONGUE BEGINS IT IS INSIDE THE BODY, so that no step stands in the outline there.
    outermost = far * math.sqrt((shapes.TONGUES - 0.5) / shapes.TONGUES)
    assert outermost + thick + lot - less * outermost <= math.sqrt(1 - (root / flat) ** 2)

    def chance(value):
        return value - math.floor(value)

    for seed in (0.1, 0.35, 0.6, 0.85):
        tongues = []
        for i in range(1, shapes.TONGUES + 1):
            out = far * math.sqrt((i - 0.5) / shapes.TONGUES)
            long = math.sqrt(1 - out * out) + least + more * chance(math.sin(i * 12.9 + seed * 78.2) * 43758.5453)
            wide = thick + lot * chance(math.sin(i * 73.1 + seed * 45.7) * 43758.5453) - less * out
            tongues.append((out * math.cos(i * 2.39996 + seed * 6.2832), long, wide))
        inside = apart = 0
        steps = 80
        for row in range(-2 * steps, steps + 1):
            x = row / steps
            for column in range(-steps, steps + 1):
                y = column / steps
                black = (x / (flat if x < 0 else 1)) ** 2 + y * y <= 1
                for across, long, wide in tongues:
                    along = (-root - x) / long
                    black = black or (0 <= along <= 1 and abs(y - across * (1 + fans * along)) <= wide * (1 - along) ** point)
                round_ = x * x + y * y <= 1
                inside += round_
                apart += black != round_
        assert apart / inside >= 0.15, seed


def test_the_ball_and_its_lens_are_turned_the_way_the_shot_flies():
    """Until 2026-12-30 a ball stood as the world does, whichever way it flew: its threads trailed toward the world's -X."""
    turned = re.search(r"if \(Ask\.Form == ECataclysmVoidForm::Ball \|\| Ask\.Form == ECataclysmVoidForm::Lens\)\n\t\t\{\n(?:\t\t\t//.*\n)+\t\t\treturn (.*);", PLACED)[1]
    assert turned == "FTransform((Ask.Toward - Ask.At).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector).ToOrientationQuat(), At)"
    unturned = re.search(r"\t\tif \(([^{]*?)\)\n\t\t\{\n\t\t\t// UNTURNED:", PLACED)[1]
    assert "Ball" not in unturned and "Lens" not in unturned and "Hole" in unturned and "Sack" in unturned
    # THE SHOT POINTS THE WAY IT FLIES; where it ends nothing says which way it came, so it came from its user.
    assert "const FVector Flies = Scene.On ? Scene.On->GetForwardVector() : " in ROWS and "BallInItsRing(Part, Scene.Place.At, Flies, ShotCm(Scene), /*Seconds=*/0.0f);" in ROWS
    assert "const FVector Flew = (Scene.Place.At - Scene.User.GetActorLocation()).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);" in ROWS
    assert "Form(bLens ? EForm::Lens : EForm::Ball, At, At + Flies, 0.0f, bLens ? WideCm * RingIsWider : WideCm, Seconds)" in ROWS
    # ROUND BEFORE: the body's own +X is where it flies to, and all that tears or trails lies along -X.
    assert "float3(D.x < 0 ? " in texts.BALL and "float3 Stem = float3(-Half * " in texts.BALL and "Stem.x - s * Trails" in texts.BALL


def test_gravity_well_has_its_own_floor_of_streams_that_run_to_the_hole():
    """Flat violet with a hard edge was read as moss (the coordinating session, 2026-12-30)."""
    floor = (ROOT / "tools/generate_hurting_floor.py").read_text(encoding="utf-8")
    laid = (ABILITY / "CataclysmHurtingFloor.cpp").read_text(encoding="utf-8")
    words = re.search(r'^STREAMS = HEAD \+ """(.*?)"""', floor, re.MULTILINE | re.DOTALL)[1]
    assert '"FloorStreams": (STREAMS, {}),' in floor and 'name in ("FloorIron", "FloorStreams")' in floor
    assert 'TEXT("/Game/Effects/Materials/M_FX_FloorStreams.M_FX_FloorStreams")' in laid and "case EKind::Streams: return Streams;" in laid
    assert "{Rift, Slime, Streams, Flesh, Frost, Iron, ToothModel, ToothMaterial}" in laid
    # ONLY GRAVITY WELL SAYS IT. A well of the Void's dungeons, which has no hole, keeps the slime that runs to its middle.
    template = (ABILITY / "CataclysmSkillTemplate.cpp").read_text(encoding="utf-8")
    mode = (ROOT / "game/Source/Cataclysm/Dungeon/CataclysmDungeonGameMode.cpp").read_text(encoding="utf-8")
    assert template.count("Zone->LieAs(ECataclysmFloorKind::Streams);") == 1 and "FloorKind::Streams" not in mode and "LieAs(ECataclysmFloorKind::Well);" in mode
    assert "case EKind::Slime:\n\tcase EKind::Well:\n\tcase EKind::Threads: return Slime;" in laid
    # 150 CM A SECOND AT THE HOLE'S EDGE, which lies where `HoleThatDrawsIn` puts it.
    hole = float(re.search(r"HoleCm = FMath::Clamp\(Scene\.Place\.RadiusCm \* ([\d.]+)f", ROWS)[1]) / 2
    assert f"float Runs = Out * Out / (2.0 * 150.0 * {hole:g} * Wide) + Now;" in words
    # HOW MUCH OF A CIRCLE THE STREAMS COVER, at most: all of it at the hole, and under 55 of 100 of the outer half.
    counts = [float(found) for found in re.search(r"Count = Kind == 0 \? ([\d.]+) : ([\d.]+),", words).groups()]
    halves = [(float(a), float(b)) for a, b in re.findall(r"([\d.]+) \+ ([\d.]+) \* \(1\.0 - X\) \* \(1\.0 - X\)", words)]
    begins = [(float(a), float(b)) for a, b in re.findall(r"([\d.]+) \+ ([\d.]+) \* Lot\.x\b(?! - )", re.search(r"float Begins = \((.*?)\) \* Wide;", words)[1])]
    assert len(halves) == len(begins) == 2 and "* (0.65 + 0.8 * Lot.y)" in words and "saturate((Begins - Out) / 150.0)" in words

    def covered(out: float) -> float:
        whole = 0.0
        for count, (thin, more), (first, further) in zip(counts, halves, begins, strict=True):
            there = min(max((first + further - out) / further, 0.0), 1.0)
            whole += count * there * 2 * (thin + more * (1 - out) ** 2) * (0.65 + 0.8 * 0.5)
        return min(whole / (math.tau * out), 1.0)

    steps = [0.5 + 0.005 * step for step in range(101)]
    assert covered(hole) == 1.0 and covered(0.95) < covered(0.75) < covered(0.55)
    assert sum(covered(out) * out for out in steps) / sum(steps) <= 0.55
    assert "Lies * Comes_ * smoothstep(0.0, 30.0, In)" in words, "it has no edge of its own"


def test_the_floor_is_creased_only_where_it_has_corners():
    along = {round(on[0], 6) for face in faces_of("SM_Void_Fold") for _, on, _ in face}
    assert all(any(math.isclose(step / (2 * shapes.FOLDS), at, abs_tol=1e-5) for at in along) for step in range(2 * shapes.FOLDS + 1))
    assert f"UV.x * {shapes.FOLDS}," in texts.FOLD and f"Shape.x / {2 * shapes.FOLDS}," in texts.FOLD
    # NO FOLD IS HIGHER THAN A KNEE.
    assert float(re.search(r"\* Shape\.x / 10, (\d+)\)", texts.FOLD)[1]) <= 50
    # THE PLAYER IS THERE AT ONCE, so it stands at once, and lies flat again 0.35 to 0.45 seconds after it began to sink.
    first, later = map(float, re.search(r"Sinks = ([\d.]+) \+ ([\d.]+) \* UV\.x", texts.FOLD).groups())
    sinks = float(re.search(r"Sinks \+ ([\d.]+), t", texts.FOLD)[1])
    assert "smoothstep(0.0, 0.05, t)" in texts.FOLD and 0.35 <= later + sinks <= 0.45 and first + later + sinks < float(re.search(r"EForm::Fold, .*?, 0\.0f, 190\.0f, ([\d.]+)f", ROWS)[1])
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


def test_every_model_has_a_place_for_its_material():
    """Without one the engine leaves a see-through model out of the picture and says nothing: the fold and the lens were in none (2026-12-30)."""
    model = FORMS[FORMS.index("def model("):FORMS.index("def test_floor(")]
    assert "slot = made.add_material(look)" in model and "set_polygon_group_material_slot_name(group, slot)" in model and "made.set_material(" not in model
    assert "made.static_materials] != [look]" in model


def test_the_streams_end_at_the_holes_own_rim_and_pour_down_its_wall():
    """No line crosses the opening (the coordinating session, 2026-12-30): the floor's streams stop at the edge the hole really has, and the hole draws what runs over."""
    floor = (ROOT / "tools/generate_hurting_floor.py").read_text(encoding="utf-8")
    streams = floor[floor.index('STREAMS = HEAD + """'):floor.index("def vector(")]
    throat = FORMS[FORMS.index('THROAT = AGE + """'):FORMS.index('PULL = AGE + """')]
    skin = FORMS[FORMS.index('HOLE_SKIN = WET + """'):FORMS.index('THREAD_SKIN = WET + """')]
    # THE HOLE'S EDGE, as its material moves it: a place at the angle `Turn` lies at (cos, -sin), so the world's angle is the other way round.
    jag = re.search(r"Jag = 1 \+ ([\d.]+) \* sin\(Turn \* (\d+) \+ Its \* \d+\) \+ ([\d.]+) \* sin\(Turn \* (\d+) \+ Its \* \d+\);", throat)
    assert jag and "float Its = Pours ? 0 : Seed" in throat and "To = float3(c, -s, 0) * R * Jag * (3 - UV.y)" in throat
    rim = re.search(r"Rim = clamp\(([\d.]+) \* Wide, ([\d.]+), ([\d.]+)\) \* \(1\.0 - ([\d.]+) \* sin\(([\d.]+) \* Round_\) - ([\d.]+) \* sin\(([\d.]+) \* Round_\)\);", streams)
    assert rim and "Round_ = atan2(Here.y, Here.x)" in streams
    for step in range(48):
        world = step / 48 * math.tau
        hole = 1 + float(jag[1]) * math.sin(-world * int(jag[2])) + float(jag[3]) * math.sin(-world * int(jag[4]))
        floors = 1.0 - float(rim[4]) * math.sin(float(rim[5]) * world) - float(rim[6]) * math.sin(float(rim[7]) * world)
        assert hole == pytest.approx(floors, abs=1e-9)
    # AS WIDE AS THE GAME MAKES THE HOLE: its width is so much of the well's, between two limits, and the floor knows half of each.
    wide = re.search(r"HoleCm = FMath::Clamp\(Scene\.Place\.RadiusCm \* ([\d.]+)f, ([\d.]+)f, ([\d.]+)f\);", ROWS)
    assert [float(rim[i]) for i in (1, 2, 3)] == pytest.approx([float(wide[i]) / 2 for i in (1, 2, 3)])
    # THE STREAMS ARE GONE JUST OUTSIDE IT, on its lip: the hole breathes by 12 of 1,000.
    ends = re.search(r"smoothstep\(([\d.]+) \* Rim, ([\d.]+) \* Rim, length\(Here\)\);", streams)
    assert 1.012 < float(ends[1]) < float(ends[2]) <= 1.08
    # THE GAME SAYS SO FOR GRAVITY WELL'S HOLE ALONE, by a third number no bend reaches.
    well = ROWS[ROWS.index("void HoleThatDrawsIn("):ROWS.index("void BallShutsOnThem(")]
    assert "Form(EForm::Hole, At, At, /*deep*/ 420.0f, HoleCm, /*Seconds=*/0.0f)).bSlimePoursIn = true;" in well and ROWS.count("bSlimePoursIn") == 1
    header = (ABILITY / "CataclysmVoidForm.h").read_text(encoding="utf-8")
    told = float(re.search(r"static constexpr float SlimePoursIn = ([\d.]+)f;", header)[1])
    assert told > float(re.search(r"bool Pours = Shape\.z > ([\d.]+);", throat)[1]) > 3.2  # an arm bends by 3 at most
    assert "if (Ask.Form == ECataclysmVoidForm::Hole && Ask.bSlimePoursIn)" in PLACED and "Piece.Bend = FCataclysmVoidFormAsk::SlimePoursIn;" in PLACED
    assert "(Pours ? 3 : 1) + clamp(Shape.x, 0, 1000) / 1000" in throat and "bool Pours = Told.z > 2.5;" in skin and "(Told.z - (Pours ? 3 : 1)) * 1000" in skin
    # DOWN THE WALL ONLY, in tongues that end, and fainter the deeper: never on the ground of the shaft, never a light at the rim all round.
    assert "if (Pours && !Ground)" in skin and "smoothstep(Long, 0.35 * Long, Down)" in skin and "exp(-Down / 60)" in skin
