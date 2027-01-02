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
MOVING = {"Ball": texts.BALL, "Lens": texts.LENS, "Stones": texts.STONES, "Sack": texts.SACK, "Fold": texts.FOLD, "Page": texts.PAGE,
          # THE GREATSWORD'S THREE, made by the same script: `test_void_greatsword_look.py`.
          "Clot": texts.CLOT, "Cloth": texts.CLOTH, "BladeEye": texts.BLADE_EYE}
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
    # A BALL AND ITS LENS FLY (0), END (3) OR END BEFORE A BODY (4); Crush's own lens is 2.
    assert "Piece.Bend = !Ask.bEnds ? 0.0f : Ask.bBeforeABody ? 4.0f : 3.0f;" in PLACED and "bool Ends = Shape.z > 2.5, Dark = Shape.z > 1.5 && !Ends;" in texts.WIDE
    assert "Piece.Bend = 2.0f;" in PLACED and "Told = float4(Ends ? Shape.z + When.y : Shape.z," in texts.LENS
    # THE PIXELS ARE TOLD THE SAME, and with an end how long it lasts: so an end is not taken for Crush's.
    assert "bool Crush = Told.x > 1.5 && Told.x < 2.5;" in texts.PRESSED
    assert "bool Before = Told.x > 3.99;" in texts.PRESSED
    assert "bool Ends = Told.x > 2.5;" in texts.LENS_LIGHT and "bool Ends = Told.x > 2.5;" in texts.LENS_BENDS
    # THE LIGHT THAT RAN INTO CRUSH'S FIST went out with the ring round it (2026-12-30).
    assert "bRunsIn" not in PLACED + ROWS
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
    # ALL OF CRUSH THAT DARKENS OR SHIFTS goes by that. Its black core went out: what hangs over its middle as the blow falls is the ball that ends
    # (`BallEndsOverThem`), so nothing that Crush's own lens draws is a body with an edge.
    assert "float Dark = Crush ? Space * lerp(0.72, 0.97, Fall) : 0;" in texts.LENS_LIGHT
    assert "* pow(Space, 0.25) * smoothstep(0.12, 0.35, Out)" in texts.LENS_LIGHT
    assert "float A = saturate(max(max(Dark, 0.7 * Streak), max(Smear, 0.6 * Over)));" in texts.LENS_LIGHT
    assert "float2 Shift = Crush ? Side * (Space * Cm + Edge) : " in texts.LENS_BENDS
    crush = texts.LENS_LIGHT.split("[branch] if (!Crush)")[0]
    assert not re.search(r"Core|Rim|Arc|Edge|Ring", crush) and "Ring" not in texts.LENS_LIGHT + texts.LENS_BENDS
    # THE BASIC ATTACK'S BALL IS SMALL: 35 to 40 cm.
    assert "return FMath::Clamp(Scene.Place.RadiusCm, 35.0f, 40.0f);" in ROWS


def smooth(low: float, high: float, at: float) -> float:
    share = min(1.0, max(0.0, (at - low) / (high - low)))
    return share * share * (3 - 2 * share)


def test_whoever_stands_in_a_ball_as_wide_as_a_well_is_seen():
    """The coordinating session, 2027-01-01: the Crush that fills a well covered 5 m of enemies. It keeps its size; its rim is strong and its middle covers 0.3 at most."""
    light = texts.LENS_LIGHT
    # WHICH BALLS ARE HOLLOW: wider than any but a well's. The widest other is Crush's own fist, 62 cm, and the smallest hole is 150.
    wider = float(re.search(r"Big \* \(Shape\.x > ([\d.]+) \? -1 : 1\)\);", texts.LENS)[1])
    assert 70 < wider < float(re.search(r"RadiusCm \* 0\.44f, ([\d.]+)f, ", ROWS)[1])
    assert "bool Hollow = Told.w < 0;" in light and "R = max(0.5 * abs(Told.w), 1)" in texts.PRESSED
    # WHAT LIES OVER IT IS CUT OFF THERE, last of all but the point of light it leaves.
    closes, ends = (tuple(map(float, found)) for found in re.findall(r"lerp\(([\d.]+), 1, smoothstep\(([\d.]+), ([\d.]+), (?:Out|B)\)\)", light))
    for middle, low, high in (closes, ends):
        assert all(middle + (1 - middle) * smooth(low, high, at / 100) <= 0.3 for at in range(0, 57)) and middle + (1 - middle) * smooth(low, high, 0.85) > 0.9
    assert light.index("A = Hollow ? min(A, Through) : A;") > light.index("float A = saturate(")
    assert light.index("VOIDOVER(Matter,") < light.index("A = Hollow && InBall ? min(A, ") < light.index("float Shines = ")
    # ITS RIM IS STRONG.
    assert "lerp(0.7, 0.92, Fall) * Torn_ * smoothstep(0.60, 0.88, Out) * smoothstep(1.0, 0.96, Out)" in light
    # AND NO BLACK BALL IS IN IT.
    assert "if (bHollow && !bLens)" in ROWS and "+ LowerSeconds, /*bHollow=*/true);" in ROWS


