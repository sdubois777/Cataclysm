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
    # ALL THAT DARKENS OR SHIFTS goes by that, but for the core and its one arc.
    assert "float Dark = Space * " in texts.LENS_LIGHT and "* pow(Space, 0.25) * smoothstep(0.12, 0.35, Out)" in texts.LENS_LIGHT
    assert "Clear = saturate(max(max(max(Dark, Core), max(0.7 * Streak, Smear)), Arc))" in texts.LENS_LIGHT
    assert "return Side * Space * Cm" in texts.LENS_BENDS
    assert "Edge" not in texts.LENS_LIGHT and "Ring" not in texts.LENS_LIGHT + texts.LENS_BENDS
    # THE ARC LIES ON A THIRD OF THE RIM: where the cosine of the way round is over a half, 60 degrees to either side.
    least = float(re.search(r"float Third = smoothstep\(([\d.]+), ", texts.LENS_LIGHT)[1])
    assert abs(2 * math.acos(least) / math.tau - 1 / 3) < 0.01
    turns = float(re.search(r"float Turn = Round - Now \* ([\d.]+);", texts.LENS_LIGHT)[1])
    assert turns * 0.12 > math.radians(60), "it turns quickly: a sixth of the way round while it is seen"
    # THE BLACK CORE IS 40 TO 60 CM, and there for the last 0.12 seconds of the 0.2 it hangs.
    fist = float(re.search(r"constexpr float FistCm = ([\d.]+)f;", ROWS)[1])
    rim = float(re.search(r"float Rim = Crush \? ([\d.]+) ", texts.LENS_LIGHT)[1])
    assert 40 <= fist * rim <= 60
    assert "smoothstep(0.0, 0.4, Hung)" in texts.LENS_LIGHT and "(Crush ? smoothstep(0.35, 0.5, Hung) : 1)" in texts.LENS_LIGHT
    # THE BASIC ATTACK'S CORE IS SMALL, a body of its own, and the lens round it lays the arc just outside it.
    assert "return FMath::Clamp(Scene.Place.RadiusCm, 35.0f, 45.0f);" in ROWS
    wider = float(re.search(r"constexpr float RingIsWider = ([\d.]+)f;", ROWS)[1])
    small = float(re.search(r"Rim = Crush \? .*? : ([\d.]+) \+", texts.LENS_LIGHT)[1])
    assert 1 / wider < small < 1.25 / wider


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
    assert f": 0.6 * R * smoothstep({rim}, 0.62, Out);" in texts.LENS_BENDS


def test_torn_threads_trail_behind_the_ball_that_flies():
    faces = faces_of("SM_Void_Ball")
    threads: dict = {}
    for face in faces:
        assert len({int(on[0]) for _, on, _ in face}) == 1
        threads.setdefault(int(face[0][1][0]), []).append(face)
    assert set(threads) == set(range(shapes.THREADS + 1)) and 3 <= shapes.THREADS <= 4
    # NO TWO CORNERS OF TWO THREADS ARE ONE PLACE: the editor keeps one corner for a place of this model.
    places: dict = {}
    for which in range(1, shapes.THREADS + 1):
        for face in threads[which]:
            for at, _, _ in face:
                assert places.setdefault(at, which) == which
        assert all(at[0] < 0 and 0 <= on[1] <= 1 for face in threads[which] for at, on, _ in face), "behind it, along -X"
    assert all(int(on[0]) == 0 for face in faces_of("SM_Void_Lens") for _, on, _ in face), "the lens has none"
    assert "if (k > 0.5)" in texts.BALL and "To = Shuts ? float3(0, 0, 0) : To;" in texts.BALL and "Told.z = 2 + s;" in texts.BALL
    assert "if (Told.z > 1.5)" in texts.BALL_SKIN and "Rim" not in texts.BALL_SKIN and "Edge" not in texts.BALL_SKIN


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
