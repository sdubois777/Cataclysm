"""The arms of Grasping Tentacles: what the game tells each arm and what its material reads are the same numbers in the same order.

`generate_grasping_arms.py` runs inside the editor, so it is read here and not run. How the arms look is judged in pictures.
"""
from __future__ import annotations

import ast
import math
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPT = (ROOT / "tools/generate_grasping_arms.py").read_text(encoding="utf-8")
FORMS = (ROOT / "tools/generate_void_forms.py").read_text(encoding="utf-8")
ARMS = (ROOT / "game/Source/Cataclysm/Dungeon/CataclysmGraspingArms.cpp").read_text(encoding="utf-8")
HEADER = (ROOT / "game/Source/Cataclysm/Dungeon/CataclysmGraspingArms.h").read_text(encoding="utf-8")


def of_the_script(name):
    """A value the script gives this name, worked out without the editor."""
    found = {}
    for one in ast.parse(SCRIPT).body:
        if isinstance(one, ast.Assign) and ast.unparse(one.targets[0]) in ("(POINTS, ROOT_DEEP)", "NUMBERS", "NAME", "THICKEST", "PACKED"):
            exec(ast.unparse(one), found)
    return found[name]


def test_an_arm_is_told_what_its_material_reads():
    points = int(re.search(r"int32 Points = (\d+);", HEADER)[1])
    names = of_the_script("NUMBERS")
    assert of_the_script("POINTS") == points and len(names) == 36 == len(set(names))
    assert names[:3] == ("X1", "Y1", "Z1") and names[3 * (points - 1):] == ("Rooted", "Middled", "Looks", "Owns", "Went3", "Went5", "Went7", "Went9", "Spare")
    assert ("{TwoInOne(One.At[0]), TwoInOne(Feet), ThreeInOne(One.ThickCm / ThickestCm, Alive, SeeThrough), ThreeInOne(One.Own, One.Winds, 0.0)}") in ARMS
    assert "for (int32 Point = 3; Point < FCataclysmGraspingArm::Points; Point += 2)" in ARMS
    packed = of_the_script("PACKED")
    assert [packed[name] for name in ("Thick", "Alive", "See", "Seed", "Winds")] == ["(Three(Looks).x * 32.0)", "Three(Looks).y", "Three(Looks).z", "Three(Owns).x", "Three(Owns).y"]
    assert float(re.search(r"ThickestCm = ([\d.]+);", ARMS)[1]) == of_the_script("THICKEST")
    assert float(re.search(r"RootDeepCm = ([\d.]+);", ARMS)[1]) == of_the_script("ROOT_DEEP")


def test_what_is_packed_comes_out_as_it_went_in():
    """The game's packing and the shader's unpacking, both as they are written there."""
    three = lambda *shares: sum(round(255 * share) * 256**k for k, share in enumerate(shares))  # noqa: E731
    two = lambda x, y: round(4 * (x + 512)) + 4096 * round(4 * (y + 512))  # noqa: E731
    apart = lambda told: [math.fmod(told // 256**k, 256) / 255 for k in range(3)]  # noqa: E731
    assert "Step(A) + 256.0 * Step(B) + 65536.0 * Step(C)" in ARMS and "Step(Place.X) + 4096.0 * Step(Place.Y)" in ARMS and "4.0 * (Cm + 512.0)" in ARMS
    packed = of_the_script("PACKED")
    assert packed["Three(v)"] == "(fmod(floor((v) / float3(1, 256, 65536)), 256) / 255)" and packed["Two(v)"] == "(float2(fmod(v, 4096), floor((v) / 4096)) / 4 - 512)"
    # A FLOAT HOLDS EVERY WHOLE NUMBER below 2 to the 24th.
    assert three(1, 1, 1) < 2**24 and two(511.75, 511.75) < 2**24
    assert all(abs(a - b) < 1 / 500 for a, b in zip(apart(three(0.2, 0.7, 1)), (0.2, 0.7, 1), strict=True))
    told = two(-13.25, 480.5)
    assert (told % 4096 / 4 - 512, told // 4096 / 4 - 512) == (-13.25, 480.5)
    # WHAT LIES STILL is told as exactly that, and nothing else is: else every still arm is smeared.
    assert "(FVector(127.0) + 4.0 * (" in ARMS and packed["Went(v)"] == "((Three(v) * 255 - 127) / 4)"
    assert (apart(three(127 / 255, 127 / 255, 131 / 255))[0] * 255 - 127) / 4 == 0


def test_an_arm_is_as_thick_as_the_game_counts_with():
    """Else it hangs over the floor or lies in it."""
    game = [float(one) for one in re.search(r"FMath::Max\(([\d.]+)f \* ThickCm \* \(([\d.]+)f \* FMath::Pow\(.*?, ([\d.]+)f\) \+ ([\d.]+)f\), ([\d.]+)f\)", ARMS).groups()]
    drawn = [float(one) for one in re.search(r"max\(([\d.]+) \* Thick \* \(([\d.]+) \* pow\(saturate\(1 - s\), ([\d.]+)\) \+ ([\d.]+)\), max\(([\d.]+),", SCRIPT).groups()]
    assert game == drawn == [0.5, 0.9, 0.5, 0.1, 2.0]


def test_they_wear_the_voids_arm_and_change_nothing_of_it():
    assert "/Game/Effects/Meshes/SM_Void_Arm.SM_Void_Arm" in ARMS and f"M_Void_{of_the_script('NAME')}.M_Void_" in ARMS
    assert "forms.ARM_SKIN" in SCRIPT and "SM_Void_" not in "".join(re.findall(r"(?:replace|fx\.save)\((.*?)\)", SCRIPT))
    # WHAT IS PUT BEFORE THE END OF THAT SKIN'S TEXT needs its end to be this one.
    assert re.search(r'^ARM_SKIN = WET \+ """.*?return Skins;\n"""$', FORMS, re.MULTILINE | re.DOTALL)
    # NO ROUND HOLE AND NO PIECES OF IT: those tell the player's own arm from these.
    assert "if (UV.x > 5.5)" in SCRIPT and "return -P;" in SCRIPT