def test_the_page_is_thin_from_the_moment_it_stands_on_its_edge():
    """The same: over ten metres it covered 0.55 and more until 0.47 s. Under 0.3 from 0.35 s on."""
    most, least = map(float, re.search(r"Clear = lerp\(([\d.]+), ([\d.]+), smoothstep\(20, 120, Told\.w\)\)", texts.PAGE_SKIN).groups())
    thin, low, high = map(float, re.search(r"\* lerp\(1, ([\d.]+), smoothstep\(([\d.]+), ([\d.]+), Told\.y\)\)", texts.PAGE_SKIN).groups())
    assert most >= least and high <= 0.35 and low < high and most * thin < 0.3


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


def test_the_ball_is_round_and_its_lens_draws_a_black_hole_round_it():
    """The coordinating session, 2026-12-30: torn into tongues the ball was "a flat black star", and in a ring of thin even lines "the planet Saturn". The
    approved line is "a slow black ball in a ring of bent light"."""
    light, bends = texts.LENS_LIGHT, texts.LENS_BENDS
    # ONE ROUND BODY, which grows from nothing and is never dissolved in dots.
    assert shapes.ball() == shapes.lens() and "return P / 100 * Wide - P;" in texts.BALL
    assert "1 - t / 0.16" not in texts.BALL and "InterleavedGradientNoise" not in texts.BALL + light + bends
    # ITS INNER TWO THIRDS ARE BLACK. In its outer third the floor OUTSIDE it is seen, pressed thin, on the side the light comes from: the upper left.
    inner = float(re.search(r"float Crescent = Ends \? 0 : pow\(smoothstep\(([\d.]+), 1\.0, B\), 1\.4\) \* Lights;", light)[1])
    assert 0.6 <= inner <= 0.7 and f"float Crescent = B > {inner:g} && !Ends ? (1 + (1 - B) * 9) * Half - Far : 0;" in bends
    assert "float Lights = 0.05 + 0.95 * pow(saturate(dot(Way, float2(-0.707, 0.707))), 1.5);" in light
    assert "VOIDOVER(Black, InBall ? (Hollow ? lerp(0.15, 0.95, smoothstep(0.60, 0.92, B)) : 1 - Crescent) : 0)" in light
    # THE DISC BEGINS AT THE BALL'S EDGE, densest and palest there, and ends 2.3 times its radius out at most, torn. It is tilted.
    tilt, reach = map(float, re.search(r"const float Tilt = ([\d.]+), Leans_ = -0\.2, Reach = ([\d.]+);", light).groups())
    assert 0.3 <= tilt <= 0.45 and 2.2 <= reach <= 2.4
    assert "In = (length(D) * Reach - 1) / (Reach - 1)" in light and "float Dense = pow(saturate(1 - In), 1.2)" in light
    assert "float Ends_ = 0.3 + 0.7 * VOIDGRAIN(" in light and "smoothstep(Ends_, Ends_ - 0.3, In)" in light
    # VIOLET-GREY, 160 OF 255 AT MOST as it flies, and 235 as it falls in.
    pale, lit = ([float(one) for one in found.split(", ")] for found in re.search(
        r"float3 Pale = lerp\(float3\(([\d., ]+)\), float3\(([\d., ]+)\), Lit \* saturate\(1 - In\)\);", light).groups())
    assert 140 <= srgb(max(pale)) <= 160 and 200 <= srgb(max(lit)) <= 235 and pale[2] > pale[1] and lit[2] > lit[1]
    # ONE SIDE IS TWICE AS BRIGHT AS THE OTHER.
    assert "float Brighter = (1.5 - 0.5 * cos(About * 6.2831853 - 2.6)) / 2;" in light
    # DUST AND NO LINE: a grain eight times as long along the turn as across, faster inside, and THREE GAPS cut through it, so nothing runs further than a
    # third of the way round.
    assert "Turns = About + Now * lerp(1.5, 0.5, saturate(In));" in light and "VOIDGRAIN(float2(Turns * 8, Drawn_ * 5), 8)" in light
    gap = re.search(r"float Gaps = saturate\(\(abs\(frac\(About \* (\d+) - Now \* 0\.4 \+ In \* 0\.8\) - 0\.5\) - ([\d.]+)\) \* 12\);", light)
    assert int(gap[1]) >= 3 and float(gap[2]) > 0 and "float Lies = 0.85 * Gaps * " in light
    # ITS NEAR HALF RUNS BEFORE THE BALL; its far half is behind it, and is lifted over the ball's upper edge as a torn arch: the ring of bent light.
    assert "VOIDOVER(Matter, Is && (D.y < 0 || !InBall) ? (Hollow ? 0.25 : 0.95) * Lies : 0)" in light
    assert "step(1.0, B) * smoothstep(-0.15, 0.35, Way.y) * (0.1 + 0.9 * saturate((Torn - 0.3) * 2.5))" in light
    # NO SHINE ON A HOLE: the one light is the point it leaves when it is gone.
    assert "float Shines = Ends ? step(Gone, Since) * " in light and light.count("Shines") == 4


