"""The looks of the Void's greatsword agree with its skills' rows, and the floor that moves under Collapse and Fall Inward moves alone.

The materials and the C++ are read here and not run. How it looks is judged in the film (`CataclysmVoidFilm.cpp`, Greatsword).
"""
from __future__ import annotations

import csv
import math
import pathlib
import re
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import void_form_shapes  # noqa: E402
import void_staff_shapes as shapes  # noqa: E402
import void_staff_texts as texts  # noqa: E402

ABILITY = ROOT / "game/Source/Cataclysm/AbilitySystem"
ROWS = (ABILITY / "CataclysmSkillVisualsVoid.cpp").read_text(encoding="utf-8")
EYES = (ABILITY / "CataclysmBladeEyes.h").read_text(encoding="utf-8")
FILM = (ABILITY / "CataclysmVoidFilm.cpp").read_text(encoding="utf-8")
MOVES = (ABILITY / "CataclysmSkillMovementsVoid.cpp").read_text(encoding="utf-8")


def shape_of(row: str) -> dict[str, str]:
    """What the row says of its shape: `Radius=3.5; Angle=140` by name."""
    with open(ROOT / "game/Data/WeaponSkills.csv", encoding="utf-8-sig", newline="") as table:
        lines = list(csv.reader(table))
    found = [line for line in lines if line[0] == row]
    assert len(found) == 1, row
    return dict(re.findall(r"(\w+)=([^;]+)", next(cell for cell in found[0][6:] if "=" in cell)))


def test_as_many_eyes_as_the_store_has_hits_in_it():
    """"Each hit you land closes one": so a full one has as many as it takes to empty it."""
    row = shape_of("Void_Greatsword_Support")
    most = int(re.search(r"int32 Most = (\d+);", EYES)[1])
    assert most == float(row["StoreCapPercent"]) / float(row["StoreSpentPerHit"])
    along = [float(one) for one in re.search(r"Along\[Most\] = \{([\d., ]+)\};", EYES)[1].split(", ")]
    assert len(along) == most and along == sorted(along) and 0.3 < along[0] and along[-1] < 0.9


def test_erasure_tears_as_far_round_as_it_strikes():
    degrees = float(re.search(r"ErasureDegrees = ([\d.]+)f;", ROWS)[1])
    assert degrees == float(shape_of("Void_Greatsword_Heavy")["Angle"])


def test_the_cloth_moves_the_picture_of_the_floor_alone():
    """The coordinating session, 2027-01-01: "Whatever stands on it ... must look exactly as without it: mask by height over the floor, not by opacity"."""
    takes = texts.CLOTH_TAKES
    # BOTH PLACES ARE ASKED: what is behind the pixel, and what is where its picture would come from.
    # IT THINS OVER 6 cm AT BOTH ENDS, and where its picture comes from nothing higher than a foot's sole is taken.
    upper, full, lower, full_below = (float(one) for one in re.search(r"Is = smoothstep\((\d+), (\d+), Here\) \* smoothstep\(-(\d+), -(\d+), Here\);", takes).groups())
    assert upper - full == lower - full_below == 6 and upper <= 7 and lower <= 14
    taken, below = (float(one) for one in re.search(r"return There < (\d+) && There > -(\d+) \? That : ", takes).groups())
    assert taken <= 4 and below == lower
    # THE HEIGHT IS MEASURED OUT OF THE PLANE THE CLOTH LIES IN, and that leans with the floor.
    assert "float Here = dot(Seen - Where, Up) + Told.x, There = dot(SeenThat - Lay, Up);" in takes
    form = (ABILITY / "CataclysmVoidForm.cpp").read_text(encoding="utf-8")
    assert "FQuat::FindBetweenNormals(FVector::UpVector, FCataclysmVoidForms::FloorFaces(World, At, 0.5 * Ask.SizeCm * ReadAtShare))" in form
    # WHERE NOTHING IS DRAWN, NOTHING IS: the mask is a factor of all of it.
    assert "Clear = Is * " in texts.CLOTH_SKIN
    assert "MP_OPACITY" in (ROOT / "tools/generate_void_staff.py").read_text(encoding="utf-8")


