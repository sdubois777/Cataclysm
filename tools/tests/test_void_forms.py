"""The scripts that make the Void's forms and the code that places them name the same things and mean the same by each number.

`generate_void_forms.py` runs inside the editor, so it is read here and not run. How the forms look is judged in pictures.
"""
from __future__ import annotations

import pathlib
import re
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import model_look_shots as shots  # noqa: E402
import void_form_shapes as shapes  # noqa: E402
import void_staff_shapes  # noqa: E402
from PIL import Image  # noqa: E402

ABILITY = ROOT / "game/Source/Cataclysm/AbilitySystem"
SCRIPT = (ROOT / "tools/generate_void_forms.py").read_text(encoding="utf-8")
PLACED = (ABILITY / "CataclysmVoidForm.cpp").read_text(encoding="utf-8")
ROWS = (ABILITY / "CataclysmSkillVisualsVoid.cpp").read_text(encoding="utf-8")
#: The look made of models, which other damage types use too: what every material of one is told.
LOOK = (ABILITY / "CataclysmModelLook.cpp").read_text(encoding="utf-8")
LOOK_HEADER = (ABILITY / "CataclysmModelLook.h").read_text(encoding="utf-8")


def built():
    return set(re.findall(r'"(\w+)": \([A-Z]+, \w+, (?:True|False)\)', re.search(r"^FORMS = \{(.*?)\}$", SCRIPT, re.MULTILINE | re.DOTALL)[1]))


def test_the_game_places_only_what_the_script_builds():
    placed = set(re.findall(r'TEXT\("/Game/\w+/\w+/(\w+)\.', PLACED))
    # THESE TWO HAVE MODELS that a script of their own brings in; here they are copied and given their material.
    more = set(re.findall(r'fleshed\("(\w+)"', SCRIPT))
    assert more == {"Mouth", "Eye"} and 'f"{MESHES}/SM_Void_{name}"' in SCRIPT
    # AND THOSE THAT ONLY THE STAFF SHOWS have a script of their own (`test_void_staff_look.py`).
    staff = {name.removeprefix("SM_Void_") for name in void_staff_shapes.SHAPES}
    # THE SHARDS WEAR ANOTHER SKIN since 2027-01-01, made of this script's texts by the Dagger's (`test_void_dagger_look.py`).
    assert built() and placed == ({f"{kind}_Void_{form}" for form in built() | more | staff for kind in ("SM", "M")} - {"M_Void_Shards"}) | {"M_Void_ShardsIn"}
    assert set(shapes.SHAPES) == {f"SM_Void_{form}" for form in built()}


def test_every_name_the_game_sets_is_one_the_materials_read():
    told = set(re.findall(r'const FName [\w:]+\(TEXT\("(\w+)"', LOOK + PLACED))
    scalars = set(re.findall(r'"(\w+)": ', re.search(r"^SCALARS = \{(.*?)\}$", SCRIPT, re.MULTILINE)[1]))
    assert told == {"BornAt", "ClosesAt", "Violet"}
    assert told - {"Violet"} <= scalars and 'parameter_name="Violet"' in SCRIPT


def test_both_sides_agree_on_the_numbers_of_each_form():
    # THE ORDER IS THE MEANING: late, seconds, own number | length, size, bend | see through.
    told = re.search(r"ToDraw\.Add\(\{Kind, Place\(Piece\), \{(.*?)\}\}\);", LOOK, re.DOTALL)[1]
    names = ["LateSeconds", "Seconds", "Own", "LengthCm", "SizeCm", "Bend", "SeeThrough"]
    assert list(dict.fromkeys(re.findall(r"Piece\.(\w+)", told))) == names
    # WHAT GROWS AND WHAT DISSOLVES is found by its place among them.
    places = dict(re.findall(r"constexpr int32 (\w+)At = (\d);", LOOK))
    assert {name: names[int(at)] for name, at in places.items()} == {"Length": "LengthCm", "Size": "SizeCm", "SeeThrough": "SeeThrough"}
    # AND THE VOID HANDS EACH ON under its own name.
    for name in ("LateSeconds", "Seconds", "SizeCm", "Bend", "SeeThrough"):
        # A TEAR IS TOLD HOW FAR ROUND IT RUNS where every other form is told its bend.
        assert re.search(rf"Piece\.{name} = (?:Ask\.Form == ECataclysmVoidForm::Tear \? .*RoundDegrees\) : )?Ask\.{name};", PLACED)
    assert "Piece.LengthCm = " in PLACED
    assert "NumbersEach = 7" in LOOK_HEADER and "for at in (0, 3)" in SCRIPT and "data_index=6" in SCRIPT
    closing = re.search(r"ClosingSeconds = ([\d.]+)f;", LOOK_HEADER)[1]
    assert f"const float ClosingSeconds = {closing};" in SCRIPT