def test_the_ball_ends_as_a_point_and_one_ripple_and_the_game_knows_the_times():
    form = (ABILITY / "CataclysmVoidForm.h").read_text(encoding="utf-8")
    longer = float(re.search(r"EndsLongerSeconds = ([\d.]+)f;", form)[1])
    ball = float(re.search(r"constexpr float BallSeconds = ([\d.]+)f;", ROWS)[1])
    first = float(re.search(r"constexpr float FirstShare = ([\d.]+)f;", ROWS)[1])
    # 0.08 TO SWELL AND 0.10 TO BE PULLED IN; then 0.02 a point and 0.12 a ripple.
    assert ball == 0.18 and longer == 0.14
    assert "float Swell = smoothstep(0.0, 0.08, t), Pull = saturate((t - (When.y - 0.10)) / 0.10);" in texts.WIDE
    assert "Wide = lerp(Shape.x, Shape.y, Swell) * (1 - pow(Pull, 1.5))" in texts.WIDE
    for text in (texts.LENS_LIGHT, texts.LENS_BENDS):
        assert f"Gone = Total - {longer:g}" in text and "Total = Told.x - (Before ? 4 : 3)" in text
    # THE LENS DRAWS ITS BALL AS WIDE AS THE BALL IS: the lens's last 0.24 seconds begin where the ball's last 0.10 do, and it swells from the same share.
    assert f"float Drawn_ = saturate((t - (When.y - {longer + 0.10:g})) / 0.10);" in texts.LENS
    assert f"0.5 * Shape.x * lerp({first:g}, 1, Swell) * (1 - pow(Drawn_, 1.5))" in texts.LENS
    assert "Form(EForm::Ball, At, At, WideCm * FirstShare, WideCm, BallSeconds, LateSeconds)" in ROWS
    assert "Form(EForm::Lens, At, At, WideCm, RippleCm * 2.0f, BallSeconds + FCataclysmVoidFormAsk::EndsLongerSeconds, LateSeconds)" in ROWS
    # THE POINT: 12 cm, violet-white, with five rays of unequal length, 40 cm at most.
    rays = [float(one) for one in re.findall(r"float2\([\d.]+, (\d+)\)", re.search(r"const float2 Ray\[5\] = \{(.*?)\};", texts.LENS_LIGHT)[1])]
    assert len(set(rays)) == 5 and max(rays) <= 40 and "smoothstep(6.0, 3.0, " in texts.LENS_LIGHT
    # ONE RIPPLE, 20 cm wide, that bends by up to 45 cm, runs to the lens's rim and is no ring: uneven round it.
    assert "45 * (0.6 + 0.25 * sin(Round * 3 + 1.0) + 0.15 * sin(Round * 7 + 2.3)) * sin(clamp((Far - R / Near * pow(Went, 0.7)) / 10, -1, 1) * 3.14159)" in texts.LENS_BENDS
    # THE LIGHT IT THROWS COMES AS THE POINT SHINES, and the dust and the crumbs as the ripple begins: `NS_Void_FallsIn`.
    made = (ROOT / "tools/generate_void_effects.py").read_text(encoding="utf-8")
    falls = made[made.index('"NS_Void_FallsIn": {'):]
    assert float(re.search(r'"Light": \{"light": 150\.0, "burst": 1, "after": ([\d.]+), "life": \(0\.10, 0\.10\)', falls)[1]) == ball
    found = (re.search(r'"Dust": effects\.thrown_dust\([^\n]*?after=([\d.]+),', falls)[1],
             re.search(r'"Crumbs": \{"material": "MI_FX_\w+", "burst": \d+, "after": ([\d.]+),', falls)[1])
    assert [float(one) for one in found] == [round(ball + 0.02, 3)] * 2
    assert '{TEXT("Void_Staff_Heavy"), EMoment::Arrive, FallsIn, ESize::Body, FallsInBodyCm, ' in ROWS


