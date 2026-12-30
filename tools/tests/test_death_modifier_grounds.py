"""The pit of bones of Cryptquake and the low fog of Necrotic Ground: what their pictures are made with is what the game draws them with.

The owner, 2026-12-26 and 27, from play: the pits were "just grey squares that block your movement instead of pits of bone", and the fog was "making it
impossible to see much of anything". How both look is judged in pictures; this holds the numbers that two languages have to agree on.
"""
from __future__ import annotations

import pathlib
import re
import sys

import numpy as np
import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import bone_pit_pictures as BONES  # noqa: E402, N812

GAME = ROOT / "game/Source/Cataclysm"
SCRIPT = (ROOT / "tools/generate_death_modifier_grounds.py").read_text(encoding="utf-8")
PIT_CPP = (GAME / "Dungeon/CataclysmFloorObstacle.cpp").read_text(encoding="utf-8")
PIT_H = (GAME / "Dungeon/CataclysmFloorObstacle.h").read_text(encoding="utf-8")
FOG_CPP = (GAME / "Dungeon/CataclysmLowFog.cpp").read_text(encoding="utf-8")
FOG_H = (GAME / "Dungeon/CataclysmLowFog.h").read_text(encoding="utf-8")
SIZE = 256


def constant(source: str, name: str) -> float:
    return float(re.search(rf"\b{name}(?:\[\w+\])? = ([\d.]+)f?;", source)[1])


def numbers(name: str) -> dict[str, float]:
    """A material's numbers as the generator states them, without those that are the clock's."""
    line = re.search(rf"^{name} = \{{(.*)\}}$", SCRIPT, re.MULTILINE)[1]
    return {key: float(value) for key, value in re.findall(r'"(\w+)": ([\d.]+)', line)}


@pytest.fixture(scope="module")
def pit():
    return BONES.pit(size=SIZE)


def test_the_pit_is_as_wide_as_deep_and_as_eight_sided_as_what_stops_a_step():
    cell = constant((GAME / "Dungeon/CataclysmFloorGenerator.h").read_text(encoding="utf-8"), "CellSizeCm")
    assert BONES.RADIUS == cell == numbers("PIT_NUMBERS")["RadiusCm"], "a section is two cells by two, and the picture's radius is half of that"
    assert BONES.DEEP == constant(PIT_H, "PitDepthCm") == numbers("PIT_NUMBERS")["DepthCm"]
    assert BONES.CORNER == constant(PIT_H, "PitCornerShare")


def test_the_picture_is_open_where_a_step_is_stopped_and_whole_floor_beyond(pit):
    a, b = pit
    x, y = BONES.grid(SIZE)
    within = BONES.inside(x, y)
    assert a[within > 0.12, 3].min() > 0.99 and a[within > 0.12, 0].mean() > 0.4, "the pit is not open to its rim"
    # NO HOLE WHERE ONE CAN WALK: that would be the old fault the other way round. A hand's length past the rim nothing is open any more, and what
    # reaches over it is bone (`docs/Enemy_Looks.md`: skeleton hands).
    assert a[within < -0.06, 3].max() < 0.5
    assert a[(within < 0) & (within > -0.06), 1].max() > 0.2, "no hand lies on the rim"
    edge = np.concatenate([a[0], a[-1], a[:, 0], a[:, -1]])
    assert edge[:, 0].max() < 0.01 and edge[:, 3].max() < 0.01
    assert np.concatenate([b[0, :, 3], b[-1, :, 3], b[:, 0, 3], b[:, -1, 3]]).max() < 0.01, "a crack is cut off by the picture's edge"


def test_the_cracks_gape_three_times_as_wide_before_the_fall_as_they_first_did(pit):
    """In the first film only a few slivers of them were seen. They were open for about 4 cm to each side of their middle."""
    given = numbers("PIT_NUMBERS")
    assert (given["Gapes"], given["Stays"]) == (BONES.GAPES, BONES.STAYS)
    assert 3 * 4 <= BONES.KNOWN * BONES.GAPES * BONES.RADIUS <= 4 * 4 and BONES.STAYS <= BONES.GAPES / 2
    _, b = pit
    x, y = BONES.grid(SIZE)
    within = BONES.inside(x, y) > 0.1
    open_then = [BONES.gape(b[within, 3], share * BONES.GAPES).mean() for share in (0.0, 0.3, 0.6, 1.0)]
    assert open_then == sorted(open_then) and open_then[0] == 0, "they do not open more and more"
    assert 0.12 < open_then[-1] < 0.40, f"{open_then[-1]:.0%} of the floor is crack as it gives way: a web is seen, and plates between"


