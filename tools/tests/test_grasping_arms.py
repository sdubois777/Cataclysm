"""The arms of Grasping Tentacles: what the game tells each arm and what its material reads are the same numbers in the same order.

`generate_grasping_arms.py` runs inside the editor, so it is read here and not run. How the arms look is judged in pictures.
"""
from __future__ import annotations

import ast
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
        if isinstance(one, ast.Assign) and ast.unparse(one.targets[0]) in ("(POINTS, ROOT_DEEP)", "NUMBERS", "NAME"):
            exec(ast.unparse(one), found)
    return found[name]


def test_an_arm_is_told_what_its_material_reads():
    points = int(re.search(r"int32 Points = (\d+);", HEADER)[1])
    names = of_the_script("NUMBERS")
    assert of_the_script("POINTS") == points and len(names) == 36 == len(set(names))
    assert names[:5] == ("RootX", "RootY", "X1", "Y1", "Z1") and names[2 + 3 * (points - 1):] == ("Thick", "Alive", "See", "Seed", "Winds", "MiddleX", "MiddleY")
    told = re.search(r"Told\.Append\(\{(One\.ThickCm.*?)\}\);", ARMS)[1]
    assert re.sub(r"static_cast<float>\((.*?)\)", r"\1", told).split(", ") == ["One.ThickCm", "Alive", "SeeThrough", "One.Own", "One.Winds", "Feet.X", "Feet.Y"]
    assert float(re.search(r"RootDeepCm = ([\d.]+);", ARMS)[1]) == of_the_script("ROOT_DEEP")


def test_an_arm_is_as_thick_as_the_game_counts_with():
    """Else it hangs over the floor or lies in it."""
    game = [float(one) for one in re.search(r"FMath::Max\(([\d.]+)f \* ThickCm \* \(([\d.]+)f \* FMath::Pow\(.*?, ([\d.]+)f\) \+ ([\d.]+)f\), ([\d.]+)f\)", ARMS).groups()]
    drawn = [float(one) for one in re.search(r"max\(([\d.]+) \* Thick \* \(([\d.]+) \* pow\(saturate\(1 - s\), ([\d.]+)\) \+ ([\d.]+)\), max\(([\d.]+),", SCRIPT).groups()]
    assert game == drawn == [0.5, 0.9, 0.8, 0.1, 2.0]


def test_they_wear_the_voids_arm_and_change_nothing_of_it():
    assert "/Game/Effects/Meshes/SM_Void_Arm.SM_Void_Arm" in ARMS and f"M_Void_{of_the_script('NAME')}.M_Void_" in ARMS
    assert "forms.ARM_SKIN" in SCRIPT and "SM_Void_" not in "".join(re.findall(r"(?:replace|fx\.save)\((.*?)\)", SCRIPT))
    # WHAT IS PUT BEFORE THE END OF THAT SKIN'S TEXT needs its end to be this one.
    assert re.search(r'^ARM_SKIN = WET \+ """.*?return Skins;\n"""$', FORMS, re.MULTILINE | re.DOTALL)
    # NO ROUND HOLE AND NO PIECES OF IT: those tell the player's own arm from these.
    assert "if (UV.x > 5.5)" in SCRIPT and "return -P;" in SCRIPT