def test_the_basic_attacks_end_is_seen_for_as_long_as_the_flash_it_replaced():
    """The coordinating session, 2026-12-30: "weaker than today's flash". The light is to be seen for at least four pictures of thirty a second and the point for
    three of them. ONCE FOR EVERY BALL, where its way ends: its rows stand for `Arrive` alone, and an enemy that is struck shows the splash and nothing of the end."""
    assert '{TEXT("Void_Staff_Basic"), EMoment::Arrive, &BallFallsIntoItself, EForm::Ball, EForm::Lens},' in ROWS
    assert re.search(r'\{TEXT\("Void_Staff_Basic"\), EMoment::Arrive, GoesOut, ESize::Body, .*/\*bBeforeTheBody=\*/true\},', ROWS)
    assert re.findall(r'\{TEXT\("Void_Staff_Basic"\), EMoment::Hit, ([&\w]+)', ROWS) == ["Splash"]
    fades, full = (float(one) for one in re.search(
        r"\(Before \? smoothstep\(Gone \+ ([\d.]+), Gone \+ ([\d.]+), Since\) : smoothstep\(Gone \+ 0\.05, Gone \+ 0\.02, Since\)\)", texts.LENS_LIGHT).groups())

    def shines(since: float) -> float:
        share = min(1.0, max(0.0, (fades - since) / (fades - full)))
        return share * share * (3 - 2 * share)
    # THE WORST BEGINNING: just after a picture was taken, so the third of the point's is 0.1 seconds after it, and the light's fourth 0.133.
    assert shines(3 / 30) >= 0.6 and fades <= 0.14
    made = (ROOT / "tools/generate_void_effects.py").read_text(encoding="utf-8")
    out = made[made.index('SYSTEMS["NS_Void_GoesOut"] = {'):made.index('SYSTEMS["NS_Void_Spit"] = {')]
    life = float(re.search(r'"Light": SYSTEMS\["NS_Void_FallsIn"\]\["Light"\] \| \{"light": 330\.0, "life": \(([\d.]+), \1\)', out)[1])
    assert 1 - (4 / 30 / life) ** 2 >= 0.35
    # ALL IT DRAWS IS MEASURED BY ITS RIPPLE, and the game says the same length.
    form = (ABILITY / "CataclysmVoidForm.h").read_text(encoding="utf-8")
    assert f"float Near = Before ? R / {float(re.search(r'RippleMadeCm = ([\d.]+)f;', form)[1]):g} : 1;" in texts.PRESSED
    assert "float2 Cm = Side * R / Near," in texts.LENS_LIGHT and "Far = Out * R / Near," in texts.LENS_BENDS and "Half = Told.z / Near" in texts.LENS_LIGHT