def parts(name):
    """The faces of a shape by the thing they belong to."""
    found = {}
    for face in shapes.SHAPES[name]():
        first = min(on[0] for _, on, _ in face)
        found.setdefault(int(first) if name != "SM_Void_Arm" or first >= 10 else int(first) // 2 * 2, []).append(face)
    return found


def open_edges(faces):
    corners = [[tuple(round(one, 3) for one in at) for at, _, _ in face] for face in faces]
    edges = {(face[i - 1], face[i]) for face in corners if len(set(face)) == 3 for i in range(3)}
    return [edge for edge in edges if edge[::-1] not in edges]


def test_the_shapes_are_open_only_where_nobody_looks():
    # The light behind the slit ends at the wet edge's middle line, and a strand is open where it hangs from the body.
    for name, round_it in (("SM_Void_Tear", shapes.TEAR_ROUND), ("SM_Void_Hole", shapes.ROUND)):
        assert len(open_edges(shapes.SHAPES[name]())) == round_it
    assert all(len(open_edges(faces)) == shapes.STRING_SIDES for faces in parts("SM_Void_Drips").values())
    threads = parts("SM_Void_Threads")
    # A ROPE is open at both its ends, where it holds; the patch where it lies on the body; a drop nowhere.
    assert [len(open_edges(threads[k])) for k in sorted(threads)] == (
        [2 * shapes.STRING_SIDES] * shapes.STRINGS + [shapes.PATCH_ROUND] + [0] * shapes.DROPS)
    shards = parts("SM_Void_Shards")
    assert [len(open_edges(shards[k])) for k in sorted(shards)] == [0] * shapes.SPLINTERS + [shapes.CRATER_ROUND] * shapes.CRATERS
    # THE ARM: its foot is in the hole and its tip is drawn together to a point by the material; a piece of the floor is open below.
    arm = parts("SM_Void_Arm")
    assert set(arm) == {0, 2, 4, 6, 8} | set(range(10, 10 + shapes.STONES))
    assert len(open_edges(arm[0])) == 2 * shapes.SIDES
    assert all(len(open_edges(arm[k])) == 5 for k in range(10, 10 + shapes.STONES))


def outward(faces, middle):
    """The share of faces whose front looks away from `middle`."""
    away = [sum(n * (sum(at[i] for at, _, _ in face) / 3 - middle[i]) for i, n in enumerate(shapes.normal(face))) > 0 for face in faces]
    return sum(away) / len(away)


def middle_of(faces):
    return [sum(at[i] for face in faces for at, _, _ in face) / 3 / len(faces) for i in range(3)]


def test_every_part_turns_its_front_outward():
    """A face turned the other way is lit from behind: the first pieces of the floor were black on top (2026-12-23)."""
    arm = parts("SM_Void_Arm")
    assert outward(arm[0], (50, 0, 0)) == 1
    for tooth in range(0, len(arm[4]), 3):
        assert outward(arm[4][tooth:tooth + 3], middle_of(arm[4][tooth:tooth + 3])) == 1
    for cup in range(0, len(arm[2]), 8 * shapes.CUP_SIDES):
        outside = arm[2][cup:cup + 2 * shapes.CUP_SIDES]
        assert outward(outside, middle_of(outside)) == 1
    for stone in range(10, 10 + shapes.STONES):
        assert outward(arm[stone], middle_of(arm[stone])) == 1
        assert all(shapes.normal(face)[2] > 0 for face in arm[stone] if all(on[1] == 2 for _, on, _ in face))
    assert all(shapes.normal(face)[2] > 0 for face in arm[8] if len({at for at, _, _ in face}) == 3)
    threads, shards = parts("SM_Void_Threads"), parts("SM_Void_Shards")
    assert all(outward(threads[k], middle_of(threads[k])) == 1 for k in range(shapes.STRINGS))
    assert all(outward(shards[k], middle_of(shards[k])) == 1 for k in range(shapes.SPLINTERS))
    # THE PATCH has fingers, so it is asked which way each face looks and not from where; in its middle all corners are one.
    assert all(shapes.normal(face)[0] > 0 for face in threads[shapes.STRINGS] if len({at for at, _, _ in face}) == 3)


def test_no_two_splinters_are_alike_and_each_has_three_to_five_sides():
    found = parts("SM_Void_Shards")
    corners = [frozenset(at for face in found[k] for at, _, _ in face) for k in range(shapes.SPLINTERS)]
    assert len(set(corners)) == shapes.SPLINTERS
    # THREE RINGS OF SIDES, two triangles each, and a cap at both ends.
    assert [len(found[k]) for k in range(shapes.SPLINTERS)] == [8 * (3 + k % 3) for k in range(shapes.SPLINTERS)]
    assert "float Sides = 3 + fmod(Told.z, 3)" in SCRIPT


@pytest.mark.parametrize(("name", "count"), [("SM_Void_Threads", shapes.STRINGS + 1 + shapes.DROPS), ("SM_Void_Shards", shapes.SPLINTERS + shapes.CRATERS),
                                             ("SM_Void_Drips", shapes.HANGING)])
def test_every_corner_says_which_string_or_splinter_it_belongs_to(name, count):
    for face in shapes.SHAPES[name]():
        assert len({int(on[0]) for _, on, _ in face}) == 1
    assert {int(on[0]) for face in shapes.SHAPES[name]() for _, on, _ in face} == set(range(count))
    assert f"min(floor(UV.x), {count - 1})" in SCRIPT


def test_an_arm_is_as_thick_everywhere_and_its_suckers_sit_on_one_side():
    # HOW THICK IT IS WHERE says the material, which would be wrong twice over on a model that is thinner at its tip.
    found = parts("SM_Void_Arm")
    tube = [at for face in found[0] for at, _, _ in face]
    assert {round(x) for x, _, _ in tube} >= {0, 100} and {round(max(abs(y) for x, y, _ in tube if round(x) == end)) for end in (0, 100)} == {10}
    assert all(z < 0 for face in found[2] + found[4] for (_, _, z), _, _ in face)


def test_an_arm_that_grips_stands_where_its_material_thinks_it_does():
    away = re.search(r"return GripsCm \+ ([\d.]+)f \* SizeCm;", (ABILITY / "CataclysmVoidForm.h").read_text(encoding="utf-8"))[1]
    assert f"float Far = Round + {away} * Shape.y" in SCRIPT
    along = re.search(r"constexpr float GoesAlong = ([\d.]+)f;", PLACED)[1]
    assert f"Along = Shape.z < -{float(along):.0f};" in SCRIPT and f"(Along ? {float(along):.0f} : 0)" in SCRIPT
    assert "Piece.Bend = -Ask.GripsCm - (Ask.bGoesAlong ? GoesAlong : 0.0f);" in PLACED


def test_the_suckers_lie_flat_on_the_arm():
    """Standing out by more than half the arm's own thickness, they looked like thorns from the game's camera (2026-12-24)."""
    found = parts("SM_Void_Arm")
    lowest = min(z for face in found[0] for (_, _, z), _, _ in face)
    assert lowest - min(z for face in found[2] + found[4] for (_, _, z), _, _ in face) < 0.15 * shapes.ARM_THICK


def test_a_strand_sticks_wide_is_thin_in_the_middle_and_they_lie_apart():
    """The picture has 0.75 pixels to a centimetre. Four ropes of three pixels, one over the other, with a line of light thinner than a pixel, were
    drawn as loose grey hair; thick in the middle they were blades (2026-12-24)."""
    thin, wrist, on_the_skin = map(float, re.search(r"float Fat = ([\d.]+) \+ ([\d.]+) \* exp\(-Off / 8\) \+ ([\d.]+) \* exp", SCRIPT).groups())
    apart = float(re.search(r"To\.y = Side \* Shape\.y \* \([\d.]+ \* Fan \+ \(Torn \? [\d.]+ : ([\d.]+) \* Mid\)", SCRIPT)[1])
    assert thin + wrist + on_the_skin > 3 * thin and apart > 2 * thin
    asked = [float(size) for size in re.findall(r"Form\(EForm::Threads, .*?, 0\.0f, ([\d.]+)f, [\d.]+f\)", ROWS)]
    # AND RIP AWAY'S WITH AN EYE AT ITS END, whose time has a name.
    asked += [float(size) for size in re.findall(r"Form\(EForm::Threads, .*?, 0\.0f, ([\d.]+)f, StripSeconds\)", ROWS)]
    assert len(asked) == 6 and all(2 * thin * size * 0.75 > 1.9 for size in asked), asked
    # ITS LINE OF LIGHT fades where the strand is too thin for it.
    assert "smoothstep(1.2, 3.0, Told.w)" in SCRIPT and "Told.w = Fat;" in SCRIPT


def test_the_slimes_folds_are_laid_on_from_two_sides():
    # THE LINE THAT IS TAKEN OUT has to be there, or the folds are the slanting ones again and nothing says so.
    line = re.search(r'^FOLDS = "(.*)\\n"$', SCRIPT, re.MULTILINE)[1]
    assert SCRIPT.count(line) == 2
    assert '"Own": carried(g, g.node(unreal.MaterialExpressionPreSkinnedNormal))' in SCRIPT


def _text(name):
    """One of the script's texts, from its name to the quotes that end it."""
    return SCRIPT.split(f"\n{name} = AGE + \"\"\"")[1].split('"""')[0]


def test_what_comes_out_fast_stands_still_with_its_corners():
    """A corner that slides far in one picture is not found by the engine in the picture before, and the form breaks into grains (2026-12-24)."""
    way = re.search(r"float3 To = float3\(\(Torn \? Begins : 6\) \+ Whole \* s, 0, 0\);", _text("PULL"))
    assert way, "a strand's corners do not stand at fixed places"
    assert "Shot" not in re.search(r"Whole = ([^;]+?), Tip", _text("PULL"))[1]
    glass = re.search(r"float3 To = Root \+ D \* (.+?)Big \+ \(Beside(.+);", _text("STUCK"))
    assert "In" not in re.findall(r"\w+", glass[1]), "the glass slides along its way"
    assert "There" in re.findall(r"\w+", glass[2]), "the glass is there at once"
    assert not re.search(r"\bs \* Out\b|\(1 - Out\) \* Long", SCRIPT), "the arm is pushed out whole"


def test_no_strand_is_thinner_than_three_drawn_pixels_or_three_centimetres():
    assert "max(1.9 * Fat, max(3.5, 3.5 / Drawn))" in _text("PULL"), "seven centimetres and seven pixels: thinner, they broke up into grains"
    assert SCRIPT.count("1.5 / Drawn") == 1, "the arm"


def test_what_hangs_on_the_end_of_threads_goes_as_the_material_draws_it_in():
    header = (ABILITY / "CataclysmVoidForm.h").read_text(encoding="utf-8")
    holds, before = (float(re.search(rf"{name} = ([\d.]+)f;", header)[1]) for name in ("ThreadsHoldSeconds", "ThreadsInBeforeEndSeconds"))
    begins, less = map(float, re.search(r"saturate\(\(t - ([\d.]+)\) / max\(When\.y - ([\d.]+), ", _text("PULL")).groups())
    assert (holds, round(holds + before, 3)) == (begins, less) and "Pull *= Pull;" in _text("PULL")
    assert "FMath::Lerp(InFrom, InTo, Share * Share)" in LOOK
    # THE EYE IS OPEN, a third of a second after it came, before a tenth of the way is behind it.
    strip = float(re.search(r"constexpr float StripSeconds = ([\d.]+)f;", ROWS)[1])
    assert ((0.34 - begins) / (strip - less)) ** 2 < 0.1


def test_an_eye_turned_to_the_camera_counts_on_what_its_material_adds():
    header = (ABILITY / "CataclysmVoidForm.h").read_text(encoding="utf-8")
    assert f"+ float2({float(re.search(r'EyeLooksUpDegrees = ([0-9.]+)f;', header)[1]):.0f}, 0);" in _text("LIDS")


def test_the_hole_of_an_eye_and_falling_drops_are_told_apart_from_a_tear_and_strands():
    """Rip Away with its enchantment. A tear that is not one is told 0 or more, and strands nought, or every tear and strand of the Void would change."""
    assert re.search(r"Tear && Ask\.bOfAnEye\)\s*\{\s*Piece\.Bend = -1\.0f;", PLACED) and "bool OfAnEye = Shape.z < -0.5;" in _text("SLIT")
    assert "(OfAnEye ? 3 : 1) + In" in _text("SLIT") and "(OfAnEye ? -1 : 0)" in _text("SLIT")
    skin = SCRIPT.split('\nTEAR_SKIN = WET + """')[1].split('"""')[0]
    assert [float(one) for one in re.findall(r"if \(Told\.z [<>] (-?[\d.]+)\)", skin)] == [-0.5, 2.5, 0.5]
    assert "Piece.Bend = Ask.bFalls ? 1.0f : 0.0f;" in PLACED and "if (Shape.z > 0.5)" in _text("HANG")


def test_the_game_chooses_an_arm_that_hits_true_by_the_waves_the_material_draws():
    bend = _text("BEND")
    up = re.search(r"\+ \(0\.18 \+ 0\.42 \* u\) \* sin\(Now \* ([\d.]+) \+ Seed \* ([\d.]+) - ([\d.]+) \* u\)", bend).groups()
    side = re.search(r"Side = \(0\.12 \+ 0\.45 \* u\) \* sin\(Now \* ([\d.]+) \+ Seed \* ([\d.]+) - ([\d.]+) \* u\)", bend).groups()
    chosen = re.findall(r"\* \((0\.\d+) \+ (0\.\d+) \* Along\) \* FMath::Sin\(Now \* ([\d.]+) \+ Own \* ([\d.]+) - ([\d.]+) \* Along\)", PLACED)
    assert [tuple(map(float, one)) for one in chosen] == [(0.18, 0.42, *map(float, up)), (0.12, 0.45, *map(float, side))]


def test_the_game_and_the_material_mean_the_same_bundle_of_shards():
    assert "Piece.Bend = static_cast<float>(Ask.OnlyBundle);" in PLACED and "Bundle.OnlyBundle = Index + 1;" in ROWS
    assert "abs(Shape.z - 1 - Bundle) > 0.5 ? 0 : 1" in SCRIPT
    assert len(re.findall(r"\{(?:Shoulder|Chest|Hip), (?:Side|FVector|Ahead)", ROWS)) == shapes.CRATERS


def test_the_slime_on_the_body_moves_it_by_less_than_half_a_centimetre():
    """Moved by up to 14 cm, each side of a hard edge went its own way and the body looked like torn feathers (2026-12-23)."""
    moves = re.search(r'^COAT_MOVES = COAT \+ """(.*?)"""', SCRIPT, re.MULTILINE | re.DOTALL)[1]
    at_rest, sways = map(float, re.search(r"return N \* On \* \(([\d.]+) \+ ([\d.]+) \* sin\(", moves).groups())
    assert at_rest + sways < 0.5
    assert "Violet" not in re.search(r'^COAT_SKIN = WET_ONLY\.replace\(FOLDS, COAT_FOLDS\) \+ COAT \+ """(.*?)"""', SCRIPT, re.MULTILINE | re.DOTALL)[1]


@pytest.mark.parametrize(("name", "axis"), [("SM_Void_Tear", 1), ("SM_Void_Hole", 2)])
def test_a_tear_and_a_hole_turn_their_front_to_the_camera(name, axis):
    # THE ENGINE TURNS THE LIGHT ROUND on the back of a face, and does not draw the hole's back at all.
    whole = [face for face in shapes.SHAPES[name]() if len({tuple(round(one, 3) for one in at) for at, _, _ in face}) == 3]
    inside = [face for face in whole if all(on[1] >= 2 for _, on, _ in face)]
    top = [face for face in whole if all(0.01 < on[1] < 0.49 for _, on, _ in face)]
    assert inside and top
    assert all(shapes.normal(face)[axis] > 0 for face in inside + top)


def test_what_death_uses_too_names_no_damage_type():
    for text in (LOOK, LOOK_HEADER):
        code = re.sub(r"/\*.*?\*/|//[^\n]*", "", text, flags=re.DOTALL)
        assert "ACataclysmModelLook" in code and not re.search(r"Void|Death|Demonic|\bWar", code)


def test_a_hole_stays_under_an_enemys_warning():
    # AN ENEMY'S WARNING is drawn up to four centimetres over the floor and must never be covered.
    rim = re.search(r"([\d.]+) \* Open \+ P\.z / 9 \* ([\d.]+) \* Open", SCRIPT)
    assert float(rim[1]) + float(rim[2]) < 4, "the edge of the hole an arm comes out of"
    low, most = map(float, re.search(r"float3\(0, 0, ([\d.]+) \+ min\(0\.35 \* Fat, ([\d.]+)\)", SCRIPT).groups())
    assert low + most < float(re.search(r"MarkerThicknessCm = ([\d.]+)f;", (ABILITY / "CataclysmTelegraphMarker.h").read_text(encoding="utf-8"))[1])


def test_a_form_that_changes_nothing_measures_nothing():
    grey = Image.new("RGB", (100, 100), (90, 90, 90))
    assert shots.measured(grey, grey, (0, 0, 100, 100)) == (0, 0, 0)
    half = grey.copy()
    half.paste((10, 10, 10), (0, 0, 50, 100))
    part, down, up = shots.measured(grey, half, (0, 0, 100, 100))
    assert (part, down, up) == (50, 80, 0)


def test_the_tool_reads_what_the_game_writes():
    code = (ABILITY / "CataclysmModelLookShots.cpp").read_text(encoding="utf-8")
    assert "MODEL LOOK AT: %s %s %.0f %.0f %.0f %.0f" in code and "MODEL LOOKS: done" in code and "MODEL LOOKS COST: " in code
    assert tuple(re.findall(r'\{TEXT\("(\w+)"\), (?:nullptr|TEXT)', code)) == shots.FLOORS + shots.DUNGEON
    alone = re.search(r'FFloor DungeonFloor\[\] = \{\{TEXT\("(\w+)"\)', code)[1]
    assert (alone,) == shots.DUNGEON
    assert "-CataclysmModelLooks=" in code and "-CataclysmLooksOf=" in code
    assert shots.boxes("MODEL LOOK AT: dark arm 900 500 960 300\n") == {("dark", "arm"): (860, 270, 1000, 530)}


def test_every_list_of_the_game_is_known_to_the_tool_and_measured_while_it_is_shown():
    lists = {}
    for file in ABILITY.glob("Cataclysm*Shots.cpp"):
        code = file.read_text(encoding="utf-8")
        for name, seconds in re.findall(r'FAdds \w+\(FList\{TEXT\("(\w+)"\), .*?, ([\d.]+)f, ', code):
            lists[name] = (code, float(seconds))
            assert ("/*bInTheDungeonsLight=*/true" in code) == (shots.KINDS[name].floors == shots.DUNGEON)
    assert set(lists) == set(shots.KINDS) and "Void" in lists
    for name, (code, seconds) in lists.items():
        kind = shots.KINDS[name]
        said = set(re.findall(r'SayWhere\((?:Which == 1 \? )?TEXT\("(\w+)"\)(?: : TEXT\("\w+"\))?', code))
        said |= set(re.findall(r'SayWhere\(Which == 1 \? TEXT\("\w+"\) : TEXT\("(\w+)"\)', code))
        # A LIST WITH A PALE AND A DARK BODY puts the body's name behind the look's; the look's name is written once.
        twice = {look for look in kind.measured if look not in said and look.endswith(("_pale", "_dark"))}
        assert set(kind.measured) == said | twice
        for look in twice:
            assert re.search(rf'TEXT\("{look[:-5]}(?:_%s)?"\)', code), look
        assert max(*kind.moments, *kind.measured.values()) < seconds
        first = min(float(at) for at in re.findall(r"\{([\d.]+)f, &", code))
        assert kind.before < first <= min(kind.moments)


def test_the_slime_on_the_hands_is_told_only_what_its_material_reads():
    slime, header = ((ABILITY / f"CataclysmVoidSlime.{kind}").read_text(encoding="utf-8") for kind in ("cpp", "h"))
    told = set(re.findall(r'Set(?:Scalar|Vector)ParameterValue\(TEXT\("(\w+)"', slime))
    assert told == {"HandR", "HandL", "ReachR", "ReachL", "Violet"}
    assert "/Game/Effects/Materials/M_Void_Slime.M_Void_Slime" in slime and 'fx.create("M_Void_Slime"' in SCRIPT
    made = re.search(r"^def coat\(noise\).*?(?=^def )", SCRIPT, re.MULTILINE | re.DOTALL)[0]
    scalars = re.search(r"^COAT_SCALARS = \{(.*?)\}$", SCRIPT, re.MULTILINE)[1]
    assert all(f'"{name}"' in made + scalars for name in told)
    # HOW LONG IT TAKES TO DRAW BACK is said on both sides.
    goes = re.search(r"GoesSeconds = ([\d.]+)f;", header)[1]
    assert f"saturate((ClosesAt + {goes} - Now) / {goes})" in SCRIPT


def test_the_eye_opens_toward_the_camera_above_it_and_its_ball_never_leaves_its_lids():
    """The camera stands up to 35 degrees above where the eye is turned, and at the model's own 1 the upper lid stops at 19 (2026-12-24)."""
    lids = _text("LIDS")
    assert float(re.search(r"return ([\d.]+) \* smoothstep", lids).group(1)) >= 2
    sways, up = map(float, re.search(r"\* float2\((\d+), \d+\) \+ float2\((\d+), 0\)", lids).groups())
    assert 10 <= up and up + sways / 2 <= 25, "the model's own text allows 25 degrees up"
