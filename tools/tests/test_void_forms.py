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
from PIL import Image  # noqa: E402

ABILITY = ROOT / "game/Source/Cataclysm/AbilitySystem"
SCRIPT = (ROOT / "tools/generate_void_forms.py").read_text(encoding="utf-8")
PLACED = (ABILITY / "CataclysmVoidForm.cpp").read_text(encoding="utf-8")
#: The look made of models, which other damage types use too: what every material of one is told.
LOOK = (ABILITY / "CataclysmModelLook.cpp").read_text(encoding="utf-8")
LOOK_HEADER = (ABILITY / "CataclysmModelLook.h").read_text(encoding="utf-8")


def built():
    return set(re.findall(r'"(\w+)": \([A-Z]+, \w+, (?:True|False)\)', re.search(r"^FORMS = \{(.*?)\}$", SCRIPT, re.MULTILINE)[1]))


def test_the_game_places_only_what_the_script_builds():
    placed = set(re.findall(r'TEXT\("/Game/\w+/\w+/(\w+)\.', PLACED))
    # THESE TWO HAVE MODELS that a script of their own brings in; here they are copied and given their material.
    more = set(re.findall(r'fleshed\("(\w+)"', SCRIPT))
    assert more == {"Mouth", "Eye"} and 'f"{MESHES}/SM_Void_{name}"' in SCRIPT
    assert built() and placed == {f"{kind}_Void_{form}" for form in built() | more for kind in ("SM", "M")}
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


@pytest.mark.parametrize("name", shapes.SHAPES)
def test_a_shape_has_no_hole_but_an_arms_foot(name):
    corners = [[tuple(round(one, 3) for one in at) for at, _, _ in face] for face in shapes.SHAPES[name]()]
    corners = [face for face in corners if len(set(face)) == 3]
    edges = {(face[i - 1], face[i]) for face in corners for i in range(3)}
    open_ones = [edge for edge in edges if edge[::-1] not in edges]
    if name == "SM_Void_Arm":
        # THE FOOT IS UNDER THE FLOOR, and the cups are set on the arm, their outer ring sunk into it.
        foot = [edge for edge in open_ones if edge[0][0] == edge[1][0] == 0]
        assert len(foot) == shapes.SIDES
        assert len(open_ones) - len(foot) == 2 * 2 * shapes.SUCKERS * shapes.CUP_SIDES
    elif name in ("SM_Void_Tear", "SM_Void_Hole"):
        # The light behind the slit ends at the wet edge's middle line.
        assert len(open_ones) == shapes.ROUND
    else:
        # A string is open at both its ends, where it holds; a splinter is closed.
        assert len(open_ones) == (2 * shapes.STRINGS * shapes.STRING_SIDES if name == "SM_Void_Threads" else 0)


@pytest.mark.parametrize(("name", "count"), [("SM_Void_Threads", shapes.STRINGS), ("SM_Void_Shards", shapes.SPLINTERS)])
def test_every_corner_says_which_string_or_splinter_it_belongs_to(name, count):
    for face in shapes.SHAPES[name]():
        assert len({int(on[0]) for _, on, _ in face}) == 1
    assert {int(on[0]) for face in shapes.SHAPES[name]() for _, on, _ in face} == set(range(count))
    assert f"min(floor(UV.x), {count - 1})" in SCRIPT


def test_an_arm_has_the_layout_a_model_can_take_the_place_of():
    corners = [at for face in shapes.arm() for at, _, _ in face]
    assert min(x for x, _, _ in corners) == 0 and 100 <= max(x for x, _, _ in corners) < 102
    assert max(abs(y) for x, y, _ in corners if x == 0) == pytest.approx(10, abs=0.5)
    cups = [at for face in shapes.arm() for at, on, _ in face if on[0] >= 2]
    assert cups and all(z < 0 for _, _, z in cups)


def test_the_modelled_arm_is_turned_into_the_layout_of_the_one_made_here():
    """It stands along Z with its suckers toward +X; made here, it lies along X with them toward -Z. A turn, so that no side is swapped."""
    words = re.search(r'^BEND_MODELLED = """(.*?)"""', SCRIPT, re.MULTILINE | re.DOTALL)[1]
    turns = {}
    for name in ("P", "N"):
        rows = [part.strip().split("/")[0].strip() for part in re.search(rf"^{name} = float3\((.*?)\);", words, re.MULTILINE)[1].split(",")]
        turns[name] = [[(-1 if row.startswith("-") else 1) * (row[-1] == axis) for axis in "xyz"] for row in rows]
    assert turns["P"] == turns["N"], "the corners and their directions are turned the same way"
    a, b, c = turns["P"]
    crossed = [b[1] * c[2] - b[2] * c[1], b[2] * c[0] - b[0] * c[2], b[0] * c[1] - b[1] * c[0]]
    assert sum(x * y for x, y in zip(a, crossed, strict=True)) == 1
    assert [row[2] for row in turns["P"]] == [1, 0, 0], "up along the model is out along the arm"
    assert [row[0] for row in turns["P"]] == [0, 0, -1], "the suckers' side"
    assert "return To - Own;" in SCRIPT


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
    assert tuple(re.findall(r'\{TEXT\("(\w+)"\), (?:nullptr|TEXT)', code)) == shots.FLOORS
    assert "-CataclysmModelLooks=" in code and "-CataclysmLooksOf=" in code
    assert shots.boxes("MODEL LOOK AT: dark arm 900 500 960 300\n") == {("dark", "arm"): (860, 270, 1000, 530)}


def test_every_list_of_the_game_is_known_to_the_tool_and_measured_while_it_is_shown():
    lists = {}
    for file in ABILITY.glob("Cataclysm*Shots.cpp"):
        code = file.read_text(encoding="utf-8")
        for name, seconds in re.findall(r'FAdds \w+\(FList\{TEXT\("(\w+)"\), .*?, ([\d.]+)f, ', code):
            lists[name] = (code, float(seconds))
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