def test_crush_ends_as_the_same_ball_over_its_middle_and_leaves_the_floor_whole():
    assert '{TEXT("Void_Staff_Heavy"), EMoment::Arrive, &BallEndsOverThem, EForm::Ball, EForm::Lens},' in ROWS
    assert ("BallEnds(Parts.AddDefaulted_GetRef(), Scene.Place.At, /*WideCm=*/45.0f, /*RippleCm=*/250.0f, FistHangsCm, ComesAtOnce(Scene) ? ClosesAtOnceSeconds : 0.0f);"
            in ROWS)
    # AS HIGH AS ITS FIST ROSE.
    assert "constexpr float FistHangsCm = 95.0f;" in ROWS and "Dark ? 95 * Fall * Fall : 0" in texts.LENS
    assert "if (Ask.OverTheFloorCm)\n\t\t{\n\t\t\tPiece.OverTheFloorCm = Ask.OverTheFloorCm;" in PLACED
    # NO BROKEN FLOOR (the coordinating session, 2026-12-30: its cracks read as dark scribbles, and it went out): no look of the ground is Crush's.
    assert "GroundLook" not in (ABILITY / "CataclysmVoidLooks.cpp").read_text(encoding="utf-8")
    assert not re.search(r'TEXT\("Void_Staff_Heavy"\), EMoment::Ground', ROWS)


def test_the_picture_is_shifted_outward_by_the_engines_own_measure():
    """Read in the engine's `DistortionCommon.ush` and `DistortApplyScreenPS.usf` on 2026-12-30: what the material says is taken with y upward, times 0.00023,
    times the picture's width and how narrow the view is, and added to the place that is read."""
    # ACROSS THE PICTURE, AND NOUGHT IN ITS MIDDLE wherever on the picture it stands: by how its skin leans away from whoever looks.
    assert "float3 Leans = Nn - V * dot(Nn, V);" in texts.PRESSED and "float2 Side = float2(dot(Leans, View.ViewRight), dot(Leans, View.ViewUp));" in texts.PRESSED
    assert "float Round = atan2(Side.y, Side.x);" in texts.LENS_LIGHT and "dot(Nn, View." not in texts.LENS_LIGHT + texts.LENS_BENDS
    assert "/ (0.00023 * View.ViewSizeAndInvSize.x * View.ViewToClip[0][0])" in texts.LENS_BENDS
    assert "RM_2D_OFFSET" in SCRIPT
    # ROUND THE SMALL BALL the floor is bent as far as 70 cm from its middle, by 15 cm at most, and not at all beyond.
    assert "float Reach = 70 + 50 * Swell, Share = Far / Reach;" in texts.LENS_BENDS and ": 15 * saturate(Half / 15);" in texts.LENS_BENDS
    assert "float Pinch = Most * 2.6 * Share * pow(saturate(1 - Share * Share), 1.5);" in texts.LENS_BENDS
    assert 10 <= max(15 * 2.6 * share * (1 - share * share) ** 1.5 for share in (step / 100 for step in range(101))) <= 15


def test_the_ball_is_a_hole_that_throws_nothing_back():
    """The coordinating session on the first drawing, 2026-12-30: "a smooth round ball with a shine dot". No shine at all: specular 0, no highlight."""
    skin = texts.BALL_SKIN
    assert "Spec = 0;" in skin and "Rough = 1;" in skin and "return float3(0, 0, 0);" in skin
    assert not re.search(r"Shine|Sheen|Violet|Rim|Edge|Wet|\bNoise\b|\bH\b", skin)
    # WHAT IT HAS OF ITS OWN is under 6 of 255, so that it is not cut out of the picture.
    glow = [float(one) for one in re.search(r"Glow = float3\(([\d.]+), ([\d.]+), ([\d.]+)\);", skin).groups()]
    assert all(0 < srgb(one) < 8 for one in glow)
    assert "Cover *=" not in skin