def test_the_cloth_is_under_the_limits_of_a_wide_look():
    """Wider than three meters: at most 0.55 opaque in the first 0.2 seconds, 0.3 from 0.35 on, and gone at 0.9."""
    skin = texts.CLOTH_SKIN
    limit = "Dark = min(Dark, lerp(0.55, 0.30, smoothstep(0.20, 0.35, T)));"
    assert limit in skin
    assert "Dark =" not in skin.split(limit)[1] and "return Floor * (1 - Dark) * (1 + " in skin.split(limit)[1]
    lasts = {name: float(seconds) for name, seconds in re.findall(r"void (\w+)\(const FScene& Scene, FParts& Parts\)\n\t\{\n\t\tParts\.AddDefaulted_GetRef\(\)\.Asks\.Add(?:_GetRef)?\(Form\("
                                                               r"EForm::Cloth, .*?, ([\d.]+)f\)\)", ROWS)}
    assert lasts == {"TheFloorIsDrawnIn": 0.9, "TheFloorDips": 0.6}
    # AND IT LIES FLAT AGAIN BEFORE THAT, so that nothing jumps as it goes.
    dips, drawn = re.search(r"Lies = Dips \? smoothstep\([\d.]+, ([\d.]+), T\) : smoothstep\([\d.]+, ([\d.]+), T\);", texts.CLOTH_FOLDS).groups()
    assert float(dips) < lasts["TheFloorDips"] and float(drawn) < lasts["TheFloorIsDrawnIn"]


def test_no_fold_is_higher_than_a_foot():
    _, kinds = folds()
    assert max(high for _, high, _ in kinds) <= 25.0
    assert "High = max(High, Kind[k].y * (Dips ? 0.55 : 1.0) * min(Small, 1) * Back);" in texts.CLOTH_FOLDS


def folds():
    """Each fold's way in turns, start, length and half width; and its bend, height and delay."""
    return [[tuple(float(one) for one in row.split(", ")) for row in re.findall(rf"{kind}\(([-\d., ]+)\)", texts.CLOTH_FOLDS.split("High = 0")[0])] for kind in ("float4", "float3")]


def test_the_folds_are_no_flower():
    """The coordinating session, 2027-01-01, on 12 to 14 equal violet petals: "7 to 9 folds, each of another length (1.5 to 5 m), width, distance and bend, made of light and shade alone"."""
    ways, kinds = folds()
    assert len(ways) == len(kinds) == 8 and "k < 8" in texts.CLOTH_FOLDS and "Dips && k == 5 ? 0 : 1" in texts.CLOTH_FOLDS
    for which in range(1, 4):
        assert len({row[which] for row in ways}) == 8
    assert len({row[0] for row in kinds}) == 8 and min(row[2] for row in ways) >= 150 and max(row[2] for row in ways) <= 500
    between = sorted((ways[(k + 1) % 8][0] - ways[k][0]) % 1 for k in range(8))
    assert between[-1] > 1.5 * between[0], between
    # NONE LEAVES THE CLOTH: these are for an edge ten meters out, which is drawn in by 14 in 100 where it is least.
    assert "Small = min(Rim / 1000, 1.2)" in texts.CLOTH_FOLDS and all(start + long < 860 for _, start, long, _ in ways)
    # VIOLET IS A LINE ALONG TWO OF THEM and no surface.
    assert texts.CLOTH_SKIN.count("Violet") == 1 and "Violet * 0.10 * saturate(Line)" in texts.CLOTH_SKIN and "(k == 2 || k == 6 ? 1 : 0)" in texts.CLOTH_FOLDS
    # THE CORNERS AND THE PIXELS READ THE SAME FOLDS.
    assert texts.CLOTH_FOLDS in texts.CLOTH and texts.CLOTH_FOLDS in texts.CLOTH_SKIN


