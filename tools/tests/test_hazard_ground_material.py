"""Ground that can hurt the player is drawn with the material the generator builds, 2026-12-12.

`tools/generate_hazard_ground_material.py` builds `/Game/Effects/M_HazardGround` inside the editor, and
`ACataclysmTelegraphMarker::PaintTheHazard` sets its parameters on every hazard in the game. The two name the same
asset and the same parameters in two languages, and nothing but these checks holds them together: a name that
differs leaves that value at the material's default on every hazard, which looks plausible and is not what the game
set. The `Cataclysm.Effects.` automation tests check what the game draws; these check the agreement, which no
automation test reads.
"""
from __future__ import annotations

import ast
import pathlib
import re

import numpy as np
import pytest
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
GENERATOR = ROOT / "tools" / "generate_hazard_ground_material.py"
SOURCE = ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"
MARKER_H = SOURCE / "CataclysmTelegraphMarker.h"
MARKER_CPP = SOURCE / "CataclysmTelegraphMarker.cpp"


def generator_constants() -> dict[str, object]:
    """The generator's module-level constants, read without importing it: it imports `unreal`."""
    tree = ast.parse(GENERATOR.read_text(encoding="utf-8"))
    found: dict[str, object] = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                found[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return found


def text(path: pathlib.Path) -> str:
    return path.read_bytes().decode("utf-8").replace("\r\n", "\n")


def paint_the_hazard() -> str:
    """The body of `ACataclysmTelegraphMarker::PaintTheHazard`, which is where every parameter is set."""
    source = text(MARKER_CPP)
    start = source.index("bool ACataclysmTelegraphMarker::PaintTheHazard()")
    end = source.index("\n}\n", start)
    return source[start:end]


def test_the_game_loads_the_asset_the_generator_builds() -> None:
    constants = generator_constants()
    asset = f"{constants['PACKAGE_PATH']}/{constants['ASSET_NAME']}"
    expected = f'HazardMaterialPath = TEXT("{asset}.{constants["ASSET_NAME"]}");'
    assert expected in text(MARKER_CPP), f"the game does not load {asset}, the asset the generator builds"


def test_every_parameter_the_generator_names_is_set_by_the_game_and_no_other() -> None:
    constants = generator_constants()
    named = {value for key, value in constants.items() if key.endswith("_PARAMETER_NAME")}
    # THE PATTERN IS THE ONE THE GAME LEAVES ALONE: the material's own default is the texture, the same for every
    # type.
    named.discard(constants["PATTERN_PARAMETER_NAME"])
    body = paint_the_hazard()
    set_by_the_game = set(re.findall(r'Set(?:Scalar|Vector)ParameterValue\(TEXT\("([A-Za-z]+)"\)', body))
    assert set_by_the_game == named, (
        f"the game sets {sorted(set_by_the_game)} and the generator names {sorted(named)}; a name on one side only "
        "is a value left at the material's default on every hazard")


def test_the_defaults_the_game_sets_are_the_materials_defaults() -> None:
    constants = generator_constants()
    header = text(MARKER_H)
    pairs = {
        "HazardSaturation": "DEFAULT_SATURATION",
        "HazardIntensity": "DEFAULT_INTENSITY",
        "HazardDimIntensity": "DEFAULT_DIM_INTENSITY",
        "HazardOpacity": "DEFAULT_OPACITY",
        "HazardFloor": "DEFAULT_FLOOR",
        "HazardGain": "DEFAULT_GAIN",
        "HazardPanSpeed": "DEFAULT_PAN_SPEED",
        "HazardTileCm": "DEFAULT_TILE_CM",
        "HazardUnevenCm": "DEFAULT_UNEVEN_CM",
    }
    for constant, default in pairs.items():
        found = re.search(rf"static constexpr float {constant} = ([0-9.]+)f;", header)
        assert found, f"{constant} is not declared as a constant in the marker's header"
        assert float(found.group(1)) == constants[default], (
            f"the game's {constant} is {found.group(1)} and the material's {default} is {constants[default]}")


def header_float(name: str) -> float:
    found = re.search(rf"static constexpr float {name} = ([0-9.]+)f;", text(MARKER_H))
    assert found, f"{name} is not declared as a constant in the marker's header"
    return float(found.group(1))


def test_the_defaults_are_easy_to_see_on_a_light_floor_and_a_dark_one() -> None:
    """The bounds the owner's two looks set, 2026-12-12. The figures inside them are judgements.

    The owner played the first build of this material, 0.45 at its brightest, and asked for it to be "a bit easier to
    see"; it was faint on the light graveyard floor. So the crust hides at least 0.6 of the floor. A dim colour below
    one darkens a light floor, a bright one above one glows on a dark floor, and a saturation above one moves a pale
    colour away from a grey floor. The cracks that are not hot stay dark red or dark blue: they are what a dark floor shows of it.
    """
    opacity = header_float("HazardOpacity")
    assert opacity >= 0.6, "ground less than 0.6 opaque was too faint on a light floor"
    assert 0.3 <= header_float("HazardFloor") < 1.0, "a crack that is black is not seen, and one that never changes does not move"
    assert header_float("HazardIntensity") > 1.0, "an intensity of one or less does not glow on a dark floor"
    assert header_float("HazardDimIntensity") < 1.0, "a dim colour of one or more lightens a light floor"
    assert header_float("HazardSaturation") > 1.0, "a saturation of one or less leaves a pale colour pale"


def test_the_edge_is_uneven_and_never_outside_the_true_one() -> None:
    """20 to 30 cm, by the coordinating session's order of 2026-12-24. The owner asked for "the rings on the outside" to go."""
    assert 20.0 <= header_float("HazardUnevenCm") <= 30.0
    constants = generator_constants()
    assert "float In = (1 - Where) * ReachCm - Torn;" in constants["LOOK"] and "saturate(0.9 - 0.75 * A.r" in constants["LOOK"]
    assert not any(name.startswith("RIM_") for name in constants), "the generator still builds a ring"


def test_the_edge_and_the_cracks_glow_in_about_a_third_of_their_length() -> None:
    """By the coordinating session's order of 2026-12-24: a glow all round was a ring again. The shares come from the picture that decides."""
    look = str(generator_constants()["LOOK"])
    still = re.search(r"float Rim = .* \* smoothstep\(([\d.]+), ([\d.]+), Still\);", look)
    fire = re.search(r"float Fire = smoothstep\(([\d.]+), ([\d.]+), NoiseA \* NoiseB \* Gain\);", look)
    assert still and fire, "the glow of the edge and of the cracks is no longer limited by the noise"
    picture = ROOT / "game" / "SourceArt" / "Effects" / "T_FX_Noise.png"
    if picture.read_bytes().startswith(b"version https://git-lfs"):
        pytest.skip(f"{picture.name} is a Git LFS pointer in this checkout, not the picture")
    noise = np.asarray(Image.open(picture).convert("L"), dtype=float)[::4, ::4].ravel() / 255
    other = np.random.default_rng(1).permutation(noise)
    edge = np.mean(noise > (float(still[1]) + float(still[2])) / 2)
    cracks = np.mean(noise * other * header_float("HazardGain") > (float(fire[1]) + float(fire[2])) / 2)
    assert 0.25 <= edge <= 0.45, f"the edge glows in {edge:.0%} of its length"
    assert 0.2 <= cracks <= 0.45, f"{cracks:.0%} of the cracks are hot"
    # The crack itself goes all round: what darkens the stone at the edge does not ask the noise.
    assert "exp(-Beside * Beside / 12)" in look


def test_the_marker_hides_every_telegraph_band_when_it_draws_the_hazard_look() -> None:
    """The dark outline band, the middle ring and the inner line all go when the material is drawn: a round zone's three
    rings, and a long zone's three strips (issue #553)."""
    source = text(MARKER_CPP)
    start = source.index("bHazardDrawnWithItsOwnMaterial = PaintTheHazard();")
    end = source.index("return;", start)
    hidden = source[start:end]
    assert set(re.findall(r"\b(\w+)\.Get\(\)", hidden)) == {"Edge", "Ring", "Inner", "ConeEdge", "ConeRing", "ConeInner"}, (
        "the hazard look no longer hides the outline band, the middle ring and the inner line together, for both shapes")
    assert "Gone->SetVisibility(false," in hidden


def test_the_material_is_unlit_and_translucent_and_reads_its_pattern() -> None:
    generator = text(GENERATOR)
    assert 'set_and_check(material, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)' in generator
    assert 'set_and_check(material, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)' in generator
    assert "MP_EMISSIVE_COLOR" in generator and "MP_OPACITY" in generator
    constants = generator_constants()
    assert constants["PATTERN_TEXTURE_PATH"] == "/Game/Effects/Textures/T_Ground_Rock", "the cracks are our own picture"


def test_the_two_copies_scroll_in_different_directions() -> None:
    """One direction would slide the heat as one sheet; it wanders because the two copies of the noise move apart."""
    constants = generator_constants()
    first, second = constants["PAN_A"], constants["PAN_B"]
    assert first[0] * second[1] - first[1] * second[0] != 0.0, "the two directions are parallel"