def test_the_ball_and_its_lens_are_turned_the_way_the_shot_flies():
    """Until 2026-12-30 a ball stood as the world does, whichever way it flew: its threads trailed toward the world's -X."""
    turned = re.search(r"if \(Ask\.Form == ECataclysmVoidForm::Ball \|\| Ask\.Form == ECataclysmVoidForm::Lens \|\| Ask\.Form == ECataclysmVoidForm::Clot\)\n\t\t\{\n(?:\t\t\t//.*\n)+\t\t\treturn (.*);", PLACED)[1]
    assert turned == "FTransform((Ask.Toward - Ask.At).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector).ToOrientationQuat(), At)"
    unturned = re.search(r"\t\tif \(([^{]*?)\)\n\t\t\{\n\t\t\t// UNTURNED:", PLACED)[1]
    assert "Ball" not in unturned and "Lens" not in unturned and "Hole" in unturned and "Sack" in unturned
    # THE SHOT POINTS THE WAY IT FLIES, and its lens knows how wide its ball is.
    assert "const FVector Flies = Scene.On ? Scene.On->GetForwardVector() : " in ROWS and "BallInItsDisc(Part, Scene.Place.At, Flies, ShotCm(Scene));" in ROWS
    assert "Part.Asks.Add(Form(EForm::Lens, At, At + Flies, WideCm, LensCm, /*Seconds=*/0.0f));" in ROWS
    assert "0.5 * Shape.x * Wide / max(Shape.y, 1)" in texts.LENS
    # THE DUST IT TRAILS LIES BEHIND IT ACROSS THE PICTURE, 1.2 m long, and the lens is wide enough for it.
    assert "float3 Goes = Flies - V * dot(Flies, V);" in texts.LENS_LIGHT and "float Back = -dot(Cm, Flew), Off = dot(Cm, float2(-Flew.y, Flew.x));" in texts.LENS_LIGHT
    assert "saturate(1 - Back / 125)" in texts.LENS_LIGHT and float(re.search(r"constexpr float LensCm = ([\d.]+)f;", ROWS)[1]) >= 250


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
    hole = float(re.search(r"HoleCm = FMath::Clamp\(WellRadiusCm \* ([\d.]+)f", ROWS)[1]) / 2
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


def test_a_page_lies_on_its_other_side_while_it_is_still_seen_and_is_gone_within_nine_tenths_of_a_second():
    """Fold Space changes the two places, 2027-01-01. Wider than 3 meters, so it is gone at 0.9 s; the floor it came from and the far side it shows are the floor's own."""
    seconds = float(re.search(r"void TheFloorTurnsOver\(.*?constexpr float Seconds = ([\d.]+)f;", ROWS, re.DOTALL)[1])
    turned = float(re.search(r"saturate\(Part / ([\d.]+)\)", texts.PAGE)[1])
    fades, gone = (float(one) for one in re.search(r"1 - smoothstep\(([\d.]+), ([\d.]+), Told\.x\)\) \* \(Told\.y > 0 \? 1 : 0\);\nreturn", texts.PAGE_SKIN).groups())
    # THE PART NEAREST THE LINE TURNS LAST: a turn is half done at 0.5 of `smoothstep`.
    half_done = turned * (0.5 + 0.45) / 1.45
    assert seconds <= 0.9 and half_done < fades < gone <= 1.0 and turned <= 0.9
    # IT HIDES NOBODY: what stands high of it is no more than 0.55 opaque.
    assert "lerp(0.95, 0.55, smoothstep(20, 120, Told.w))" in texts.PAGE_SKIN
    half = {(round(on[0], 6), round(on[1], 6)) for face in faces_of("SM_Void_Page") for _, on, _ in face}
    assert {min(x for x, _ in half), max(x for x, _ in half)} == {0.0, 1.0} == {min(y for _, y in half), max(y for _, y in half)}


def test_the_fold_that_stays_never_shuts_and_the_mouth_is_shut_as_the_well_ends():
    stays = float(re.search(r"void AFoldStays\(.*?ShutsInSeconds = ([\d.]+)f", ROWS, re.DOTALL)[1])
    # IT STANDS FOUR SECONDS. So small a part of its way in may not be seen.
    assert 4.0 / stays < 0.01
    before = float(re.search(r"ShutBeforeItsEndSeconds = ([\d.]+)f", ROWS)[1])
    begins, lasts = (float(one) for one in re.search(r"Bite = saturate\(\(([\d.]+) - Left\) / ([\d.]+)\);", FORMS).groups())
    assert before == pytest.approx(begins - lasts), "the mouth is shut at another time before its end"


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
    wide = re.search(r"HoleCm = FMath::Clamp\(WellRadiusCm \* ([\d.]+)f, ([\d.]+)f, ([\d.]+)f\);", ROWS)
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