def half_widths_of_the_blades():
    """Half the width of each greatsword's steel in cm, by its height over the hand (`tools/models/weapon_recipes.py`); the point of all five is at 145."""
    return {"Greatsword": ((32, 5.0), (90, 4.3), (125, 3.3)), "Claymore": ((8, 4.6), (60, 4.2), (110, 3.5), (134, 2.4)), "Flamberge": ((31, 4.0), (90, 3.7), (128, 2.9)),
            "Executioner": ((8, 5.0), (60, 5.3), (125, 5.9), (143, 6.0)), "Zweihander": ((34.5, 4.9), (40, 4.7), (90, 4.2), (128, 3.3))}


def test_an_eye_lies_in_the_steel():
    """The coordinating session, 2027-01-01: "at most 1.5 times the blade's width, at most 4 cm over the flat, longer along the blade than across it"."""
    wide, narrows, longer, large, further = (float(re.search(rf"double {name} = ([\d.]+);", EYES)[1]) for name in ("WideShare", "NarrowsBy", "LongTimes", "LargeTimes", "FurtherOutCm"))
    along = [float(one) for one in re.search(r"Along\[Most\] = \{([\d., ]+)\};", EYES)[1].split(", ")]
    blade = 145.0
    across = [blade * (wide - narrows * (share - along[0])) for share in along]
    for name, places in half_widths_of_the_blades().items():
        for share, eye in zip(along, across, strict=True):
            at = share * blade
            low = max((one for one in places if one[0] <= at), key=lambda one: one[0])
            high = min((one for one in places if one[0] >= at), key=lambda one: one[0])
            steel = 2 * (low[1] + (high[1] - low[1]) * ((at - low[0]) / (high[0] - low[0]) if high[0] > low[0] else 0))
            assert eye <= 1.5 * steel, (name, share, eye, steel)
    # LONGER THAN WIDE, and no two touch.
    assert longer >= 1.5 and all(longer * 1.35 * across[0] < 2 * (b - a) * blade for a, b in zip(along, along[1:], strict=False)) and longer * across[0] < (along[1] - along[0]) * blade
    # THE HIGHEST PLACE OF IT over the middle of the steel, pushed out as far as the longest is.
    flat, top = (float(one) for one in re.search(r"Flat = ([\d.]+), Top = ([\d.]+);", texts.BLADE_EYE).groups())
    assert flat + top + (large - 1) * further <= 4.5
    assert "Feeler" not in texts.BLADE_EYE and "Hold" not in texts.BLADE_EYE
    cpp = (ABILITY / "CataclysmBladeEyes.cpp").read_text(encoding="utf-8")
    assert "EForm::Drips" not in cpp and "ECataclysmVoidForm::Drips" not in cpp


def test_an_iris_is_light_and_fills_the_eye():
    """"The iris is large and LIGHT violet with a black slit (at least 150 of 255 in the film)": its own light, without the scene's, as the camera's curve shows it at the least."""
    share, times = (float(one) for one in re.search(r"lerp\(Violet, float3\(1, 1, 1\), ([\d.]+)\) \* ([\d.]+) \* Iris", texts.BLADE_EYE_SKIN).groups())
    light = [(one + (1 - one) * share) * times for one in (0.485, 0.188, 0.913)]
    assert 255 * (sum(light) / 3) ** (1 / 2.2) > 180
    assert "Iris = smoothstep(1.00, 0.90, Out)" in texts.BLADE_EYE_SKIN
    faces = [face for face in shapes.blade_eye() if len({tuple(round(one, 3) for one in at) for at, _, _ in face}) == 3]
    assert faces and all(void_form_shapes.normal(face)[0] > 0 for face in faces)
    assert '"BladeEye": (texts.BLADE_EYE, ' in (ROOT / "tools/generate_void_staff.py").read_text(encoding="utf-8")