def test_the_shader_opens_the_cracks_as_the_drawing_does():
    """`seen` and the material are the same arithmetic in two languages; what is judged in the drawing has to be what the game shows."""
    drawing = (ROOT / "tools/bone_pit_pictures.py").read_text(encoding="utf-8")
    assert "smoothstep(0.999 - (Share), 1 - 0.75 * (Share), Crack) * smoothstep(0.0, 0.08, Share)" in SCRIPT
    assert "smooth(1 - share - 0.001, 1 - 0.75 * share, crack) * smooth(0.0, 0.08, share)" in drawing
    assert "smoothstep(0.0, 0.4, 1.5 * Warned + 0.1 - Out)" in SCRIPT and "smooth(0.0, 0.4, 1.5 * warned + 0.1 - out)" in drawing


def test_the_dust_of_the_fall_stays_below_the_hip():
    """Open Grave's own dust, in the pit's size: thrown up, slowed and falling as its generator says."""
    effects = (ROOT / "tools/generate_death_effects.py").read_text(encoding="utf-8")
    words = re.search(r'"NS_Death_Collapse": \{\s*"Pressed": dust\((.*?after=[\d.]+)\)', effects, re.DOTALL)[1]
    life = float(re.match(r"\d+, \(([\d.]+), ([\d.]+)\)", words)[2])
    begins = float(re.search(r'on_the_floor\("([\d.]+)"\)', words)[1])
    least, more = map(float, re.search(r"0\.0, 0\.0, ([\d.]+) \+ rand\(([\d.]+)\)\)", words).groups())
    drag, falls = (float(re.search(rf"{name}=(-?[\d.]+)", words)[1]) for name in ("drag", "falls"))
    at = np.linspace(0, life, 200)
    scale = constant(PIT_H, "PitDustRadiusCm") / constant(PIT_H, "PitDustMadeForCm")

    def highest(speed: float) -> float:
        final = falls / drag
        return scale * (begins + (final * at + (speed - final) / drag * (1 - np.exp(-drag * at))).max())
    assert "NS_Death_Collapse.NS_Death_Collapse" in PIT_CPP and (ROOT / "game/Content/Effects/Systems/Skills/NS_Death_Collapse.uasset").is_file()
    assert highest(least + more) < 60 and highest(least + more / 2) < 45, "its puffs, 25 to 45 cm to each side, reach above the hip"
    assert life <= 1.2


def test_the_pit_is_full_of_bones(pit):
    a, _ = pit
    x, y = BONES.grid(SIZE)
    middle = BONES.inside(x, y) > 0.3
    assert (a[middle, 1] > 0.15).mean() > 0.4, "less than half of its bottom is bone"


def test_the_game_asks_for_what_the_generator_makes():
    for source, name in ((PIT_CPP, "M_Death_BonePit"), (FOG_CPP, "M_Death_LowFog")):
        assert f'"/Game/Effects/Materials/{name}.{name}"' in source and f'"{name}"' in SCRIPT
    for source, table in ((PIT_CPP, "PIT_NUMBERS"), (FOG_CPP, "FOG_NUMBERS")):
        given = set(re.findall(r'SetScalarParameterValue\(TEXT\("(\w+)"\)', source))
        assert given and given <= set(numbers(table)) | {"WarnsAt", "BornAt"}, f"the game sets a number the material of {table} does not have"


def test_the_fog_is_low_and_thin():
    heights = [float(one) for one in re.findall(r"([\d.]+)f", re.search(r"SheetHeightsCm\[SheetCount\] = \{(.*?)\}", FOG_H)[1])]
    most = constant(FOG_H, "MostEachHides")
    assert len(heights) == constant(FOG_H, "SheetCount") and heights == sorted(heights) and heights[-1] <= 50, "it stands higher than a knee"
    assert 1 - (1 - most) ** len(heights) <= 0.4, "it hides more than two fifths of what lies under it"
    assert numbers("FOG_NUMBERS")["Most"] == most and numbers("FOG_NUMBERS")["Bright"] == constant(FOG_H, "Bright")
    assert "DrawnBeforeWarnings - 3" in FOG_CPP, "the fog lies over the red warnings"


def test_the_fog_thins_out_over_ground_that_hurts():
    """That ground is the floor itself and so lies under the fog. The coordinating session: at most a third of the fog's strength is left there."""
    assert numbers("FOG_NUMBERS")["Left"] == constant(FOG_H, "LeftOverWhatHurts") <= 1 / 3
    assert int(re.search(r"THIN = tuple\(.*range\((\d+)\)", SCRIPT)[1]) == constant(FOG_H, "MostThinned")
    assert 'TEXT("Thin%d")' in FOG_CPP and '"Thin{each}"' in SCRIPT


def test_a_warning_on_the_ground_is_the_same_on_a_floor_with_the_fog():
    """Under the height fog a warning's picture on the floor was hidden with the floor, so another was put over it. Nothing is hidden now."""
    marker = (GAME / "AbilitySystem/CataclysmTelegraphMarker.cpp").read_text(encoding="utf-8")
    assert "NecroticGround" not in marker and "GetAuthGameMode" not in marker