def test_a_whole_ring_has_no_corners():
    """"At least 48 pieces for a whole circle": each edge of a tear has half of its corners, laid evenly."""
    assert void_form_shapes.TEAR_ROUND // 2 >= 48
    forms = (ROOT / "tools/generate_void_forms.py").read_text(encoding="utf-8")
    assert "c = abs(UV.x * 4 - 2) - 1;" in forms and "if (Shape.z > 0.01)" in forms


def test_the_cloth_lies_face_up_and_is_cut_finely_enough_for_its_folds():
    faces = [face for face in shapes.cloth() if len({tuple(round(one, 3) for one in at) for at, _, _ in face}) == 3]
    assert faces and all(void_form_shapes.normal(face)[2] > 0 for face in faces)
    # FOUR QUADS ACROSS THE NARROWEST FOLD, three meters out.
    narrowest = min(2 * wide for *_, wide in folds()[0])
    assert math.tau * 300 / shapes.CLOTH_ROUND <= narrowest / 4
    # IT RUNS FROM THE MIDDLE TO ITS EDGE and all the way round.
    flat = [math.hypot(at[0], at[1]) for face in faces for at, _, _ in face]
    assert min(flat) < 0.01 and max(flat) == pytest.approx(50.0, abs=0.01)


def test_a_clot_says_what_it_does_by_the_number_the_game_sends():
    header = (ABILITY / "CataclysmVoidForm.h").read_text(encoding="utf-8")
    names = re.findall(r"\b(Stays|Bursts|IsThere|Drops)\b[,\s]", re.sub(r"/\*.*?\*/|//[^\n]*", "", re.search(r"enum class ECataclysmVoidClot : uint8\s*\{(.*?)\};", header, re.DOTALL)[1]) + ",")
    assert names == ["Stays", "Bursts", "IsThere", "Drops"]
    assert "bool Bursts = Shape.z > 0.5 && Shape.z < 1.5, Was = Shape.z > 1.5 && Shape.z < 2.5, Drops = Shape.z > 2.5;" in texts.CLOT


def test_every_skill_has_a_movement_of_its_own():
    made = {skill: re.findall(rf'\{{TEXT\("Void_Greatsword_{skill}"\), EPart::(\w+), OURS\("(\w+)"\)', MOVES) for skill in ("Support", "Heavy", "Ultimate", "Movement", "Special")}
    assert {part for part, _ in made["Movement"]} == {"Air", "End"} and {part for part, _ in made["Heavy"]} == {"Start", "Wide", "Round"}
    first = [next(clip for _, clip in rows) for rows in made.values()]
    assert len(set(first)) == 5 and all(clip.startswith("Greatsword_") for clip in first)


def test_the_film_shows_each_enchantment_beside_the_skill_without_it():
    scenes = FILM[FILM.index("void Greatsword(FScenes& To)"):FILM.index("TArray<FTake> Takes(")]
    worn = re.findall(r'To\.Add\(TEXT\("worn_(\w+)"\)', scenes)
    assert len(worn) == 8 and [f"plain_{one}" for one in worn] == re.findall(r'AndPlain\(TEXT\("(\w+)"\)\)', scenes)
    with open(ROOT / "game/Data/EnchantmentsPositive.csv", encoding="utf-8-sig", newline="") as table:
        known = {line[0]: line for line in csv.reader(table)}
    wears = re.findall(r'TEXT\("(Positive_\w+)"\)', scenes)
    assert len(set(wears)) == 8 and all("Item.Weapon.Greatsword, Element.Void" in ",".join(known[one]) for one in wears)
    # ON THE LONGEST SWORD AND THE SHORTEST.
    assert {"Greatsword_Zweihander", "Greatsword_Executioners_Sword"} <= set(re.findall(r'TEXT\("(Greatsword_\w+)"\)', scenes))
